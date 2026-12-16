# S3 display

Both outputs default to **off**. In `idf.py menuconfig` → **Machine display**,
enable the panel, the USB or TCP mirror, or both. Either enables the same LVGL 9.3
screen. For a separate development build from `main-controller`:

```powershell
idf.py -B build\lcd -D "SDKCONFIG=$PWD\build\lcd\sdkconfig" menuconfig
idf.py -B build\lcd build
```

Set the Wi-Fi and API options locally. For the bench enable
`MACHINE_MOCK_INPUT` and `MACHINE_DISPLAY_MIRROR`. For USB, select the UART
console and no secondary console, then enable `MACHINE_MIRROR_USB`. The UART
handles controls and logs; native USB Serial/JTAG carries pixels only.

For TCP instead, leave `MACHINE_MIRROR_USB` off and set `MACHINE_MIRROR_IPV4`
to the listening PC's private IPv4 address. Start the listener on TCP 47832
or change `MACHINE_MIRROR_PORT` on both ends. The connection is outbound,
unencrypted and unauthenticated: use a trusted, isolated development network.
No card identifier is rendered. The viewer has no input or control channel.

## Starbarks interface

The [480 x 320 Figma frames](https://www.figma.com/design/CBDtbsJMAL8jrXWcbKgiKK/Starbarks?node-id=1-6)
provide the static artwork. `starbarks.rgb565` contains 14 crops in the order
of the artwork enum in `machine_display.c`. Each has little-endian uint16
width and height followed by tightly packed, little-endian RGB565 pixels.
The display build embeds this file directly in flash.

LVGL uses the actual machine, session and selection states, not the prototype's
timed navigation. Scan a badge, rotate to select a bay, press OK to dispense
or Cancel to sign out. An X indicates an unavailable module. The footer uses
flavor, BLE availability and measured mass instead of sample coffee attributes.
The controller reports a single pending operation until the module returns a
result; the UI does not simulate a separate validation timer.

## Provisional hardware

The project targets an ESP32-S3 with 8 MB flash and does not require PSRAM.
Check the actual board/module revision, schematic, voltage levels and display
marking before enabling `MACHINE_DISPLAY_PANEL`. This expects **ILI9488, four-wire
SPI, 320×480** rotated to 480×320, BGR panel order, RGB666 on the wire. It
does not support ILI9341 (240×320), parallel modules or touch.

| SPI2 signal | Default GPIO |
|---|---:|
| SCLK (20 MHz) | 12 |
| MOSI / SDI | 11 |
| CS | 10 |
| D/C | 9 |
| Reset, active low | 8 |
| Backlight enable, active high | 7 |

Use a common ground and an appropriate backlight driver, **not** a GPIO as
the LED supply. No MISO is needed. Pin validation excludes maintenance GPIO4,
S3 straps, USB 19/20, flash/PSRAM 26–37, and console 43/44. Check custom
console routing and board-specific allocations separately.

## Timing and transport

One priority-2 task runs LVGL, samples firmware state every 100 ms and uses a
3,840-byte partial draw buffer. The panel has a separate 5,760-byte DMA buffer;
the next address command waits for previous DMA completion before reuse.
On ESP-IDF 6.1 the combined display + mock-input build left only 25,648 bytes
of app partition space and 116,645 bytes of unallocated DIRAM at link time.
This is not a runtime heap measurement. Check boot heap logs and minimum
free heap with BLE, Wi-Fi and API requests active. For more headroom select
**Standard C functions** under LVGL memory settings (`LV_USE_CLIB_MALLOC`)
instead of the dedicated 64 KiB pool, and optimize for size under compiler
options. Recheck app size and runtime heap whenever adding components.

On USB the bench sends `?` on open and scans for `LCDSTART` before decoding.
The S3 sends `LCD0` with twelve zero bytes after a second of inactivity.
This does not advance the sequence. After a three-second read timeout the
bench reopens the port and requests a fresh screen.

Each rectangle has a 16-byte header: ASCII `LCD1`, then `x`, `y`, `width`,
`height` (unsigned 16-bit), then `sequence` (unsigned 32-bit, starts at zero
per connection), all little endian. Payload: `width * height` little-endian
RGB565 words in row-major order, no padding, at most 1,920 pixels. Coordinates
are relative to the top left. TCP reads may split or combine frames.

Two slots isolate the priority-1 sender from LVGL. A new connection or a
queue overflow schedules a complete redraw in four-row stripes, paced by
free slots. On TCP the sender retries after two seconds on disconnect. An unchanged
screen can remain silent indefinitely; TCP keepalive checks idle links.
There is no TCP application heartbeat. Close malformed streams and
reconnect to resynchronize.
