mod console;
mod lcd;
mod plant;
mod worker;

use eframe::egui::{self, Color32, TextureHandle, TextureOptions, vec2};
use serde::Deserialize;
use std::{
    path::Path,
    sync::{
        Arc, Mutex,
        atomic::{AtomicUsize, Ordering},
    },
    time::Duration,
};

#[derive(Deserialize)]
struct Config {
    listen: Option<String>,
    lcd_port: Option<String>,
    baud: u32,
    s3: String,
    modules: Vec<Module>,
    #[serde(default)]
    module_logs: Vec<ModuleLog>,
}
#[derive(Deserialize)]
struct ModuleLog {
    id: String,
    port: String,
}
#[derive(Deserialize)]
struct Module {
    id: String,
    port: String,
    #[serde(default)]
    pico2: bool,
}

impl Module {
    fn peer(&self) -> String {
        if self.pico2 {
            format!("PICO2:{}", self.id)
        } else {
            self.id.clone()
        }
    }
}

#[derive(Default)]
struct Terminals {
    tabs: Vec<(String, console::Console)>,
    active: usize,
}

impl Terminals {
    fn show(&mut self, ui: &mut egui::Ui, title: &str, empty: &str) {
        ui.horizontal(|ui| {
            ui.strong(title);
            egui::ScrollArea::horizontal().show(ui, |ui| {
                ui.horizontal(|ui| {
                    for (i, (name, _)) in self.tabs.iter().enumerate() {
                        ui.selectable_value(&mut self.active, i, name.as_str());
                    }
                });
            });
        });
        if let Some((_, console)) = self.tabs.get_mut(self.active) {
            ui.push_id(self.active, |ui| console.ui(ui));
        } else {
            ui.weak(empty);
        }
    }
}

struct Bench {
    config: Config,
    main: console::Console,
    pico: Terminals,
    modules: Terminals,
    visible: [bool; 3],
    camera: std::sync::mpsc::Sender<worker::Motion>,
    monitor: Option<(egui::Vec2, f32)>,
    states: Vec<worker::State>,
    selected: Arc<AtomicUsize>,
    view: worker::View,
    lcd: Arc<Mutex<lcd::Display>>,
    scene: Option<TextureHandle>,
    screen: Option<TextureHandle>,
    error: String,
    card: String,
}

impl Bench {
    fn new(config: Config) -> Self {
        let main = console::Console::new(
            config.s3.clone(),
            config.baud,
            None,
            Some("../main-controller".into()),
        );
        let mut pico = Terminals::default();
        let mut modules = Terminals::default();
        let mut states = Vec::new();
        for module in &config.modules {
            let port = console::Console::new(
                module.port.clone(),
                config.baud,
                Some(module.peer()),
                (!module.pico2).then(|| "../module-controller".into()),
            );
            states.push(worker::start(port.link()));
            let group = if module.pico2 {
                &mut pico
            } else {
                &mut modules
            };
            group.tabs.push((module.id.clone(), port));
        }
        for log in &config.module_logs {
            modules.tabs.push((
                log.id.clone(),
                console::Console::new(log.port.clone(), config.baud, None, None),
            ));
        }
        let selected = Arc::new(AtomicUsize::new(0));
        let (camera, motions) = std::sync::mpsc::channel();
        Self {
            visible: [true; 3],
            monitor: None,
            main,
            pico,
            modules,
            camera,
            view: worker::viewport(states.clone(), selected.clone(), motions),
            lcd: match &config.lcd_port {
                Some(port) => lcd::usb(port.clone(), config.baud),
                None => lcd::listen(config.listen.clone().expect("validated TCP listener")),
            },
            config,
            states,
            selected,
            scene: None,
            screen: None,
            error: String::new(),
            card: String::new(),
        }
    }

    fn motion(&mut self, action: plant::Camera, dx: f32, dy: f32) {
        if self.camera.send((action, dx, dy)).is_err() {
            self.error = "Camera renderer stopped".into();
        }
    }

    fn camera_ui(&mut self, ui: &mut egui::Ui, width: f32) {
        use egui::PointerButton::{Middle, Primary, Secondary};
        use plant::Camera;
        let Some(t) = &self.scene else { return };
        let height = width * 0.75;
        let response = ui.add(
            egui::Image::new((t.id(), vec2(width, height))).sense(egui::Sense::click_and_drag()),
        );
        if response.clicked() || response.drag_started() || response.is_pointer_button_down_on() {
            response.request_focus();
        }
        if response.has_focus() {
            ui.painter().rect_stroke(
                response.rect,
                0,
                (2., Color32::LIGHT_BLUE),
                egui::StrokeKind::Inside,
            );
            let shift = ui.input(|i| i.modifiers.shift);
            let delta = response.drag_delta() / height;
            if response.dragged_by(Primary) {
                self.motion(
                    if shift {
                        Camera::OrbitHorizontal
                    } else {
                        Camera::Orbit
                    },
                    delta.x,
                    delta.y,
                );
            } else if response.dragged_by(Secondary) {
                self.motion(
                    if shift {
                        Camera::PanHorizontal
                    } else {
                        Camera::Pan
                    },
                    delta.x,
                    delta.y,
                );
            } else if response.dragged_by(Middle) {
                self.motion(Camera::Zoom, 0., delta.y);
            }
            if response.hovered() {
                let wheel = ui.input(|i| i.smooth_scroll_delta.y);
                if wheel != 0. {
                    self.motion(Camera::Zoom, 0., -wheel / 300.);
                }
            }
        }
        ui.horizontal_wrapped(|ui| {
            if ui.button("Reset view").clicked() || response.double_clicked() {
                self.motion(Camera::Reset, 0., 0.);
            }
            ui.small("Click to focus  |  Left: orbit  Right: pan  Wheel: zoom");
        });
    }
}

fn controls(ui: &mut egui::Ui, state: &worker::State) {
    let (mut manual, command, sample) = {
        let s = state.lock().unwrap();
        (s.manual, s.command, s.sample)
    };
    ui.separator();
    ui.horizontal(|ui| {
        ui.strong("Sensor / actuator overrides");
        if ui.button("Auto all").clicked() {
            manual = Default::default();
        }
    });
    ui.spacing_mut().slider_width = (ui.available_width() - 205.).clamp(60., 260.);
    egui::Grid::new("overrides")
        .spacing(vec2(8., 4.))
        .show(ui, |ui| {
            ui.label("Servo");
            let mut servo = manual.servo.unwrap_or(command);
            if ui
                .add(
                    egui::Slider::new(&mut servo, 0.0..=90.)
                        .suffix("°")
                        .fixed_decimals(1),
                )
                .changed()
            {
                manual.servo = Some(servo);
            }
            if ui
                .selectable_label(manual.servo.is_none(), "Auto")
                .clicked()
            {
                manual.servo = None;
            }
            ui.end_row();
            ui.label("IR");
            let blocked = manual.blocked.unwrap_or(sample[1] != 0);
            ui.horizontal(|ui| {
                if ui.selectable_label(!blocked, "Clear").clicked() {
                    manual.blocked = Some(false);
                }
                if ui.selectable_label(blocked, "Blocked").clicked() {
                    manual.blocked = Some(true);
                }
            });
            if ui
                .selectable_label(manual.blocked.is_none(), "Auto")
                .clicked()
            {
                manual.blocked = None;
            }
            ui.end_row();
            ui.label("Weight");
            let mut weight = manual.grams.unwrap_or(sample[0] as f64 / 1000.);
            if ui
                .add(
                    egui::Slider::new(&mut weight, 0.0..=100.)
                        .suffix(" g")
                        .fixed_decimals(3),
                )
                .changed()
            {
                manual.grams = Some(weight);
            }
            if ui
                .selectable_label(manual.grams.is_none(), "Auto")
                .clicked()
            {
                manual.grams = None;
            }
            ui.end_row();
        });
    state.lock().unwrap().manual = manual;
}

fn texture(ui: &egui::Ui, slot: &mut Option<TextureHandle>, name: &str, image: egui::ColorImage) {
    if let Some(t) = slot {
        t.set(image, TextureOptions::NEAREST)
    } else {
        *slot = Some(ui.ctx().load_texture(name, image, TextureOptions::NEAREST))
    }
}

impl eframe::App for Bench {
    fn ui(&mut self, ui: &mut egui::Ui, _: &mut eframe::Frame) {
        ui.ctx().request_repaint_after(Duration::from_millis(33));
        let viewport = ui.input(|i| i.viewport().clone());
        if let Some(size) = viewport.monitor_size {
            let monitor = (size, ui.ctx().pixels_per_point());
            if self.monitor != Some(monitor) {
                self.monitor = Some(monitor);
                if viewport.maximized != Some(true)
                    && viewport.fullscreen != Some(true)
                    && let Some(rect) = viewport.inner_rect
                {
                    let limit = (size - vec2(24., 88.)).max(vec2(900., 540.));
                    let fitted = rect.size().min(limit);
                    if fitted != rect.size() {
                        ui.ctx()
                            .send_viewport_cmd(egui::ViewportCommand::InnerSize(fitted));
                    }
                }
                ui.ctx().request_repaint();
            }
        }
        let mint = Color32::from_rgb(105, 218, 189);
        egui::Panel::top("header").show(ui, |ui| {
            ui.horizontal_wrapped(|ui| {
                ui.heading("Dispenser  /  HIL");
                ui.separator();
                ui.label("Terminals");
                ui.checkbox(&mut self.visible[0], "Main controller");
                ui.checkbox(&mut self.visible[1], "Pico 2");
                ui.checkbox(&mut self.visible[2], "Modules");
            });
        });
        let count = self.visible[1..].iter().filter(|&&v| v).count();
        if count > 0 {
            let height = ui.available_height();
            egui::Panel::bottom("terminals")
                .resizable(true)
                .default_size(height * 0.32)
                .size_range((height * 0.19).max(100.)..=(height - 410.).max(100.))
                .show(ui, |ui| {
                    ui.columns(count, |cols| {
                        if self.visible[1] {
                            cols[0].push_id("pico", |ui| {
                                self.pico.show(ui, "Pico 2", "No Pico bridge configured")
                            });
                        }
                        if self.visible[2] {
                            cols[count - 1].push_id("modules", |ui| {
                                self.modules.show(
                                    ui,
                                    "Modules",
                                    "Configure module_logs in bench.toml",
                                )
                            });
                        }
                    });
                });
        }
        egui::CentralPanel::default().show(ui, |ui| {
            ui.columns(if self.visible[0] { 3 } else { 2 }, |cols| {
                let left = &mut cols[0];
                let mut index = self.selected.load(Ordering::Relaxed);
                left.horizontal_wrapped(|ui| {
                    ui.colored_label(mint, "MUJOCO");
                    for (i, m) in self.config.modules.iter().enumerate() {
                        if ui.selectable_value(&mut index, i, &m.id).changed() {
                            self.selected.store(index, Ordering::Relaxed);
                        }
                    }
                });
                if let Some(image) = self.view.lock().unwrap().take() {
                    match image {
                        Ok(image) => texture(left, &mut self.scene, "rail", image),
                        Err(e) => self.error = e,
                    }
                }
                if !self.error.is_empty() {
                    left.colored_label(Color32::LIGHT_RED, &self.error);
                }
                let width = left
                    .available_width()
                    .min((left.available_height() - 110.).max(100.) * 4. / 3.);
                self.camera_ui(left, width);
                let state = self.states[index].lock().unwrap();
                left.monospace(format!(
                    "{}   |   {:.1} g   |   IR {}   |   {:.1} deg",
                    state.status,
                    state.sample[0] as f32 / 1000.,
                    if state.sample[1] == 1 {
                        "blocked"
                    } else {
                        "clear"
                    },
                    state.pose.first().copied().unwrap_or_default().to_degrees()
                ));
                left.monospace(format!(
                    "Request {}    Beam entries {}    {:.2}x    Lag {} ms",
                    state.request, state.sample[2], state.factor, state.lag_ms
                ));
                drop(state);
                if self.visible[0] {
                    cols[2].strong("Main controller");
                    self.main.ui(&mut cols[2]);
                }
                let lcd_height = (cols[1].available_height() - 206.).max(140.);
                egui::ScrollArea::vertical().show(&mut cols[1], |right| {
                    right.colored_label(mint, "ESP32-S3   /   LVGL    480 x 320");
                    let mut display = self.lcd.lock().unwrap();
                    if display.dirty {
                        texture(right, &mut self.screen, "S3", display.image.clone());
                        display.dirty = false;
                    }
                    let status = display.status.clone();
                    drop(display);
                    if let Some(t) = &self.screen {
                        let width = right.available_width().min(480.).min(lcd_height * 1.5);
                        right.image((t.id(), vec2(width, width * 2. / 3.)));
                    }
                    right.small(status);
                    right.horizontal_wrapped(|ui| {
                        for (button, command) in [
                            ("Encoder -", "encoder -1"),
                            ("Encoder +", "encoder 1"),
                            ("OK", "ok"),
                            ("Cancel", "cancel"),
                        ] {
                            if ui.button(button).clicked() {
                                self.main.input(command)
                            }
                        }
                    });
                    right.horizontal(|ui| {
                        ui.label("RFID");
                        ui.add(
                            egui::TextEdit::singleline(&mut self.card)
                                .desired_width((ui.available_width() - 80.).max(60.)),
                        );
                        if ui
                            .add_enabled(
                                !self.card.is_empty() && !self.card.contains(['\r', '\n']),
                                egui::Button::new("Present"),
                            )
                            .clicked()
                        {
                            self.main.input(&format!("card {}", self.card));
                        }
                    });
                    right.push_id(index, |ui| controls(ui, &self.states[index]));
                });
            });
        });
    }
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let path = Path::new("bench.toml");
    if !path.try_exists()? {
        use std::io::Write;
        std::fs::File::create_new(path)
            .and_then(|mut file| file.write_all(include_bytes!("../bench.example.toml")))
            .map_err(|e| format!("Cannot create bench.toml: {e}"))?;
        eprintln!(
            "Created bench.toml. Set COM ports, module IDs and display transport before connecting boards."
        );
    }
    let text = std::fs::read_to_string(path).map_err(|e| format!("Cannot read bench.toml: {e}"))?;
    let config: Config = toml::from_str(&text).map_err(|e| format!("Invalid bench.toml: {e}"))?;
    let mut ports = std::collections::HashSet::from([config.s3.to_uppercase()]);
    if config.listen.is_some() == config.lcd_port.is_some() {
        return Err(
            "Configure exactly one display transport: lcd_port (USB) or listen (TCP)".into(),
        );
    }
    if let Some(port) = &config.lcd_port
        && !ports.insert(port.to_uppercase())
    {
        return Err("The USB LCD port must be separate from the S3 console".into());
    }
    let mut ids = std::collections::HashSet::new();
    if config.modules.is_empty()
        || config
            .modules
            .iter()
            .any(|m| m.id.is_empty() || !ids.insert(&m.id) || !ports.insert(m.port.to_uppercase()))
        || config
            .module_logs
            .iter()
            .any(|m| m.id.trim().is_empty() || !ports.insert(m.port.to_uppercase()))
        || ports.iter().any(|p| {
            !p.strip_prefix("COM")
                .is_some_and(|n| n.parse::<u16>().is_ok_and(|v| v > 0))
        })
    {
        return Err("Configure distinct COM ports and at least one unique C3 module ID".into());
    }
    if !Path::new("assets/rail.xml").is_file() {
        return Err("Missing assets/rail.xml".into());
    }
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_inner_size([1280., 920.])
            .with_min_inner_size([900., 540.])
            .with_clamp_size_to_monitor_size(true)
            .with_icon(eframe::icon_data::from_png_bytes(include_bytes!(
                "../assets/starbarks-icon-compact.png"
            ))?),
        ..Default::default()
    };
    eframe::run_native(
        "Dispenser Test Bench",
        options,
        Box::new(move |_| Ok(Box::new(Bench::new(config)))),
    )?;
    Ok(())
}
