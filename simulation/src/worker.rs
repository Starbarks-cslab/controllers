use crate::{
    console::Link,
    plant::{Camera, Plant},
};
use eframe::egui::ColorImage;
use std::{
    sync::{Arc, Mutex, mpsc},
    thread,
    time::{Duration, Instant},
};

#[derive(Clone, Copy, Default)]
pub struct Overrides {
    pub servo: Option<f64>,
    pub blocked: Option<bool>,
    pub grams: Option<f64>,
}

#[derive(Default)]
pub struct Snapshot {
    pub manual: Overrides,
    pub command: f64,
    pub pose: Vec<f64>,
    pub sample: [i32; 4],
    pub request: u32,
    pub lag_ms: u128,
    pub factor: f64,
    pub status: String,
}
pub type State = Arc<Mutex<Snapshot>>;
pub type View = Arc<Mutex<Option<Result<ColorImage, String>>>>;

pub type Motion = (Camera, f32, f32);
pub fn viewport(
    states: Vec<State>,
    selected: Arc<std::sync::atomic::AtomicUsize>,
    camera: mpsc::Receiver<Motion>,
) -> View {
    let view = View::default();
    let output = view.clone();
    thread::spawn(move || {
        let mut renderer = match Plant::open(true) {
            Ok(r) => r,
            Err(e) => {
                *output.lock().unwrap() = Some(Err(e));
                return;
            }
        };
        let mut previous = Vec::new();
        loop {
            if Arc::strong_count(&output) == 1 {
                return;
            }
            let index = selected.load(std::sync::atomic::Ordering::Relaxed);
            let pose = states[index].lock().unwrap().pose.clone();
            let mut moved = false;
            for (action, dx, dy) in camera.try_iter() {
                renderer.camera(action, dx, dy);
                moved = true;
            }
            if !pose.is_empty() && (moved || pose != previous) {
                *output.lock().unwrap() = Some(renderer.image(&pose));
                previous = pose;
            }
            thread::sleep(Duration::from_millis(33));
        }
    });
    view
}

pub fn start(link: Link) -> State {
    let state = State::default();
    let output = state.clone();
    thread::spawn(move || {
        if let Err(e) = simulate(link, &output) {
            output.lock().unwrap().status = e
        }
    });
    state
}

fn simulate(link: Link, state: &State) -> Result<(), String> {
    let mut plant = Plant::open(false)?;
    let mut sample = plant.step();
    let mut request = 0;
    let mut swing = false;
    let mut target = 0.;
    let mut blocked = false;
    let mut entries = 0i32;
    let mut seq = 0u32;
    let mut hello = None;
    let mut next = Instant::now();
    let mut report = next;
    let mut factor = 1.;
    let mut active = false;
    let mut steps = 0;
    let mut start = next;
    let mut lag = Duration::ZERO;
    loop {
        if Arc::strong_count(state) == 1 {
            return Ok(());
        }
        let now = Instant::now();
        while let Some(line) = link.receive() {
            let mut fields = line.split_ascii_whitespace();
            match fields.next() {
                Some("HELLO") => hello = Some(now),
                Some("DISCONNECTED") => hello = None,
                Some("SERVO") if hello.is_some() => {
                    let Some(id) = fields.next().and_then(|s| s.parse::<u32>().ok()) else {
                        eprintln!("Malformed {line}");
                        continue;
                    };
                    let direction = match fields.next() {
                        Some("1") => true,
                        Some("0") => false,
                        _ => {
                            eprintln!("Malformed {line}");
                            continue;
                        }
                    };
                    if fields.next().is_some()
                        || id == 0
                        || direction == swing
                        || (request != 0 && id.wrapping_sub(request) as i32 <= 0)
                    {
                        eprintln!("Unexpected {line}");
                        continue;
                    }
                    request = id;
                    swing = direction;
                }
                _ => eprintln!("Unexpected HIL message {line}"),
            }
        }
        if hello.is_some_and(|t| now.duration_since(t) > Duration::from_secs(2)) {
            hello = None
        }
        if hello.is_none() && (swing || request != 0) {
            request = 0;
            swing = false;
        }
        let manual = state.lock().unwrap().manual;
        let command = if swing { 90. } else { 0. };
        let desired = manual.servo.unwrap_or(command);
        if desired != target {
            target = desired;
            plant.target(target);
            sample[3] = 0;
            active = true;
            start = now;
            steps = 0;
            next = now;
        }
        // A settled, stationary stack can sleep between commands. During motion
        // never skip physics steps, even when the host misses a wall-clock deadline.
        if active && now >= next {
            sample = plant.step();
            steps += 1;
            next += Duration::from_millis(2);
            lag = Instant::now().saturating_duration_since(next);
            if steps > 10 {
                factor = steps as f64 * 0.002 / start.elapsed().as_secs_f64()
            }
            if sample[3] == 1 {
                active = false
            }
        }
        // Count effective rising edges between reports, even during manual IR control.
        let beam = manual.blocked.unwrap_or(sample[1] != 0);
        if beam && !blocked {
            entries = entries.wrapping_add(1);
        }
        blocked = beam;
        if now >= report {
            let mut effective = sample;
            if let Some(g) = manual.grams {
                effective[0] = (g * 1000.).round() as i32;
            }
            effective[1] = blocked.into();
            effective[2] = entries;
            if target != command {
                effective[3] = 0;
            }
            if hello.is_some() {
                seq = seq.wrapping_add(1);
                let [mg, blocked, entries, reached] = effective;
                link.send(format!(
                    "SENSOR {seq} {mg} {blocked} {entries} {request} {reached}"
                ));
            }
            let mut snapshot = state.lock().unwrap();
            *snapshot = Snapshot {
                manual: snapshot.manual,
                command,
                pose: plant.pose.clone(),
                sample: effective,
                request,
                lag_ms: lag.as_millis(),
                factor,
                status: if hello.is_none() {
                    "Waiting for module"
                } else if active {
                    "Moving"
                } else if target != command {
                    "Manual"
                } else if swing {
                    "Extended"
                } else {
                    "Ready"
                }
                .into(),
            };
            report = now + Duration::from_millis(50);
        }
        if !active {
            thread::sleep(Duration::from_millis(5))
        } else if let Some(wait) = next.checked_duration_since(Instant::now()) {
            thread::sleep(wait)
        }
    }
}
