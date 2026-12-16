use std::ffi::{CStr, c_char, c_void};
use std::ptr::NonNull;

unsafe extern "C" {
    fn plant_open(
        path: *const c_char,
        render: i32,
        error: *mut c_char,
        nq: *mut i32,
    ) -> *mut c_void;
    fn plant_target(p: *mut c_void, degrees: f64);
    fn plant_camera(p: *mut c_void, action: i32, dx: f64, dy: f64);
    fn plant_step(p: *mut c_void, seconds: f64, sample: *mut i32, pose: *mut f64);
    fn plant_render(p: *mut c_void, pose: *const f64, rgb: *mut u8) -> i32;
    fn plant_close(p: *mut c_void);
}

// MuJoCo mjtMouse values.
#[derive(Clone, Copy)]
#[repr(i32)]
pub enum Camera {
    Reset = 0,
    Orbit,
    OrbitHorizontal,
    Pan,
    PanHorizontal,
    Zoom,
}

// The native handle and its optional WGL context stay on the creating thread.
pub struct Plant {
    ptr: NonNull<c_void>,
    render: bool,
    pub pose: Vec<f64>,
}

impl Plant {
    pub fn open(render: bool) -> Result<Self, String> {
        let mut error = [0; 1024];
        let mut nq = 0;
        let raw = unsafe {
            plant_open(
                c"assets/rail.xml".as_ptr(),
                render.into(),
                error.as_mut_ptr(),
                &mut nq,
            )
        };
        let ptr = NonNull::new(raw).ok_or_else(|| {
            unsafe { CStr::from_ptr(error.as_ptr()) }
                .to_string_lossy()
                .into_owned()
        })?;
        Ok(Self {
            ptr,
            render,
            pose: vec![0.; nq as usize],
        })
    }
    pub fn target(&mut self, degrees: f64) {
        unsafe { plant_target(self.ptr.as_ptr(), degrees.clamp(0., 90.)) }
    }
    pub fn camera(&mut self, action: Camera, dx: f32, dy: f32) {
        unsafe { plant_camera(self.ptr.as_ptr(), action as i32, dx.into(), dy.into()) }
    }
    pub fn step(&mut self) -> [i32; 4] {
        let mut sample = [0; 4];
        unsafe {
            plant_step(
                self.ptr.as_ptr(),
                0.002,
                sample.as_mut_ptr(),
                self.pose.as_mut_ptr(),
            )
        };
        sample
    }
    pub fn image(&mut self, pose: &[f64]) -> Result<eframe::egui::ColorImage, String> {
        if !self.render || pose.len() != self.pose.len() {
            return Err("Invalid renderer or pose".into());
        }
        let mut rgb = vec![0; 640 * 480 * 3];
        let err = unsafe { plant_render(self.ptr.as_ptr(), pose.as_ptr(), rgb.as_mut_ptr()) };
        if err != 0 {
            return Err(format!("MuJoCo GL error {err}"));
        }
        let mut image = eframe::egui::ColorImage::from_rgb([640, 480], &rgb);
        let (top, bottom) = image.pixels_mut().split_at_mut(640 * 240);
        for (a, b) in top
            .as_chunks_mut::<640>()
            .0
            .iter_mut()
            .zip(bottom.as_chunks_mut::<640>().0.iter_mut().rev())
        {
            a.swap_with_slice(b)
        }
        Ok(image)
    }
}
impl Drop for Plant {
    fn drop(&mut self) {
        unsafe { plant_close(self.ptr.as_ptr()) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn physical_pwm_returns_after_travel_and_drop_without_hil_dwell() {
        let mut plant = Plant::open(false).unwrap();
        let mut sample = plant.step();
        for cycle in 1..=6 {
            plant.target(90.);
            // Physical servo waits 3 ms/degree plus 100 ms, then drops for 300 ms.
            let release_ms = if cycle == 1 { 940 } else { 670 };
            for _ in 0..release_ms / 2 {
                plant.step();
            }
            plant.target(0.);
            for _ in 0..400 {
                sample = plant.step();
                if sample[3] == 1 {
                    break;
                }
            }
            assert_eq!(sample, [6000 * (6 - cycle), 0, cycle, 1]);
        }
    }

    #[test]
    fn six_single_releases_then_empty() {
        let mut p = Plant::open(false).unwrap();
        assert_eq!(p.step()[0], 36000);
        for cycle in 1..=7 {
            let mut s = [0; 4];
            for swing in [90., 0.] {
                p.target(swing);
                for _ in 0..400 {
                    s = p.step();
                    if s[3] == 1 {
                        break;
                    }
                }
                assert_eq!(s[3], 1, "jam in cycle {cycle}");
            }
            assert_eq!(
                (s[0], s[2]),
                (6000 * (6 - cycle).max(0), cycle.min(6)),
                "cycle {cycle}"
            );
        }
    }
    #[test]
    fn partial_servo_travel() {
        let mut p = Plant::open(false).unwrap();
        p.target(45.);
        for _ in 0..400 {
            p.step();
        }
        assert!((p.pose[0].to_degrees() - 6.5).abs() < 1.);
    }
    #[test]
    fn render_loaded_model() {
        let mut p = Plant::open(true).unwrap();
        p.step();
        let frame = p.image(&p.pose.clone()).unwrap();
        p.camera(Camera::Orbit, 0.2, 0.1);
        assert!(frame.pixels() != p.image(&p.pose.clone()).unwrap().pixels());
        p.camera(Camera::Reset, 0., 0.);
        assert!(frame.pixels() == p.image(&p.pose.clone()).unwrap().pixels());
        assert!(
            frame
                .pixels()
                .iter()
                .any(|c| c.g() > 100 && c.g().saturating_sub(c.r()) > 5)
        );
    }
}
