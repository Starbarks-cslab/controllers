use eframe::egui::{self, Color32, Event, Key};
use std::{
    collections::VecDeque,
    io::{self, Read},
    path::PathBuf,
    process::{Command, Stdio},
    sync::{Arc, Mutex, mpsc},
    thread,
    time::{Duration, Instant},
};

const QUEUE: usize = 128;
const MAX_LINE: usize = 127;
const LOG_BYTES: usize = 128 * 1024;

#[derive(Clone, Default)]
pub struct Link(Arc<Mutex<State>>);

#[derive(Default)]
struct State {
    connected: bool,
    hello: Option<Instant>,
    wrong_module: bool,
    busy: bool,
    status: String,
    incoming: VecDeque<String>,
    outgoing: VecDeque<Vec<u8>>,
    log: VecDeque<u8>,
}

impl State {
    fn output(&mut self, bytes: &[u8]) {
        self.log.extend(bytes);
        self.log.drain(..self.log.len().saturating_sub(LOG_BYTES));
    }

    fn notify(&mut self, message: String) {
        self.output(format!("\r\n[bench] {message}\r\n").as_bytes());
        self.status = message;
    }

    fn invalidate(&mut self, message: String) {
        self.hello = None;
        self.outgoing.clear();
        self.incoming.clear();
        self.incoming.push_back("DISCONNECTED".into());
        self.notify(message);
    }

    fn disconnect(&mut self, message: String) {
        self.connected = false;
        self.invalidate(message);
    }

    fn frame(&mut self, payload: &str, module: &str) {
        if let Some(id) = payload.strip_prefix("HELLO ") {
            self.wrong_module = id != module;
            if id != module {
                self.invalidate(format!("Wrong module: {id}; expected {module}"));
                return;
            }
            if self.hello.replace(Instant::now()).is_none() {
                self.notify(format!("Verified {id}"));
            }
        } else if self.hello.is_none() || !payload.starts_with("SERVO ") {
            return;
        }
        if self.incoming.len() == QUEUE {
            self.invalidate("HIL receive queue overflow".into());
            return;
        }
        self.incoming.push_back(payload.into());
    }
}

impl Link {
    pub fn verified(&self) -> bool {
        self.0
            .lock()
            .unwrap()
            .hello
            .is_some_and(|t| t.elapsed() <= Duration::from_secs(2))
    }

    pub fn receive(&self) -> Option<String> {
        self.0.try_lock().ok()?.incoming.pop_front()
    }

    pub fn send(&self, payload: String) {
        let mut state = self.0.lock().unwrap();
        if !valid(&payload) || state.outgoing.len() >= QUEUE {
            state.invalidate("Invalid HIL output or queue overflow".into());
            return;
        }
        if state.hello.is_some() {
            let sum = checksum(&payload);
            state
                .outgoing
                .push_back(format!("@H1 {payload}*{sum:02X}\n").into_bytes());
        }
    }
}

fn valid(payload: &str) -> bool {
    !payload.is_empty()
        && payload.len() <= MAX_LINE - 8
        && payload
            .bytes()
            .all(|b| (32..=126).contains(&b) && b != b'*')
}

fn checksum(payload: &str) -> u8 {
    payload.bytes().fold(0, |sum, byte| sum ^ byte)
}

fn decode(bytes: &[u8]) -> Option<&str> {
    let line = std::str::from_utf8(bytes.strip_suffix(b"\r").unwrap_or(bytes)).ok()?;
    let (payload, hex) = line.strip_prefix("@H1 ")?.split_once('*')?;
    (valid(payload) && hex == format!("{:02X}", checksum(payload))).then_some(payload)
}

#[derive(Default)]
struct Decoder {
    line: Vec<u8>,
    overflow: bool,
}

impl Decoder {
    fn feed(&mut self, state: &mut State, module: &str, bytes: &[u8]) {
        for &b in bytes {
            if b == b'\n' {
                if !self.overflow
                    && let Some(payload) = decode(&self.line)
                {
                    state.frame(payload, module);
                } else {
                    state.output(&self.line);
                    state.output(b"\n");
                }
                self.line.clear();
                self.overflow = false;
            } else {
                if self.line.len() == MAX_LINE {
                    state.output(&self.line);
                    self.line.clear();
                    self.overflow = true;
                }
                self.line.push(b);
            }
        }
    }
}

enum Action {
    Connect,
    Disconnect,
    Build,
    Flash,
}

struct Board {
    port: String,
    baud: u32,
    module: Option<String>,
    project: Option<PathBuf>,
    link: Link,
}

impl Board {
    fn open(&self, retries: usize) -> Option<Box<dyn serialport::SerialPort>> {
        for attempt in 0..=retries {
            if attempt != 0 {
                thread::sleep(Duration::from_millis(250));
            }
            match serialport::new(&self.port, self.baud)
                .timeout(Duration::from_millis(5))
                .dtr_on_open(self.project.is_none() && self.module.is_some())
                .open()
            {
                Ok(port) => {
                    let mut state = self.link.0.lock().unwrap();
                    state.connected = true;
                    state.notify(match &self.module {
                        Some(id) => format!("Waiting for HELLO {id}"),
                        None => "Connected".into(),
                    });
                    return Some(port);
                }
                Err(err) if attempt == retries => {
                    self.link
                        .0
                        .lock()
                        .unwrap()
                        .disconnect(format!("Open failed: {err}"));
                }
                Err(_) => {}
            }
        }
        None
    }

    fn serial(
        &self,
        port: &mut dyn serialport::SerialPort,
        decoder: &mut Decoder,
    ) -> io::Result<()> {
        let mut buf = [0; 2048];
        match port.read(&mut buf) {
            Ok(0) => return Err(io::ErrorKind::UnexpectedEof.into()),
            Ok(n) => {
                let mut state = self.link.0.lock().unwrap();
                if let Some(id) = &self.module {
                    decoder.feed(&mut state, id, &buf[..n]);
                } else {
                    state.output(&buf[..n]);
                }
            }
            Err(e)
                if matches!(
                    e.kind(),
                    io::ErrorKind::TimedOut | io::ErrorKind::Interrupted
                ) => {}
            Err(e) => return Err(e),
        }
        let pending = {
            let mut state = self.link.0.lock().unwrap();
            if state
                .hello
                .is_some_and(|t| t.elapsed() > Duration::from_secs(2))
            {
                state.invalidate("HELLO timed out".into());
            }
            std::mem::take(&mut state.outgoing)
        };
        for bytes in pending {
            port.write_all(&bytes)?;
        }
        Ok(())
    }

    fn make(&self, flash: bool) -> io::Result<std::process::ExitStatus> {
        let mut cmd = Command::new("make");
        let project = self.project.as_ref().ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::Unsupported,
                "Use BOOTSEL for Pico 2 firmware",
            )
        })?;
        cmd.current_dir(project)
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped());
        if flash {
            cmd.arg("flash").arg(format!("PORT={}", self.port));
        } else {
            cmd.arg("build");
        }
        let mut child = cmd.spawn()?;
        thread::scope(|scope| {
            let out = child.stdout.take().unwrap();
            let err = child.stderr.take().unwrap();
            scope.spawn(move || self.pipe(out));
            self.pipe(err);
            child.wait()
        })
    }

    fn pipe(&self, mut source: impl Read) {
        let mut buf = [0; 2048];
        while let Ok(n @ 1..) = source.read(&mut buf) {
            let mut state = self.link.0.lock().unwrap();
            for chunk in buf[..n].split_inclusive(|&b| b == b'\n') {
                if let Some(line) = chunk.strip_suffix(b"\n") {
                    state.output(line);
                    state.output(b"\r\n");
                } else {
                    state.output(chunk);
                }
            }
        }
    }

    fn run(self: Arc<Self>, actions: mpsc::Receiver<Action>) {
        let mut port: Option<Box<dyn serialport::SerialPort>> = None;
        let mut decoder = Decoder::default();
        loop {
            let action = if port.is_some() {
                match actions.try_recv() {
                    Ok(action) => action,
                    Err(mpsc::TryRecvError::Disconnected) => break,
                    Err(mpsc::TryRecvError::Empty) => {
                        if let Some(ref mut p) = port
                            && let Err(e) = self.serial(&mut **p, &mut decoder)
                        {
                            port = None;
                            self.link
                                .0
                                .lock()
                                .unwrap()
                                .disconnect(format!("Disconnected: {e}"));
                        }

                        continue;
                    }
                }
            } else if let Ok(action) = actions.recv() {
                action
            } else {
                break;
            };
            match action {
                Action::Connect => {
                    decoder = Decoder::default();
                    port = self.open(0);
                }
                Action::Disconnect => {
                    port = None;
                    self.link
                        .0
                        .lock()
                        .unwrap()
                        .disconnect("Disconnected".into());
                }
                Action::Build | Action::Flash => {
                    let flash = matches!(action, Action::Flash);
                    if flash && self.link.0.lock().unwrap().wrong_module {
                        let mut state = self.link.0.lock().unwrap();
                        state.notify("Flash blocked: module mismatch".into());
                        state.busy = false;
                        continue;
                    }
                    let reconnect = flash && port.is_some();
                    if reconnect {
                        port = None;
                        self.link
                            .0
                            .lock()
                            .unwrap()
                            .disconnect("Port released for flash".into());
                    }
                    let board = self.clone();
                    let execute = move || {
                        let target = if flash { "Flash" } else { "Build" };
                        let result = match board.make(flash) {
                            Ok(status) if status.success() => format!("{target} succeeded"),
                            Ok(status) => format!("{target} failed: {status}"),
                            Err(e) => format!("{target} failed: {e}"),
                        };
                        let mut state = board.link.0.lock().unwrap();
                        state.notify(result);
                        if !flash {
                            state.busy = false;
                        }
                    };
                    if !flash {
                        thread::spawn(execute);
                        continue;
                    }
                    execute();
                    if reconnect {
                        decoder = Decoder::default();
                        port = self.open(12);
                    }
                }
            }
            self.link.0.lock().unwrap().busy = false;
        }
        self.link.0.lock().unwrap().disconnect("Closed".into());
    }
}

pub struct Console {
    board: Arc<Board>,
    actions: mpsc::SyncSender<Action>,
    parser: vt100::Parser,
    confirm: bool,
    scroll: f32,
}

impl Console {
    pub fn new(port: String, baud: u32, module: Option<String>, project: Option<PathBuf>) -> Self {
        let board = Arc::new(Board {
            port,
            baud,
            module,
            project,
            link: Link::default(),
        });
        let (actions, rx) = mpsc::sync_channel(1);
        let worker = board.clone();
        thread::spawn(move || worker.run(rx));
        Self {
            board,
            actions,
            parser: vt100::Parser::new(
                vt100::Parser::DEFAULT_ROWS,
                vt100::Parser::DEFAULT_COLS,
                2000,
            ),
            confirm: false,
            scroll: 0.0,
        }
    }

    pub fn link(&self) -> Link {
        self.board.link.clone()
    }

    fn write(&self, bytes: Vec<u8>) {
        let mut state = self.board.link.0.lock().unwrap();
        if self.board.module.is_none()
            && self.board.project.is_some()
            && state.connected
            && bytes.len() <= 4096
            && state.outgoing.len() < QUEUE
        {
            state.outgoing.push_back(bytes);
        }
    }

    fn action(&self, action: Action) {
        let mut state = self.board.link.0.lock().unwrap();
        if !state.busy && self.actions.try_send(action).is_ok() {
            state.busy = true;
        }
    }

    pub fn ui(&mut self, ui: &mut egui::Ui) {
        let (connected, busy, status, mut bytes) = {
            let mut state = self.board.link.0.lock().unwrap();
            (
                state.connected,
                state.busy,
                state.status.clone(),
                std::mem::take(&mut state.log),
            )
        };
        self.parser.process(bytes.make_contiguous());
        if connected || busy {
            ui.ctx().request_repaint_after(Duration::from_millis(30));
        }
        let board = self.board.clone();
        let monitor = board.project.is_none() && board.module.is_none();
        let role = if monitor {
            "C3"
        } else if board.project.is_none() {
            "Pico 2"
        } else {
            board.module.as_deref().unwrap_or("S3")
        };
        let port = &board.port;
        let valid_port = !port.is_empty()
            && port
                .bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"/._-".contains(&b));
        ui.horizontal_wrapped(|ui| {
            ui.strong(format!("{role} · {port} · {}", board.baud));
            ui.add_enabled_ui(!busy, |ui| {
                if self.confirm {
                    if ui.button(format!("Flash {role} on {port}?")).clicked() {
                        self.action(Action::Flash);
                        self.confirm = false;
                    }
                    if ui.button("Cancel").clicked() {
                        self.confirm = false;
                    }
                } else {
                    if ui
                        .button(if connected { "Disconnect" } else { "Connect" })
                        .clicked()
                    {
                        self.action(if connected {
                            Action::Disconnect
                        } else {
                            Action::Connect
                        });
                    }
                    if board.project.is_none() {
                        ui.label(if monitor { "Read only" } else { "GPIO bridge" });
                        return;
                    }
                    if ui.button("Build").clicked() {
                        self.action(Action::Build);
                    }
                    self.confirm = ui
                        .add_enabled(valid_port, egui::Button::new("Flash…"))
                        .clicked();
                }
            });
            if busy {
                ui.spinner();
            }
            ui.label(status);
            if self.parser.screen().scrollback() > 0 && ui.button("Live ↓").clicked() {
                self.parser.screen_mut().set_scrollback(0);
            }
        });
        let size = ui.available_size().max(egui::vec2(20.0, 20.0));
        let (rect, response) = ui.allocate_exact_size(size, egui::Sense::click());
        let font = egui::FontId::monospace(13.0);
        let cell = ui.fonts_mut(|f| egui::vec2(f.glyph_width(&font, 'M'), f.row_height(&font)));
        let dims = (
            ((size.y / cell.y) as u16).clamp(1, 120).try_into().unwrap(),
            ((size.x / cell.x) as u16).clamp(1, 320).try_into().unwrap(),
        );
        if self.parser.screen().size() != dims {
            self.parser.set_size(dims.0, dims.1);
        }
        if response.hovered() {
            self.scroll += ui.input(|i| i.smooth_scroll_delta.y) / cell.y;
            let offset = self
                .parser
                .screen()
                .scrollback()
                .saturating_add_signed(self.scroll as isize);
            self.parser.screen_mut().set_scrollback(offset);
            self.scroll = self.scroll.fract();
        }
        if response.clicked() {
            response.request_focus();
        }
        let typing = response.has_focus() && connected && board.module.is_none() && !monitor;
        if typing {
            ui.memory_mut(|m| {
                m.set_focus_lock_filter(
                    response.id,
                    egui::EventFilter {
                        tab: true,
                        escape: true,
                        horizontal_arrows: true,
                        vertical_arrows: true,
                    },
                )
            });
            for event in ui.input(|i| i.events.clone()) {
                if let Some(data) = keyboard(event, self.parser.screen()) {
                    self.parser.screen_mut().set_scrollback(0);
                    self.write(data);
                }
            }
        }
        let painter = ui.painter_at(rect);
        let bg = Color32::from_rgb(13, 18, 24);
        painter.rect_filled(rect, 0, bg);
        if response.has_focus() {
            painter.rect_stroke(rect, 0, (1., Color32::LIGHT_BLUE), egui::StrokeKind::Inside);
        }
        let screen = self.parser.screen();
        for row in 0..dims.0.get() {
            for col in 0..dims.1.get() {
                let Some(c) = screen.cell(row, col) else {
                    continue;
                };
                let pos = rect.min + egui::vec2(col as f32 * cell.x, row as f32 * cell.y);
                let mut fg = color(c.fgcolor(), Color32::LIGHT_GRAY);
                let mut fill = color(c.bgcolor(), bg);
                if c.inverse()
                    ^ (typing
                        && !screen.hide_cursor()
                        && screen.scrollback() == 0
                        && screen.cursor_position() == (row, col))
                {
                    std::mem::swap(&mut fg, &mut fill);
                }
                if fill != bg {
                    painter.rect_filled(egui::Rect::from_min_size(pos, cell), 0, fill);
                }
                if c.has_contents() {
                    painter.text(pos, egui::Align2::LEFT_TOP, c.contents(), font.clone(), fg);
                }
            }
        }
    }
}

fn keyboard(event: Event, screen: &vt100::Screen) -> Option<Vec<u8>> {
    let bytes: &[u8] = match event {
        Event::Text(text) => return Some(text.into_bytes()),
        Event::Paste(text) if screen.bracketed_paste() => {
            return Some(format!("\x1b[200~{text}\x1b[201~").into_bytes());
        }
        Event::Paste(text) => return Some(text.into_bytes()),
        Event::Copy => b"\x03",
        Event::Cut => b"\x18",
        Event::Key {
            key,
            pressed: true,
            modifiers,
            ..
        } => match key {
            Key::Enter => b"\r",
            Key::Backspace => b"\x7f",
            Key::Escape => b"\x1b",
            Key::Tab if modifiers.shift => b"\x1b[Z",
            Key::Tab => b"\t",
            Key::Insert => b"\x1b[2~",
            Key::Delete => b"\x1b[3~",
            Key::PageUp => b"\x1b[5~",
            Key::PageDown => b"\x1b[6~",
            Key::ArrowUp
            | Key::ArrowDown
            | Key::ArrowLeft
            | Key::ArrowRight
            | Key::Home
            | Key::End => {
                let code = match key {
                    Key::ArrowUp => b'A',
                    Key::ArrowDown => b'B',
                    Key::ArrowRight => b'C',
                    Key::ArrowLeft => b'D',
                    Key::Home => b'H',
                    _ => b'F',
                };
                return Some(vec![
                    27,
                    if screen.application_cursor() {
                        b'O'
                    } else {
                        b'['
                    },
                    code,
                ]);
            }
            _ if modifiers.ctrl
                && key.name().len() == 1
                && key.name().as_bytes()[0].is_ascii_alphabetic() =>
            {
                return Some(vec![key.name().as_bytes()[0] & 31]);
            }
            _ => return None,
        },
        _ => return None,
    };
    Some(bytes.to_vec())
}

fn color(value: vt100::Color, default: Color32) -> Color32 {
    const BASE: [u32; 16] = [
        0x181818, 0xcd3131, 0x0dbc79, 0xe5e510, 0x2472c8, 0xbc3fbc, 0x11a8cd, 0xe5e5e5, 0x666666,
        0xf14c4c, 0x23d18b, 0xf5f543, 0x3b8eea, 0xd670d6, 0x29b8db, 0xffffff,
    ];
    match value {
        vt100::Color::Default => default,
        vt100::Color::Rgb(r, g, b) => Color32::from_rgb(r, g, b),
        vt100::Color::Idx(n @ 0..=15) => {
            let [_, r, g, b] = BASE[n as usize].to_be_bytes();
            Color32::from_rgb(r, g, b)
        }

        vt100::Color::Idx(n @ 16..=231) => {
            let x = n - 16;
            let v = |i: u8| if i == 0 { 0 } else { 55 + i * 40 };
            Color32::from_rgb(v(x / 36), v(x / 6 % 6), v(x % 6))
        }
        vt100::Color::Idx(n) => Color32::from_gray(8 + (n - 232) * 10),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pico_port_requires_the_configured_bridge_not_a_direct_c3() {
        let module: crate::Module = toml::from_str("id='A'\nport='COM10'").unwrap();
        let mut state = State::default();
        state.frame("HELLO A", &module.peer());
        state.frame("SERVO 1 1", &module.peer());
        assert!(state.hello.is_none());
        state.frame("HELLO PICO2:A", &module.peer());
        state.frame("SERVO 1 1", &module.peer());
        assert_eq!(state.incoming.back().unwrap(), "SERVO 1 1");
    }

    #[test]
    fn controls_require_a_verified_pico_and_are_dropped_on_disconnect() {
        let link = Link::default();
        link.send("INPUT OK".into());
        assert!(link.0.lock().unwrap().outgoing.is_empty());
        link.0.lock().unwrap().frame("HELLO PICO2:A", "PICO2:A");
        assert!(link.verified());
        link.send("INPUT NEXT".into());
        let mut state = link.0.lock().unwrap();
        let bytes = state.outgoing.front().unwrap();
        assert_eq!(
            decode(bytes.strip_suffix(b"\n").unwrap()),
            Some("INPUT NEXT")
        );
        state.disconnect("Lost".into());
        assert!(state.outgoing.is_empty());
        drop(state);
        assert!(!link.verified());
    }

    #[test]
    fn overrides_reach_peer_and_auto_restores_physics_without_losing_ir_edges() {
        let link = Link::default();
        let worker = crate::worker::start(link.clone());
        let wait_for = |expected: [&str; 5]| {
            let start = Instant::now();
            loop {
                assert!(
                    start.elapsed() < Duration::from_secs(5),
                    "waiting for {expected:?}"
                );
                thread::sleep(Duration::from_millis(50));
                let mut state = link.0.lock().unwrap();
                state.frame("HELLO A", "A");
                while let Some(line) = state.outgoing.pop_front() {
                    let payload = decode(line.strip_suffix(b"\n").unwrap()).unwrap();
                    let fields: Vec<_> = payload.split_ascii_whitespace().collect();
                    if fields[2..] == expected {
                        return;
                    }
                }
            }
        };
        wait_for(["36000", "0", "0", "0", "1"]);
        worker.lock().unwrap().manual = crate::worker::Overrides {
            servo: Some(10.),
            blocked: Some(true),
            grams: Some(18.125),
        };
        wait_for(["18125", "1", "1", "0", "0"]);
        worker.lock().unwrap().manual = Default::default();
        wait_for(["36000", "0", "1", "0", "1"]);
    }

    #[test]
    fn virtual_peer_observes_one_release_and_two_distinct_acknowledgements() {
        let link = Link::default();
        let worker = crate::worker::start(link.clone());
        let mut decoder = Decoder::default();
        let mut feed = |payload: &str| {
            let line = format!("@H1 {payload}*{:02X}\n", checksum(payload));
            decoder.feed(&mut link.0.lock().unwrap(), "A", line.as_bytes());
        };
        for (id, target) in [(0, 0), (1, 1), (2, 0)] {
            feed("HELLO A");
            if id > 0 {
                feed(&format!("SERVO {id} {target}"))
            }
            let start = Instant::now();
            loop {
                assert!(
                    start.elapsed() < Duration::from_secs(6),
                    "leg {id}: {}",
                    worker.lock().unwrap().status
                );
                thread::sleep(Duration::from_millis(50));
                feed("HELLO A");
                let Some(line) = link.0.lock().unwrap().outgoing.pop_front() else {
                    continue;
                };
                let payload = decode(line.strip_suffix(b"\n").unwrap()).unwrap();
                let fields: Vec<_> = payload.split_ascii_whitespace().collect();
                if fields[5] == id.to_string() && fields[6] == "1" {
                    if id == 0 {
                        assert_eq!(fields[2], "36000")
                    }
                    if id == 2 {
                        assert_eq!(&fields[2..5], ["30000", "0", "1"])
                    }
                    break;
                }
            }
        }
    }

    #[test]
    fn ansi_cursor_modes_and_control_input() {
        let mut parser = vt100::Parser::default();
        let up = Event::Key {
            key: Key::ArrowUp,
            physical_key: None,
            pressed: true,
            repeat: false,
            modifiers: egui::Modifiers::NONE,
        };
        assert_eq!(keyboard(up.clone(), parser.screen()).unwrap(), b"\x1b[A");
        parser.process(b"\x1b[?1h");
        assert_eq!(keyboard(up, parser.screen()).unwrap(), b"\x1bOA");
        assert_eq!(keyboard(Event::Copy, parser.screen()).unwrap(), b"\x03");
    }

    #[test]
    fn fragmented_frames_and_identity_gate() {
        let link = Link::default();
        let mut rx = Decoder::default();
        let mut feed = |bytes: &[u8]| rx.feed(&mut link.0.lock().unwrap(), "A", bytes);
        feed(&[b'x'; MAX_LINE]);
        feed(b"@H1 HELLO A*23\nboot\r\n@H1 SERVO 1 1*5D\n@H1 HEL");
        link.send("SENSOR 3".into());
        assert!(link.0.lock().unwrap().outgoing.is_empty());
        assert_eq!(link.receive(), None);
        feed(b"LO A*23\r\n@H1 SERVO 1 1*5d\n@H1 SERVO 1 1*50\n@H1 SERVO 1 1*5D\n");
        assert_eq!(link.receive().as_deref(), Some("HELLO A"));
        assert_eq!(link.receive().as_deref(), Some("SERVO 1 1"));
        assert_eq!(link.receive(), None);
        link.send("SENSOR 7 36000 0 3 1 1".into());
        assert_eq!(
            link.0.lock().unwrap().outgoing[0],
            b"@H1 SENSOR 7 36000 0 3 1 1*17\n"
        );
        feed(b"@H1 HELLO B*20\n@H1 SERVO 1 1*5D\n");
        assert_eq!(link.receive().as_deref(), Some("DISCONNECTED"));
        assert_eq!(link.receive(), None);
        assert!(link.0.lock().unwrap().outgoing.is_empty());
    }

    #[test]
    fn disconnect_drops_stale_data_and_requires_new_hello() {
        let link = Link::default();
        let mut state = link.0.lock().unwrap();
        state.frame("HELLO A", "A");
        state.frame("SERVO 1 1", "A");
        state.disconnect("Lost".into());
        state.frame("SERVO 2 1", "A");
        drop(state);
        link.send("SENSOR 3".into());
        assert!(link.0.lock().unwrap().outgoing.is_empty());
        assert_eq!(link.receive().as_deref(), Some("DISCONNECTED"));
        assert_eq!(link.receive(), None);
    }
}
