# ESP32-C3 module controller

Use ESP-IDF 6.1 for ESP32-C3. Set `Module controller` IDs, Wi-Fi and nominal
mass using `idf.py menuconfig`, then run `make build`. Match IDs to the S3
registry. Keep credentials in local sdkconfig
only. The [standalone communication test firmware](../tests/communication/README.md)
starts no normal tasks. Normal firmware uses the common Wi-Fi, UTC and BLE
peripheral code.

## Initialization

[Init](module/modes/init/init.c) initializes the IR sensor
and servo, and starts the sensor and self-test tasks plus the notified
dispense/verify worker. It then sets up BLE, optional MQTT and status reporting
before starting Wi-Fi and UTC synchronization.

Keep the load cell empty during the five-sample tare at boot. Sensor
initialization and tare retry on the sensor task after a one-second delay, so
a missing load cell does not block communications. Load capsules after tare.
Calibrate counts per gram before use. With power off, check the
wiring against [pins.h](module/peripherals/pins.h): GPIO10 (HX711 DT),
GPIO9 (HX711 SCK), GPIO8 (servo PWM) and GPIO7 (IR). GPIO8 and GPIO9 are
boot strapping pins: do not pull them low during reset or press BOOT while
the C3 drives SCK. Check servo travel limits and supply before use.
The default 6,000 mg capsule matches the exported rail. The sensor task
samples at 100 ms; the IR ISR queues both edges independently.

Two consecutive readings establish a baseline. A gap of 500 ms invalidates
the sample and any ongoing verification. No serial command initiates dispensing.

### Current init-only build

Run `make flash-monitor PORT=COM13` (replace the port if needed). The current
[entry point](module/main.c) attempts IR, servo, load cell, Wi-Fi, UTC (when
Wi-Fi starts), MQTT and BLE initialization. Check the USB console for errors
before `Module controller init complete (init only)`. This build does not
start measurement, tare, dispensing or status reporting. BLE dispense requests
are rejected. After a failed connection or a disconnect, the C3 retries Wi-Fi
up to five times, waiting two seconds between attempts. Getting an IP address
resets the retry count.

The `recover` task (priority 2, 4096-byte stack) checks initialization every
10 seconds. It retries failed Wi-Fi station, UTC and BLE setup, and starts
configured MQTT once Wi-Fi has an IP, even without status samples. An empty
SSID or broker URI disables that service. A running BLE peripheral can wait
for a peer; the MQTT client handles broker reconnections itself.

The module sets a 13 dBm PHY ceiling and applies an 8.5 dBm runtime limit
before each C3 connection attempt. The driver readback appears in the log
as `Wi-Fi TX limit`. Higher power caused authentication timeouts. For an
existing configuration, search for `ESP_PHY_MAX_WIFI_TX_POWER` in
`idf.py menuconfig`, set it to `13`, save and reflash.

## BLE

Use the existing ModuleControl service, MTU 256 and indications on `0002`.
Write with response on `0001`, exactly as below (configured IDs and a new,
nonzero unsigned 32-bit integer; fixed key order, no whitespace):

```json
{"command":"dispense","dispenserId":"demo-dispenser","moduleId":"demo-module-espresso","requestId":123}
```

A successful write means queued, not dispensed. Busy, unavailable, malformed,
wrong-module and duplicate requests fail the write. The last 32 accepted IDs
are remembered across BLE reconnects, not device resets. One-second status
indications report `dispensing`, then `dispenseSucceeded` or `dispenseFailed`
with numeric `requestId` twice before returning to live idle/fault status.
The 9 s cycle requires one new beam entry, a clear beam and a post-return
weight drop of 0.5–1.5 nominal capsules. Allow 12 s at the S3; do not retry a
timeout. These timings are design limits, not measured board latency.

## Direct MQTT status

In the module's `menuconfig`, set the Wi-Fi settings, `Direct MQTT broker URI`
and the module's registered flavor ID. Set the broker username and password if
required. Use `mqtts://` with a trusted broker certificate; use `mqtt://` only
on a trusted test network. An empty URI keeps the module in BLE-only status
mode.

With Wi-Fi, UTC synchronization and a broker connection, the module publishes
its own status once per second, even without a BLE central. Subscribe to
`capsule-dispenser/v1/<dispenserId>/modules/<moduleId>/status` to verify it.
Direct messages are retained at QoS 1 and use the existing server status
schema (`dispenserId`, `moduleId`, `timestamp`, `flavorId`, `weightGrams`,
`state`, and `fault` when in fault). MQTT does not accept dispense commands.
The main controller still forwards BLE status to the same topic, so when both
publish, subscribers can see duplicate observations and the broker retains
the last message received.

## Host sensor tests

Run the sensor tests from this directory after building:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -Imodule\peripherals tests\sensor_test.c -o build\sensor_test.exe
.\build\sensor_test.exe
```
