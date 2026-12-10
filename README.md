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

In the main controller's `idf.py menuconfig`, enable Allow HTTP for local
development and Use reverse TCP tunnel for API testing, then flash.

With the server running at `127.0.0.1:18080` and the ESP on the same Wi-Fi,
run `make relay ESP_IP=<ESP-IP>`.

## Serial mock input

For development, enable **Enable serial mock user input** in `idf.py menuconfig` and flash the firmware.
Run `python3 tools/mockgui/mockgui.py` to interact with the machine without hardware

## Communication test

The optional test firmware joins Wi-Fi, synchronizes its clock, and sends
simulated status and event messages to the broker over MQTT and the server over
REST. It requires no sensors or actuators. Unlike the normal firmware, the
module test contacts the broker and server directly, rather than via BLE.
The code is in `components/comm_test/`.

The main controller sends status every five seconds, a simulated dispense every
30 seconds and a health check every 60 seconds. The module sends simulated
status every five seconds, with a weight that changes over time. The reporting
period is configurable.

Copy `comm-test.sdkconfig.example` to `comm-test.sdkconfig` and fill in the
Wi-Fi, broker and server settings. The local file is not committed. Then, inside
either controller's directory:

```sh
make comm-test
make comm-test-flash PORT=COM9
```

The test uses its own `build-comm-test/` configuration and does not modify the
normal build. Flash the normal firmware again with `make flash`. Check the
serial monitor and the broker or server to verify delivery; an MQTT
acknowledgement alone does not prove that the broker's ACL allowed the message.
