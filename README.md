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
```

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

## Tasks

Each task lives in its own file under `main/`. Priorities, stack sizes, periods and core assignments are in `main/task_config.h`. They are placeholders: the report does not define them yet.

### Main controller

| ID | Task | File | Type | Woken by |
|---|---|---|---|---|
| S3-01 | User Input | `user_input.c` | Aperiodic | `user_input_queue` |
| S3-02 | Data Dispatcher | `data_dispatcher.c` | Aperiodic | `data_queue` |
| S3-03 | Service Dispatcher | `service_dispatcher.c` | Aperiodic | `service_queue` |
| S3-04 | Module Receiver | `module_receiver.c` | Aperiodic | `module_queue` |
| S3-05 | Status and Logging | `status_logging.c` | Periodic | timer |
| S3-06 | Built-In Self-Tests | `self_test.c` | Periodic | timer |

The Module Receiver forwards each module status to the Data Dispatcher.

### Module controller

| ID | Task | File | Type | Woken by |
|---|---|---|---|---|
| C3-01 | Sensors | `sensors.c` | Periodic | timer |
| C3-02 | Dispenser | `dispenser.c` | Aperiodic | `dispense_queue` |
| C3-03 | Check Dispenser | `check_dispenser.c` | Aperiodic | `check_queue` |
| C3-04 | Built-In Self-Tests | `self_test.c` | Periodic | timer |

The Dispenser asks Check Dispenser to verify each dispense.

## Open points

- The module controller is a BLE peripheral and publishes to MQTT, but the report's task set has no task for either.
- Pin assignments and the LCD type are not decided, so no GPIO is used yet.
- The assembly libraries for the sensors and actuators are still to be written.
