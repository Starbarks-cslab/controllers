# controllers

Firmware for the Smart Coffee Capsules Dispenser. Two independent ESP-IDF projects, both running FreeRTOS:

| Folder | Role | Chip |
|---|---|---|
| `main-controller/` | One per dispenser: user input, server and broker communication, module coordination | ESP32-S3 (8 MB flash) |
| `module-controller/` | One per capsule flavor: dispense, verify and publish status using the HX711, IR sensor and servo | ESP32-C3 (4 MB flash) |

The [Windows HIL bench](simulation/README.md) runs the rail mechanics in MuJoCo.
The Pico 2 emulates peripherals at the GPIO pins. Only the separate
[display build](simulation/s3) adds the USB/TCP LCD mirror.

Using UTC synchronization from `pool.ntp.org`

## Prerequisites

- ESP-IDF v6.1, installed with the [ESP-IDF Installation Manager](https://docs.espressif.com/projects/idf-im-ui/en/latest/). It brings the compilers for both chips, CMake, Ninja, Python and esptool. FreeRTOS is part of ESP-IDF.

## Build and flash

```sh
make build
make flash PORT=COM9
make flash-monitor PORT=COM9
make monitor PORT=COM9

# lists the serial ports and which controller is on each
make ports
```

## Test relay

Networking laternative for local development

In the main controller's `idf.py menuconfig`, enable Allow HTTP for local development and Use reverse TCP tunnel for API testing, then flash.

With the server running at `127.0.0.1:18080` and the ESP on the same Wi-Fi, run `make relay ESP_IP=<ESP-IP>`.

## Main controller input

Connect the rotary encoder A/B to ESP32-S3 GPIO13/14 and OK/Cancel to
GPIO15/16 respectively. The inputs use internal pull-ups; switches close to
ground. One full quadrature cycle produces one step. Buttons debounce for
20 ms. See [input_pins.h](main-controller/main/drivers/include/input_pins.h).

Card sign-in is unavailable until the physical NFC reader driver is integrated.
The serial console no longer accepts card or control commands.

## Tests

Hardware and server reachability tests in `tests/`

Run the encoder and button tests from `main-controller` with a host C compiler:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -I main\drivers tests\input_state_test.c -o build\input_state_test.exe
.\build\input_state_test.exe
```
