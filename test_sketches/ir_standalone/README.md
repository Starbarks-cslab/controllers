# Standalone IR sensor test

Minimal ESP-IDF firmware for testing the ESP32-C3 infrared obstacle sensor on
GPIO3, without the module controller. It samples the GPIO every 200 ms and
prints whether the path is clear or an obstacle is detected.

From this directory, build and flash with:

```powershell
make build
make flash-monitor PORT=COM9
```

The board must have USB Serial/JTAG enabled. The assembly reader is specific to
the ESP32-C3; this sketch is not for the ESP32-S3.
