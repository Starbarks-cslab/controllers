# BLE dispense bench test (ESP32-C3)

This standalone firmware uses the module's NimBLE peripheral, GPIO10 servo
PWM and assembly dispense routine. No Wi-Fi, server, load cell or IR sensor
is required. Disconnect the S3 and keep the mechanism clear: any connected
subscriber can move the servo. Use only on a supervised bench.

From this directory run `make build` and `make flash PORT=COM14` (replace
COM14 with the C3 port). Flashing replaces the firmware on the board, not
the module project. Restore it with `make flash PORT=COM14` from
[module-controller](../../../module-controller).

In nRF Connect:

1. Connect to the device advertising `a5e10000-2dc5-4e77-8f08-6b6b9d915001`.
2. Negotiate an MTU of at least 256 (automatic on some phones). The shared
   service rejects writes below 256.
3. Enable **indications** on `a5e10002-2dc5-4e77-8f08-6b6b9d915001`.
4. On `a5e10001-2dc5-4e77-8f08-6b6b9d915001`, use **Write with response**
   and send exactly `dispense` as UTF-8 text, without quotes or a newline.

Each accepted write runs one 90-degree release, one-second hold and return
to zero. Writes during motion are rejected, not queued. Disconnecting does
not cancel motion. Indications are plain text: `dispensing`, then `idle` or
`motionFailed`. Idle means the servo commands finished, not verified delivery.
