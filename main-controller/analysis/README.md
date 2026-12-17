# Scheduling analysis

Opt-in SystemView tracing of both ESP32-S3 cores: task execution, ready/block
transitions and interrupts. No changes to task bodies or `app_main` are required.
ESP-IDF initializes the encoder before the application starts; recording starts
only when the host requests it.

## Build and flash

From `main-controller/`, with ESP-IDF 6.1 or later:

```sh
make analysis-build
make analysis-flash PORT=/dev/ttyACM0
```

`MACHINE_ANALYSIS=ON` is the CMake flag. The targets use a separate
`build-analysis/` directory and sdkconfig, seeded from the normal local sdkconfig
(including network and mock settings) with the analysis defaults applied last.
Later changes to the normal sdkconfig do not update an existing analysis config;
use `idf.py -B build-analysis -D MACHINE_ANALYSIS=ON -D SDKCONFIG=build-analysis/sdkconfig menuconfig`
to update it. Normal `make build`/`make flash` use the default flag OFF and the
normal build/config; flash normal firmware to disable tracing on the board.

## Connection and capture

Connect the S3's **native USB** port to the PC, not just its USB-to-UART bridge
port. GPIO19/20 must remain assigned to USB Serial/JTAG, not USB OTG/NFC.
The built-in JTAG interface needs no external debug probe or logic analyzer.
The USB serial interface remains available for the existing mock input/console;
the separate direct USB trace transport is deliberately not used.

Install SEGGER SystemView **3.60 or later** on the viewing PC. ESP-IDF supplies
OpenOCD. On Linux the USB device must be accessible to the current user (install
the ESP-IDF OpenOCD udev rules if necessary).

With analysis firmware running:

```sh
make analysis-capture TRACE_SECONDS=60 TRACE_FILE=analysis/captures/run-01.SVDat
```

The script attaches without resetting/flashing the board, records one combined
multicore file and exits. Do not run another OpenOCD instance concurrently.
Paths must contain only letters, digits, `_`, `.`, `/`, and `-`; existing files
are never overwritten. `IDF_ACTIVATE` selects an ESP-IDF activation script if
more than one is installed.

Open the file in SystemView. Use the ESP-IDF FreeRTOS event mapping from
`$IDF_PATH/tools/esp_app_trace/SYSVIEW_FreeRTOS.txt` in SystemView's
`Description/SYSVIEW_FreeRTOS.txt`, as directed by the
[ESP-IDF guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/tracing/sysview.html).
Trigger mocked inputs during recording to exercise the application tasks.
Capture covers the recording window, not earlier boot events.

## Interpreting timings

Sum a task's running segments for CPU execution time. Ready-to-running delay is
scheduler latency; blocked time is not CPU execution time. Interrupts and
preemption must be excluded when measuring task CPU time.

Tracing itself adds overhead. The buffer wait timeout is zero to avoid waiting
for trace space and distorting timings, so high event rates can drop records.
Always inspect overflow/lost-event reports before trusting a capture: an
overflowed trace is not a complete scheduling timeline. Start with short
captures; compare with an uninstrumented build for performance conclusions.

## Direct Windows COM5 tracing and live graph

When USB JTAG is unavailable, use the native USB **serial** interface directly.
This is not physical UART wiring. This analysis build reserves COM5 for binary
trace data: **the console and serial mock-input task are disabled**. Other
application tasks still run normally. Flash normal firmware to restore mocked
serial input. No firewall changes, port forwarding or driver installation are
needed.

```sh
# In Linux/WSL, from main-controller:
make analysis-serial-build
```

```powershell
# In Windows PowerShell, from main-controller:
.\analysis\flash-serial.ps1 -Port COM5
.\analysis\capture-serial.ps1 -Port COM5 -Seconds 60
```

Captures default to **60 seconds** and are persisted as timestamped `.svraw`
files in `%LOCALAPPDATA%\cslab-analysis\`. Use `-Output` to choose another path;
existing files are not overwritten. Close other
serial monitors before recording. The recording does not reset the controller.

To view a growing or saved file, run the
[viewer in tools](../../tools/analysis/README.md) with Node.js in another terminal:

```sh
# WSL example; replace the Windows user and filename as needed.
node ../tools/analysis/live.mjs /mnt/c/Users/<user>/AppData/Local/cslab-analysis/trace-<timestamp>.svraw
```

Open `http://127.0.0.1:8765/`. The loopback-only viewer updates every 200 ms and
displays task/ISR running intervals, core colours, measured CPU totals and overflow
reports. The encoder's overflow counter is cumulative, not a per-report delta.
Any overflow makes the trace incomplete and unsuitable for precise CPU totals.
It uses actual capture bytes, not generated workload data. Freezing
the view does not stop capture. The replay slider can revisit the entire saved
recording, not only its final five seconds. CPU totals cover decoded complete
intervals across the full recording.

The serial transport delegates all USB operations to ESP-IDF. It advertises
multicore support through the SystemView debug-link capability so the encoder
does not filter out core 1 and uses ESP-IDF's core-tagged event IDs. It forces
non-blocking USB flushes to avoid waiting inside scheduler/ISR trace hooks.
The `.svraw` stream is decoded by the included viewer; it is not an OpenOCD
combined `.SVDat` file.

```sh
node --test ../tools/analysis/decoder.test.mjs
```
