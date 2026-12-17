# S3 display

The panel defaults to **off**. In `idf.py menuconfig` → **Machine display**,
enable the ILI9488 SPI panel to use the LVGL 9.3 screen.
For a separate display build from `main-controller`:

```powershell
idf.py -B build\lcd -D "SDKCONFIG=$PWD\build\lcd\sdkconfig" menuconfig
idf.py -B build\lcd build
```

Set the Wi-Fi and API options locally. No card identifier is rendered.

## Starbarks interface

The [480 x 320 Figma frames](https://www.figma.com/design/CBDtbsJMAL8jrXWcbKgiKK/Starbarks?node-id=1-6)
provide the static artwork. `starbarks.rgb565` contains 14 crops in the order
of the artwork enum in `machine_display.c`. Each has little-endian uint16
width and height followed by tightly packed, little-endian RGB565 pixels.
The display build embeds this file directly in flash.

LVGL uses the actual machine, session and selection states, not the prototype's
timed navigation. Once signed in, rotate to select a bay, press OK to dispense
or Cancel to sign out. The NFC input driver is pending.
An X indicates an unavailable module. The footer uses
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
input GPIOs 13–16, S3 straps, USB 19/20, flash/PSRAM 26–37, and console 43/44. Check custom
console routing and board-specific allocations separately.

## Timing

One priority-2 task runs LVGL, samples firmware state every 100 ms and uses a
3,840-byte partial draw buffer. The panel has a separate 5,760-byte DMA buffer;
the next address command waits for previous DMA completion before reuse.
Check boot heap logs and minimum
free heap with BLE, Wi-Fi and API requests active. For more headroom select
**Standard C functions** under LVGL memory settings (`LV_USE_CLIB_MALLOC`)
instead of the dedicated 64 KiB pool, and optimize for size under compiler
options. Recheck app size and runtime heap whenever adding components.
