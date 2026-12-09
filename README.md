# controllers

Firmware for the Smart Coffee Capsules Dispenser. Two independent ESP-IDF projects, both running FreeRTOS:

| Folder | Role | Chip |
|---|---|---|
| `main-controller/` | One per dispenser: user input, server and broker communication, module coordination | ESP32-S3 (8 MB flash) |
| `module-controller/` | One per capsule flavor: load cell, servo, IR sensor | ESP32-C3 (4 MB flash) |

The task sets come from the group report in the `docs` repo. Every task currently only logs; drivers and communication are not implemented yet.

## Prerequisites

ESP-IDF v6.1, installed with the [ESP-IDF Installation Manager](https://docs.espressif.com/projects/idf-im-ui/en/latest/). It brings the compilers for both chips, CMake, Ninja, Python and esptool. FreeRTOS is part of ESP-IDF. No IDE is needed.

## Build and flash

### With make

Inside `main-controller` or `module-controller`, on Windows or Linux:

```
make build
make flash PORT=COM9
make flash-monitor PORT=COM9
make monitor PORT=COM9
make ports
```

`make ports` lists the serial ports and which controller is on each. It asks every board for its chip type, which resets it.

Each rule activates ESP-IDF for that command if the shell has not done it, so no setup is needed first. It does not activate the shell itself. `PORT` is optional, but set it when both boards are plugged in. If ESP-IDF is installed somewhere else, pass the activation script with `IDF_ACTIVATE=<path>`; the defaults are in `tools/idf.ps1` (Windows) and `tools/idf.sh` (Linux). Windows needs GNU make installed.

### With idf.py

Activate the environment once per PowerShell window (the path is where the installer put it):

```powershell
. C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1
```

Then, inside `main-controller` or `module-controller`:

```powershell
idf.py build
idf.py -p COM9 flash monitor
```

Replace `COM9` with the board's port; `Get-PnpDevice -Class Ports -PresentOnly` lists them. `Ctrl+]` leaves the monitor. `idf.py menuconfig` changes the configuration and `idf.py fullclean` discards the build.

The chip target and flash size come from each project's `sdkconfig.defaults`, so `idf.py set-target` is not needed. The generated `sdkconfig` is not committed; delete it after editing `sdkconfig.defaults` so the new defaults apply.

On the S3 devkit, flash through the UART connector. The other connector is the chip's native USB, which the NFC reader will use.

## Main controller startup

Before starting its tasks, the main controller connects to Wi-Fi and fetches
the configured device and expected modules. Configure the SSID, password and
API base URL under **Main controller network** in `idf.py menuconfig`. Use an
address reachable by the ESP32, not `localhost`.

For the local HTTP server, enable **Allow HTTP for local development** in the
same menu. HTTP exposes the device key and response: use it only on a trusted
development network with demo credentials. The current startup configuration
uses the demo device ID and key. The server must already contain the bootstrapped
demo device. Avoid committing the generated `sdkconfig`, which contains the
Wi-Fi password. HTTPS startup requires configuring a trusted CA certificate
in the code; it is not configured yet.

If connection or retrieval fails, startup logs the error and does not start the
application tasks; restart the controller to try again. On success, tasks can
read the retained `machine_snapshot` struct, including its `device`, `modules`
array and `module_count`. Its strings are owned by the snapshot. This is the
server's expected configuration, not BLE discovery.
For example, after checking `module_count > 0`, a task can read
`machine_snapshot->modules[0].flavor_id`.

Wi-Fi disconnect logs include the ESP-IDF reason code. A failure during
authentication occurs before any API request; check the configured SSID and
password and the access point's security settings before troubleshooting HTTP.

The shared ESP-IDF component in `common/` is available to both controller
projects. `common/api/` contains the API client, snapshot parsing and JSON
field readers; `common/wifi/` provides `connect_wifi(ssid, password)`. Include
their public headers using `api/` or `wifi/` prefixes. Each controller supplies
its own Wi-Fi settings.

## Tasks

Each task lives in its own file under `main/`, in the folder of the operation mode it belongs to (see below). Priorities, stack sizes, periods and core assignments are in `main/task_config.h`. They are placeholders: the report does not define them yet.

### Main controller

| ID | Task | File | Type | Woken by |
|---|---|---|---|---|
| S3-01 | User Input | `working/user_input.c` | Aperiodic | `user_input_queue` |
| S3-02 | Data Dispatcher | `working/data_dispatcher.c` | Aperiodic | `data_queue` |
| S3-03 | Service Dispatcher | `working/service_dispatcher.c` | Aperiodic | `service_queue` |
| S3-04 | Module Receiver | `working/module_receiver.c` | Aperiodic | `module_queue` |
| S3-05 | Status and Logging | `working/status_logging.c` | Periodic | timer |
| S3-06 | Built-In Self-Tests | `idle/self_test.c` | Periodic | timer |

The Module Receiver forwards each module status to the Data Dispatcher.

### Module controller

| ID | Task | File | Type | Woken by |
|---|---|---|---|---|
| C3-01 | Sensors | `working/sensors.c` | Periodic | timer |
| C3-02 | Dispenser | `working/dispenser.c` | Aperiodic | `dispense_queue` |
| C3-03 | Check Dispenser | `working/check_dispenser.c` | Aperiodic | `check_queue` |
| C3-04 | Built-In Self-Tests | `idle/self_test.c` | Periodic | timer |

The Dispenser asks Check Dispenser to verify each dispense.

## Operation modes

The sources under `main/` are grouped by operation mode:

| Folder | Contents |
|---|---|
| `working/` | The tasks that serve the user |
| `idle/` | The self-tests |
| `maintenance/` | Maintenance mode: numbered tests run one at a time |

Working and idle are not separate at run time yet: a normal boot starts the tasks of both folders.

### Maintenance mode

Hold the test button while the board resets. The module controller currently skips this and enters maintenance on every boot: `MAINTENANCE_ALWAYS` in `maintenance/maintenance.h` is set to 1; set it to 0 to get the normal tasks back. Only the maintenance task starts: it runs the selected test in a `switch` and each button press moves on to the next test, from 1 to 9 and back to 1.

On the module controller the test number is shown on a 7-segment display:

| Test | What it does |
|---|---|
| 1 | `test_servo`: the potentiometer sets the servo position |
| 2 to 9 | Not defined yet |

The main controller has the same switch with no tests and no display yet; its button pin (GPIO4) is not wired, so it always boots normally.

### Module controller maintenance circuit

Pins are in `module-controller/main/maintenance/maintenance_pins.h`. The schematic and a wiring chart are in the `docs` repo under `05_schematics/`.

| Signal | C3 pin | Notes |
|---|---|---|
| Potentiometer wiper | GPIO0 | 10 k pot between GND and 3V3 through 3.3 k, so the wiper stays within the ADC range |
| Test button | GPIO1 | Other side to GND; internal pull-up |
| Display segments a b c d e f g | GPIO3 4 5 6 7 20 21 | HDSP-H101 (common anode) pins 7 6 4 2 1 9 10, each through 330 ohm; pins 3 and 8 to 3V3 |
| Servo signal | GPIO10 | Servo powered from 5V and GND with 470 uF across it |

## Open points

- The module controller is a BLE peripheral and publishes to MQTT, but the report's task set has no task for either.
- Pin assignments (other than the maintenance circuit) and the LCD type are not decided.
- The assembly libraries for the sensors and actuators are still to be written.
