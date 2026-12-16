use eframe::egui::{Color32, ColorImage};
use socket2::{SockRef, TcpKeepalive};
use std::{
    io::{self, BufReader, Read, Write},
    net::{TcpListener, TcpStream},
    sync::{Arc, Mutex},
    time::Duration,
};

pub struct Display {
    pub status: String,
    pub image: ColorImage,
    pub dirty: bool,
}
impl Display {
    fn new(status: String) -> Self {
        Self {
            status,
            image: ColorImage::filled([480, 320], Color32::BLACK),
            dirty: true,
        }
    }
}

fn rectangle(
    reader: &mut impl Read,
    expected: &mut Option<u32>,
    display: &Mutex<Display>,
) -> io::Result<()> {
    let mut header = [0; 16];
    reader.read_exact(&mut header)?;
    if &header == b"LCD0\0\0\0\0\0\0\0\0\0\0\0\0" {
        return Ok(());
    }
    let field = |i| u16::from_le_bytes([header[i], header[i + 1]]) as usize;
    let (x, y, w, h) = (field(4), field(6), field(8), field(10));
    let seq = u32::from_le_bytes(header[12..].try_into().unwrap());
    if &header[..4] != b"LCD1"
        || w == 0
        || h == 0
        || x + w > 480
        || y + h > 320
        || expected.is_some_and(|n| n != seq)
    {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "Invalid LCD rectangle or sequence gap",
        ));
    }
    let mut bytes = vec![0; w * h * 2];
    reader.read_exact(&mut bytes)?;
    let mut screen = display.lock().unwrap();
    for (i, pixel) in bytes.as_chunks::<2>().0.iter().enumerate() {
        let v = u16::from_le_bytes([pixel[0], pixel[1]]);
        screen.image.pixels_mut()[(y + i / w) * 480 + x + i % w] = Color32::from_rgb(
            ((v >> 11) * 255 / 31) as u8,
            (((v >> 5) & 63) * 255 / 63) as u8,
            ((v & 31) * 255 / 31) as u8,
        );
    }
    screen.dirty = true;
    *expected = Some(seq.wrapping_add(1));
    Ok(())
}

fn sync_usb(reader: &mut impl Read) -> io::Result<()> {
    // Discard boot text and buffered pixels from the previous viewer.
    let mut window = [0u8; 8];
    for _ in 0..65536 {
        window.rotate_left(1);
        reader.read_exact(&mut window[7..])?;
        if &window == b"LCDSTART" {
            return Ok(());
        }
    }
    Err(io::Error::new(
        io::ErrorKind::InvalidData,
        "No LCDSTART from S3",
    ))
}

fn receive_usb(port: &str, baud: u32, shared: &Mutex<Display>) -> io::Result<()> {
    let mut serial = serialport::new(port, baud)
        .dtr_on_open(false)
        .timeout(Duration::from_secs(3))
        .open()?;
    serial.clear(serialport::ClearBuffer::Input)?;
    serial.write_all(b"?")?;
    let mut reader = BufReader::new(serial);
    sync_usb(&mut reader)?;
    *shared.lock().unwrap() = Display::new(format!("S3 USB / {port}"));
    let mut expected = Some(0);
    loop {
        rectangle(&mut reader, &mut expected, shared)?;
    }
}

pub fn usb(port: String, baud: u32) -> Arc<Mutex<Display>> {
    let display = Arc::new(Mutex::new(Display::new(format!("Opening USB LCD {port}"))));
    let shared = display.clone();
    std::thread::spawn(move || {
        loop {
            if let Err(e) = receive_usb(&port, baud, &shared) {
                shared.lock().unwrap().status = format!("USB LCD {port}: {e}; retrying");
                std::thread::sleep(Duration::from_secs(2));
            }
        }
    });
    display
}

fn receive(mut stream: TcpStream, shared: &Mutex<Display>) -> io::Result<()> {
    SockRef::from(&stream).set_tcp_keepalive(
        &TcpKeepalive::new()
            .with_time(Duration::from_secs(10))
            .with_interval(Duration::from_secs(3)),
    )?;
    let mut expected = None;
    let timeout = Some(Duration::from_secs(15));
    stream.set_read_timeout(timeout)?;
    loop {
        rectangle(&mut stream, &mut expected, shared)?;
        // A static LVGL screen can stay idle indefinitely. Only time out
        // incomplete updates; keepalive detects a vanished board while idle.
        stream.set_read_timeout(None)?;
        if stream.peek(&mut [0])? == 0 {
            return Err(io::ErrorKind::UnexpectedEof.into());
        }
        stream.set_read_timeout(timeout)?;
    }
}

pub fn listen(addr: String) -> Arc<Mutex<Display>> {
    let display = Arc::new(Mutex::new(Display::new(format!("Listening on {addr}"))));
    let shared = display.clone();
    std::thread::spawn(move || {
        let listener = match TcpListener::bind(&addr) {
            Ok(l) => l,
            Err(e) => {
                shared.lock().unwrap().status = format!("{addr}: {e}");
                return;
            }
        };
        loop {
            let (stream, peer) = match listener.accept() {
                Ok(s) => s,
                Err(e) => {
                    shared.lock().unwrap().status = format!("Accept: {e}");
                    return;
                }
            };
            *shared.lock().unwrap() = Display::new(format!("S3 {peer}"));
            if let Err(e) = receive(stream, &shared) {
                shared.lock().unwrap().status = format!("Disconnected: {e}; listening on {addr}")
            }
        }
    });
    display
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn usb_reconnect_discards_stale_pixels_and_heartbeat_preserves_sequence() {
        let mut stream = &b"boot\nLCD1oldLCDSTARTLCD0\0\0\0\0\0\0\0\0\0\0\0\0LCD1\0\0\0\0\x01\0\x01\0\0\0\0\0\xe0\x07"[..];
        let display = Mutex::new(Display::new(String::new()));
        let mut seq = Some(0);
        sync_usb(&mut stream).unwrap();
        rectangle(&mut stream, &mut seq, &display).unwrap();
        rectangle(&mut stream, &mut seq, &display).unwrap();
        assert_eq!(display.lock().unwrap().image.pixels()[0], Color32::GREEN);
        assert_eq!(seq, Some(1));
    }

    #[test]
    fn last_pixel_and_invalid_updates() {
        let d = Mutex::new(Display::new(String::new()));
        let mut packet = *b"LCD1\xdf\x01\x3f\x01\x01\0\x01\0\x07\0\0\0\0\xf8";
        let mut seq = None;
        rectangle(&mut &packet[..], &mut seq, &d).unwrap();
        assert_eq!(d.lock().unwrap().image.pixels().last(), Some(&Color32::RED));
        assert!(rectangle(&mut &packet[..], &mut seq, &d).is_err());
        packet[8] = 2;
        assert!(rectangle(&mut &packet[..], &mut None, &d).is_err());
    }
}
