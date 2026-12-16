# ESP32-C3 module controller

Use ESP-IDF 6.1 for ESP32-C3. `make build` selects the physical drivers by
default. **For the bench use `make build MODULE_HIL=1`**, equivalent to
`idf.py -B build-hil -D MODULE_HIL=1 build`. The separate `build-hil`
configuration uses USB Serial/JTAG, omits all physical peripheral sources and
does not inherit local Wi-Fi settings. Set `Module controller` IDs, Wi-Fi and
nominal mass using `idf.py -B build-hil -D MODULE_HIL=1 menuconfig`. Match IDs
to the S3 registry and host configuration. Keep credentials in local sdkconfig
only. `make comm-test` remains a separate test firmware; it starts no normal
tasks. The locally configured `main/communication` drivers are optional;
normal startup uses `status/module_status.c` and common Wi-Fi/time sync.

Physical mode expects an empty load cell at boot for five-sample tare, then
loading. Calibrate counts per gram before use. Check GPIO3 (IR), 5/6 (HX711
SCK/DT), 10 (servo), travel limits and supply before connecting hardware.
The default 6,000 mg capsule matches the exported rail. The sensor task
samples at 100 ms; the IR ISR queues both edges independently.

## Pico 2 GPIO bench

Use `idf.py -B build-pico2 -D MODULE_PICO2=1 build` for the [Pico 2 bridge](../simulation/README.md#optional-raspberry-pi-pico-2-gpio-bridge), not `MODULE_HIL=1`. This uses the physical drivers and local module settings with alternate pins: GPIO10 DT, GPIO9 SCK, GPIO8 servo PWM and GPIO7 IR. The normal physical build keeps its original pins. Disconnect jumpers before flashing either board.

## Bench protocol

One USB reader, LF line endings, fewer than 128 bytes per line. Ignore other
console lines. Two uppercase hex digits encode the XOR of bytes after `@H1 `
and before `*`. Example frames (one per line):

```text
@H1 HELLO demo-module-espresso*65
@H1 SERVO 1 1*5D
@H1 SENSOR 7 36000 0 3 1 1*17
```

The C3 announces `HELLO <moduleId>` every second. Host sends `SENSOR <seq>
<mg> <blocked> <entries> <servoId> <reached>` every 50 ms. Flags are 0/1,
mass is signed integer milligrams, other fields are unsigned 32-bit decimal.
Increment the sequence per snapshot and `entries` on each clear-to-blocked
transition, including pulses shorter than a snapshot. Two advancing frames
establish a baseline. Duplicate or old sequences do not refresh it. A gap
of 500 ms (ten nominal frames) invalidates the data and any ongoing operation;
use a gap before resetting counters. Freshness uses local receive time.

C3 sends `SERVO <servoId> <target>` once per move. Each target gets a
**distinct** transport ID (incrementing, skipping zero and the last echo), not the
BLE request ID. Echo it in `SENSOR` with reached=1 only after reaching the
target and holding for 600 ms of simulation time. The host owns this dwell
for both swing (1) and rest (0); the C3 adds no delay. Each leg has a 3.2 s
wall-clock timeout including the dwell.
No automatic retry. After an interrupted move, check the model is at rest
before resuming. No serial command can initiate dispensing.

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

Run the host framing tests from this directory:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -Imain\peripherals tests\hil_protocol_test.c main\peripherals\hil_protocol.c -o build\hil_protocol_test.exe
.\build\hil_protocol_test.exe
```
