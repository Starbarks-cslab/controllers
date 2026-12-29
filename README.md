<table>
<tr>
<td><img src="./assets/logo.png" width="200" alt="Starbarks coffee logo"></td>
<td>
<h1>Starbarks coffee</h1>
<p>Smart coffee capsules dispense project for CSLAB by:</p>
<ul>
<li><a href="https://github.com/sphinx-no1">Gabriel Rocha</a> 1260460</li>
<li><a href="https://github.com/ptrkeys">Pedro Chaves</a> 1161187</li>
<li><a href="https://github.com/Sagiri719">Tiago Barros</a> 1231108</li>
</ul>
</td>
</tr>
</table>

<hr>

Firmware for the Smart Coffee Capsules Dispenser. Two independent ESP-IDF projects, both running FreeRTOS:

| Folder | Role | Chip |
|---|---|---|
| `main-controller/` | One per dispenser: user input, server and broker communication, module coordination | ESP32-S3 (8 MB flash) |
| `module-controller/` | One per capsule flavor: BLE commands, servo control, IR and weight verification | ESP32-C3 (4 MB flash) |

The main controller synchronizes UTC from `pool.ntp.org` and timestamps module
statuses received over BLE. Module controllers can use optional Wi-Fi for UTC
synchronization and direct MQTT; without Wi-Fi credentials, they use BLE only.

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

## Complete local test stack

From this directory on Linux or WSL:

```sh
make local-test
# Defaults: MAIN_PORT=COM5 MODULE_PORT=COM9
make local-test MAIN_PORT=/dev/ttyACM0 MODULE_PORT=/dev/ttyACM1
# Overrides when automatic discovery is ambiguous:
make local-test HOST_IP=10.159.99.85 ESP_IP=<main-controller-IP>
# Print the steps without starting services, building or flashing:
make local-test-plan
```

## Encoder and buttons

The main controller reads the rotary encoder on GPIO13 (A) and GPIO14 (B), OK on GPIO15 and Cancel on GPIO16
([`input_pins.h`](main-controller/main/drivers/include/input_pins.h)). All are active low with internal pull-ups.
Buttons are debounced for 20 ms. Turning the encoder so that A falls first moves forward.

## Serial mock input

The mock runs alongside the physical controls and is the only way to present a card.
For development, enable **Enable serial mock user input** in `idf.py menuconfig` and flash the firmware.
Run `python3 tools/mockgui/mockgui.py` to emulate the card and buttons.
Only the input is simulated: confirming a valid selection **can move the
physical servo and report a real dispensing event**.

## Display screens

Enable **Enable ILI9488 SPI state display** in `idf.py menuconfig`. The display
runs in landscape (480x320), using SPI2: SCLK 12, MOSI 11, DC 9, CS 10 and reset 8.

Layouts are LVGL Pro XML in [`main-controller/main/drivers/display/ui/`](main-controller/main/drivers/display/ui/).
They use the images in [`assets/`](assets/) and embedded Nunito Sans font.

To edit/export, open the UI project in LVGL Pro Editor, or use its CLI:

```sh
python3 tools/prepare_display_assets.py # Requires Pillow
npx -y -p node@24 -p @lvgl/lvglpro lvglpro login
npx -y -p node@24 -p @lvgl/lvglpro lvglpro validate main-controller/main/drivers/display/ui
npx -y -p node@24 -p @lvgl/lvglpro lvglpro generate main-controller/main/drivers/display/ui
make -C main-controller build
```

## Scheduling analysis

The main controller has an optional [SystemView analysis workflow](main-controller/analysis/README.md).
Use `make analysis-build`, `make analysis-flash PORT=<port>`, then
`make analysis-capture` from `main-controller/` to record both cores over native
USB JTAG. Normal builds keep analysis disabled.
The [task timeline viewer](tools/analysis/README.md) supports live viewing and
replay of persisted captures. Serial captures default to one minute.

## Tests

Hardware and server reachability tests are in `tests/`. See
[`tests/e2e/README.md`](tests/e2e/README.md) for opt-in pytest tests using the
real controller, BLE module, and server.
