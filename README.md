# controllers

Firmware for the Smart Coffee Capsules Dispenser. Two independent ESP-IDF projects, both running FreeRTOS:

| Folder | Role | Chip |
|---|---|---|
| `main-controller/` | One per dispenser: user input, server and broker communication, module coordination | ESP32-S3 (8 MB flash) |
| `module-controller/` | One per capsule flavor: BLE status with zero-valued sensor readings | ESP32-C3 (4 MB flash) |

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

## Serial mock input

For development, enable **Enable serial mock user input** in `idf.py menuconfig` and flash the firmware.
Run `python3 tools/mockgui/mockgui.py` to interact with the machine without hardware

## Scheduling analysis

The main controller has an optional [SystemView analysis workflow](main-controller/analysis/README.md).
Use `make analysis-build`, `make analysis-flash PORT=<port>`, then
`make analysis-capture` from `main-controller/` to record both cores over native
USB JTAG. Normal builds keep analysis disabled.
The [task timeline viewer](tools/analysis/README.md) supports live viewing and
replay of persisted captures. Serial captures default to one minute.

## Tests

Hardware and server reachability tests in `tests/`
