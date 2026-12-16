# Communication tests

Copy `sdkconfig.local.example` to `sdkconfig.local` in this directory and fill
in the Wi-Fi, broker, and server settings. The local file is not committed.

From `main-controller/` for the ESP32-S3 or `module-controller/` for the
ESP32-C3, build and flash the standalone test firmware:

```sh
make build
make flash-monitor PORT=COM9
```

The main role sends status, simulated dispense events, and health checks.
The module role sends status with simulated weight. Both can communicate
directly with the broker and server; no sensors or actuators are needed.
