# test_servo_pot

A sketch for the module controller (ESP32-C3): the potentiometer sets the servo position, the IR sensor reports objects passing in front of it, and the serial monitor shows what is happening.

| Part | Pin |
|---|---|
| Potentiometer wiper | GPIO0 (ADC1 channel 0) |
| Servo signal | GPIO10 |
| IR sensor digital output (`OUT`/`DO`) | GPIO1 |

Power the servo from 5 V, not from the board's 3.3 V pin, and join the grounds. Power the IR sensor from 3.3 V so its output stays within the ESP32-C3's input range.

## Run

In this folder:

```
make flash-monitor PORT=COM9
```

## Serial output

At start it prints the pins, the servo timing, whether ADC calibration is available and the IR sensor's initial state. Then, when the servo moves by at least 2 degrees or once a second, one line:

```
raw 2034 | 1601 mV |  65% | pulse 1807 us | duty  1480 |  118 deg | seen 142..2448 mV | IR clear, 3 detections
```

- `raw`: ADC reading, 0 to 4095.
- `mV`: calibrated wiper voltage, average of 8 readings.
- `%`: position of the pot within 0 to `POT_MAX_MV`.
- `pulse` / `duty`: servo pulse width and the LEDC duty that makes it (14-bit, 50 Hz).
- `deg`: commanded angle, 0 to 180.
- `seen`: lowest and highest voltage since reset. Turn the pot end to end and set `POT_MIN_MV` / `POT_MAX_MV` in `main/test_servo_pot.c` to these values if the servo does not reach both ends.
- `IR`: whether an object is in front of the sensor now, and how many have passed since reset.

Each IR change is printed as soon as it happens, with how long the previous state lasted:

```
IR: object detected (#4), was clear for 5230 ms
IR: clear, object was there for 12.480 ms
```

The sensor's edges are caught by an interrupt, so a capsule that passes in a few milliseconds is still counted. Most IR obstacle modules pull their output low on detection; for an active-high sensor set `IR_ACTIVE_LEVEL` to 1 in `main/test_servo_pot.c`. Adjust the module's sensitivity screw until its LED lights only with an object in front.
