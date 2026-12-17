# Module BLE test (ESP32-C3)

Standalone bench firmware for nRF Connect on iPhone. No main controller, Wi-Fi,
pairing or manual MTU setting is needed. **Anyone nearby can connect and move
the servo.** Use only on a supervised bench and power down after testing.
Flashing replaces the application on the board, not the module-controller sources.

## Setup

Use the [module pinout](../../module-controller/module/peripherals/pins.h):
HX711 DT on GPIO10 and SCK on GPIO9, modified IR beam on GPIO7, MG90S signal
on GPIO8. Keep GPIO8 and GPIO9 high during reset. Check servo power, common ground and
3.3 V GPIO levels. Keep the mechanism clear and start with no capsules.
The sketch builds the existing module-controller drivers directly.

From this directory in PowerShell, close any open serial monitor (`Ctrl+]`)
and replace `COM14` with the board port. The shared Makefile activates ESP-IDF
and runs the Python interpreter directly.

```powershell
make flash-monitor PORT=COM14
```

Use `make build` to compile only, `make flash PORT=COM14` to flash without
opening the monitor, or `make monitor PORT=COM14` to attach without flashing.

## iPhone

1. In nRF Connect, scan for **ModuleBLETest**, connect and open service
   `b3370000-c716-4913-ad91-1b64e738d481`. Characteristics have the same
   suffix and the following first eight digits. They may appear as unknown.
2. Enable notifications on the four readable characteristics. Read each once
   for its current value. Display values as UTF-8 text.
3. On `b3370001`, choose **Write with response**, select UTF-8 and send one
   uppercase command at a time without quotes, newline or trailing spaces.
   A successful write means accepted; wait for the status result before sending more.

| UUID prefix | Use | Text |
| --- | --- | --- |
| `b3370001` | Write | `TARE`, `ANGLE 45`, `DISPENSE` |
| `b3370002` | Read / notify | `TARE REQUIRED`, `TARING`, signed grams such as `6.25 g`, or `HX711 ERROR` |
| `b3370003` | Read / notify | Current `CLEAR` or `BLOCKED`; notifications on beam changes |
| `b3370004` | Read / notify | `READY`, `BUSY`, then `TARE DONE`, `ANGLE DONE`, `CYCLE DONE` or a fault |
| `b3370005` | Read / notify | Signed raw HX711 counts, available even before tare |

The serial monitor prints raw counts every 300 ms without a BLE connection.
After `TARE`, it also prints grams from the same sample, for example
`raw=3837 weight=6.25 g`. BLE updates use the same interval. Sampling pauses
during tare. Compare raw counts before and after adding a known mass.

## Bench checks

1. Cover the beam and uncover it. Verify `BLOCKED` then `CLEAR` before moving
   the servo. The modified break-beam is active high, unlike a stock reflective
   module. If reversed, stop and check the sensor arrangement.
2. With the scale empty, send `TARE`. Wait for near-zero weight, then add a
   known mass and check the periodic readings. Tare sets zero, not scale factor;
   the shared [load cell driver](../../module-controller/module/peripherals/load-cell/load_cell.h)
   supplies counts per gram. Re-tare after reboot or HX711 recovery.
3. With the beam clear and travel checked, send `ANGLE 0`, then `ANGLE 45`.
   Integer targets from 0 to 90 degrees are accepted. The servo holds its
   last target. No pulses are sent at startup.
4. Send `DISPENSE` for one dry cycle (90 degrees then 0). No minimum weight
   or working scale is required. `CYCLE DONE` reports the movement routine
   completed, not that a capsule fell or that the shaft position was measured.
5. Verify `ANGLE 91` is refused, a second command during motion is refused,
   and motion with a blocked beam is refused. ATT application errors:
   `0x80` invalid command, `0x81` busy, `0x82` blocked. Empty or oversized
   writes return invalid length. `TARE` is allowed with the beam blocked.
6. Disconnect and reconnect, then subscribe again. Pending commands from the
   previous connection are discarded. Disconnecting **does not stop** a
   movement already underway. Read status and IR again before continuing.
