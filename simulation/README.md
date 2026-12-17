# Dispenser test bench

## Hardware-in-the-loop (Windows x64)

The desktop app needs the bundled `assets/` and a matching `mujoco.dll`, not Python or the CAD repository. It does **not** emulate either CPU. Use physical S3 and C3 boards with real BLE and Wi-Fi. Each Pico 2 translates USB frames to peripheral signals. The Rust bench runs the virtual rocker and capsules and displays the actual LVGL updates.

The compact Starbarks logo is embedded as the window and Windows executable icon. The PNG and multi-resolution ICO in `assets/` are derived from `docs/04_report/assets/starbarks-icon-compact.png`; neither requires the docs checkout at runtime.

### Build and start

Use stable x64 MSVC Rust, Visual Studio C++ build tools and MuJoCo **3.17.0**. From `controllers\simulation`, set `MUJOCO_DIR` to the SDK root containing `include\mujoco` and `bin\mujoco.dll` (or the installed wheel directory with the DLL at its root). The example uses the latter:

```powershell
$env:MUJOCO_DIR = python -c "import mujoco,pathlib;print(pathlib.Path(mujoco.__file__).parent)"
$env:Path = "$env:MUJOCO_DIR;$env:MUJOCO_DIR\bin;$env:Path"
Copy-Item bench.example.toml bench.toml -ErrorAction Stop
notepad bench.toml
cargo test --locked
cargo run --locked
```

Copy the example only once. Set `s3` to the S3 console port. Each `[[modules]]` entry must use a **Pico 2** COM port and the corresponding module ID. The first Pico also supplies the S3 controls. Direct C3 serial connections are for logs only. Choose one display transport:

- **USB (default):** set `lcd_port = "COM10"` above `[[modules]]`. Use distinct ports for UART logs (e.g. COM9), the native USB Serial/JTAG display (COM10) and the Pico 2 (COM15). The bench automatically requests a complete screen on open and reconnect.
- **TCP:** replace `lcd_port` with `listen = "<PC LAN IPv4>:47832"`. Permit TCP from the S3 only on a trusted development network; the pixel stream has no authentication or encryption. Do not expose it publicly.

For a standalone runtime, build with `cargo build --release --locked`, place the executable beside `bench.toml`, `assets/` and the matching DLL and launch with that folder as the working directory. Include applicable library notices when distributing. Firmware actions additionally require the sibling controller projects, Make and ESP-IDF; those tools use Python.

### One-command startup on a configured PC

From `controllers\simulation`, run `cargo run --locked`. To set the SDK path once per checkout, create the Git-ignored `.cargo\config.toml` with the following contents, substituting your SDK or wheel directory:

```toml
[env]
MUJOCO_DIR = 'C:\path\to\mujoco'
```

An existing `MUJOCO_DIR` environment variable takes precedence. Cargo stages the DLL for `run` and `test`, so no manual `PATH` change is needed. The bench now creates `bench.toml` from the bundled example if missing; skip the manual copy above. Edit the ports, module IDs and LAN address before connecting boards, then restart. Existing settings are never overwritten.

### Configure the boards

1. For mirrored output, build the separate [S3 project](s3) from `simulation\s3`. It uses the main controller sources plus the LCD output component. Run `idf.py menuconfig` there to set Wi-Fi, service and board settings; its local `sdkconfig` is independent of `main-controller`. USB uses UART as primary console and no secondary console. For TCP, disable `MACHINE_MIRROR_USB` under **Bench LCD mirror**, set `MACHINE_MIRROR_IPV4` to the PC address and match the port. Enable `MACHINE_DISPLAY_PANEL` only if an ILI9488 is also connected.
2. Use `make build` and `make flash PORT=COMxx` in `simulation\s3` or the S3 terminal's Build and Flash buttons. Use the [normal C3 firmware](../module-controller/README.md) with the correct identity for each module. Connect the [Pico 2](#raspberry-pi-pico-2-gpio-bridge) instead of the physical peripherals. Do not open a second monitor on the same port.
3. Connect the S3 console and Pico terminals. Confirm the Pico identity, loaded mass (36 g) and S3 mirror. **Encoder**, **OK** and **Cancel** operate the first Pico's GPIOs regardless of the selected plant. There is no card injection. Sign-in and authenticated dispensing require the deferred physical NFC reader driver.
4. Verify the controls and sensor overrides independently. A completed dispense should give one BLE command, two servo legs, one IR entry, a 6 g mass decrease and a correlated result. A write acknowledgement alone is not a dispense. To reload, disconnect while idle and restart the bench.

### Remote backend on the ESP32-S3

The main controller defaults to HTTPS on `pi5-lab00.tail2247b2.ts.net` and MQTTS on port 8443. Existing local configurations may retain older URLs; check **Main controller network** in `idf.py menuconfig`. Disable development HTTP and the reverse tunnel for Funnel. Set the broker username and password locally if required. Both TLS clients use the ESP-IDF certificate bundle; an explicit REST server certificate takes precedence. The USB controls and local display mirror do not use Funnel.

On the S3 with 8 MB embedded octal PSRAM, enable `SPIRAM`, `SPIRAM_MODE_OCT`, `SPIRAM_USE_MALLOC`, `SPIRAM_MALLOC_ALWAYSINTERNAL=512`, `SPIRAM_TRY_ALLOCATE_WIFI_LWIP`, `MBEDTLS_EXTERNAL_MEM_ALLOC` and `LV_USE_CLIB_MALLOC` for the combined display, BLE and TLS build. These settings are board-specific. Confirm PSRAM initialization and a successful device configuration request in the S3 logs.

Use the main controller's custom `partitions.csv` for the combined firmware. It keeps the original NVS, PHY and factory offsets and expands the factory slot to 2 MiB. Use a full `idf.py flash` when switching tables, not `app-flash`.

### Bench controls

- Click the MuJoCo image to focus it. Left-drag to orbit, right-drag to pan, hold Shift for horizontal motion, and scroll or middle-drag to zoom. Double-click or use **Reset view** to restore the overview. Camera movement does not advance the simulation.
- Select a plant above the viewport. The controls below the S3 buttons override that plant independently. **Servo** maps the C3's 0–90° command to 0–13° of simulated rocker travel. Moving it can release a simulated capsule. It does not drive a physical servo. **IR** forces clear or blocked. **Weight** overrides the reported mass (0–100 g); click the numeric value to type grams. Overrides affect live HIL feedback, not just the readout. **Auto** restores one input, **Auto all** returns the plant to controller commands and simulated sensors without replenishing stock.
- Each `[[module_logs]]` entry adds a read-only C3 tab under **Modules** (see `bench.example.toml`). Use a unique COM port per terminal. This does not add a simulated plant.

The [Pico USB protocol](pico2/hil_protocol.c) uses `@H1 <payload>*<XOR>` with an uppercase two-digit hex checksum of the payload and LF termination. Only a matching `HELLO PICO2:<moduleId>` enables output. `SERVO <id> <target>` identifies individual moves, not BLE requests. `SENSOR <seq> <mg> <blocked> <entries> <servoId> <reached>` reports snapshots every 50 ms. `INPUT NEXT`, `INPUT PREV`, `INPUT OK` and `INPUT CANCEL` request GPIO transitions. Busy or stale bridges reject input without retrying.

IR is a ray through capsule geometry at the CAD emitter height. The bench counts rising occlusions every 2 ms of simulation time. Mass estimates capsules still supported by the rails, not load-cell deformation or noise. Once settled the plant sleeps; the displayed real-time factor and lag refer to the last motion. The HIL model uses a 0.4 ms integration step; the original offline model keeps 0.1 ms. Do not use desktop timing to certify MCU deadlines.

The mirror sends `LCD1`, x/y/width/height (four little-endian u16), sequence (little-endian u32), then tightly packed little-endian RGB565. The bench rejects gaps or invalid bounds and waits for a fresh connection. Mirror loss is separate from C3 sensor loss.

On USB the viewer sends `?` on open and scans for `LCDSTART`. `LCD0` plus twelve zero bytes is a one-second heartbeat and does not advance the sequence. After a three-second timeout the viewer reopens the port. A new connection or queue overflow schedules a full redraw in four-row stripes. TCP uses keepalive instead of application heartbeats and reconnects after two seconds.

`cargo test` exercises the native renderer, seeded releases and empty cycle, terminal framing, virtual serial peer and pixel decoder. On hardware, also check wrong board, disconnected sensor link during a dispense, blocked/no beam, duplicate BLE IDs, display disconnect/reconnect, and flash handoff. Verify failures do not retry or deduct stock twice. Check actual panel colours, rotation and wiring separately. Host tests cannot verify radios, panel hardware or ESP32 timing.

### Raspberry Pi Pico 2 GPIO bridge

The Pico 2 is a USB peripheral emulator, not a replacement for the C3. **Disconnect the jumpers before flashing boards.** From `module-controller`, run `make flash PORT=COMxx` with the C3 port. Keep the default 215 counts/g, 6000 mg capsules, active-high IR and 0/90 degree servo settings.

1. Flash `pico2\build\dispenser_bridge.uf2` by holding BOOTSEL while plugging the Pico 2 into USB, then copying the UF2 to the RP2350 drive. The default bridge ID is `demo-module-espresso`. Build another image for each different ID.
2. With power off, disconnect the physical HX711, IR module and servo. Wire the **GPIO numbers** below, not header positions. Use 3.3 V logic, a common ground and separate USB power. Do not join supply rails or connect two outputs.

   | Pico 2 | Direction | ESP32-C3 |
   |---|---|---|
   | GP2 | output to C3 | GPIO10 HX711 DT |
   | GP3 | input from C3 | GPIO9 HX711 SCK |
   | GP4 | input from C3 | GPIO8 servo PWM |
   | GP5 | output to C3 | GPIO7 IR blocked |
   | GND | common | GND |

   GPIO8 and GPIO9 are C3 boot straps. Both Pico inputs use pull-ups. Check for onboard peripherals on GPIO8 and do not press BOOT (GPIO9) while the C3 drives SCK. Do not mix old and new firmware or wiring.

   For the **first** Pico only, connect GP6 to S3 GPIO13 (encoder A), GP7 to GPIO14 (B), GP8 to GPIO15 (OK), GP9 to GPIO16 (Cancel), and GND to GND. Use these in place of the encoder and switches. The Pico pulls each line low or releases it to the S3 pull-up. One encoder cycle uses four 5 ms phases. Each button press lasts 60 ms followed by 50 ms released. Leave the other Picos' GP6–9 disconnected.

3. Edit the existing module in `bench.toml` (example port only). Use the **Pico's USB COM port**, not the C3's.

   ```toml
   [[modules]]
   id = "demo-module-espresso"
   port = "COM11"
   ```

4. Power both boards, run `cargo run --locked` and connect the Pico terminal. Verify `PICO2:demo-module-espresso`. The C3 retries initialization while waiting for the bridge. After two fresh snapshots, the Pico supplies six **completed** empty reads (probe plus five tare samples), followed by 36 g. For a clean restart or an interrupted tare, reset the Pico and C3 together, not the C3 alone. The bench cannot flash ESP firmware through the Pico. Use the C3's own USB console separately for logs.
5. The Pico observes 500/1500 us PWM pulses and sends one `SERVO` per transition. PIO clocks 24 bits MSB first plus the gain pulse at about 10 samples/s. This emulates only channel A/gain 128. IR follows the snapshots; short beam crossings between snapshots are replayed as 2 ms pulses. After 500 ms without advancing frames the bridge stops offering samples, releases the S3 inputs and clears IR. USB and host timing are not measurements of the real sensors.

#### Rebuilding the Pico 2 firmware

From `simulation\pico2`, use Pico SDK 2.2.0 with TinyUSB, Arm GNU embedded GCC, CMake, Ninja, pioasm and picotool. Example for the local Windows tool layout (adjust the paths to match your installation):

```powershell
$d = "$HOME\.pico-sdk"
$env:PICO_SDK_PATH = "$d\sdk\2.2.0"
$env:Path = "$d\bin;C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;$env:Path"
cmake -S . -B build -G Ninja "-Dpioasm_DIR=$d\tools-2.2\pioasm" "-Dpicotool_DIR=$d\tools-2.2\picotool" -DMODULE_ID=demo-module-espresso
cmake --build build
```

Run the bridge logic test with native GCC from the same directory:

```powershell
gcc -std=c11 -Wall -Wextra -Werror bridge_test.c hil_protocol.c -o build\bridge_test.exe
.\build\bridge_test.exe
gcc -std=c11 -Wall -Wextra -Werror hil_protocol_test.c hil_protocol.c -o build\hil_protocol_test.exe
.\build\hil_protocol_test.exe
```

## Offline mechanical tools

The Python tools below require the sibling `docs/06_cad` checkout or `DISPENSER_CAD` pointing at its `06_cad` folder. To regenerate the portable HIL assets, generate the single dispenser STL exports first, then run `python export_hil.py` with MuJoCo 3.17.0. The exporter uses the existing CAD geometry and a settled seed-1 stack, not an automatic dispense sequence. Re-run `cargo test` after changes.

Rigid-body simulation of the dispenser module in [MuJoCo](https://mujoco.readthedocs.io). It tests one question: does each cycle release exactly one capsule?

The current design is the **single dispenser** ([`../../docs/06_cad/01_single`](../../docs/06_cad/01_single)): one column of capsules held by their rims in two rails and released by a rocker. It is what every script runs by default. The two-tube module ([`../../docs/06_cad/02_dual`](../../docs/06_cad/02_dual)) is an earlier design, kept for history behind `--scenario dual`.

| Single dispenser (the default) | Two tubes (`--scenario dual`, earlier design) |
|---|---|
| ![The simulated single dispenser on its stand](preview_rail.png) | ![The simulated two-tube module on its stand](preview.png) |

| File | Purpose |
|---|---|
| `rail.py` | The single dispenser, built from [`../../docs/06_cad/01_single/params.py`](../../docs/06_cad/01_single/params.py): one fill and its release cycles, the tolerance sweep, the viewer |
| `run.py` | Runs dispense cycles: interactive viewer, or `--headless` to print the result. Runs `rail.py` unless `--scenario dual` |
| `sweep.py` | Varies one dimension at a time and counts how the cycles end. Runs `rail.py`'s sweep unless `--scenario dual` |
| `scene.py` | Builds the MuJoCo model of the earlier modules from [`../../docs/06_cad/02_dual/params.py`](../../docs/06_cad/02_dual/params.py) |
| `loading.py` | Hand loading of the earlier one-tube module; no longer runs |

## Run

```
pip install -r requirements.txt
python run.py
python run.py --headless --loading dropped
python run.py --render shot.png
python sweep.py --seeds 10
```

These run the single dispenser. `--loading` sets how the rails are filled: `stacked` (capsules placed in the rails) or `dropped` (let fall in from the top, one after another); `--seed` picks the random fill. In the viewer, Space pauses and R restarts. `python rail.py` and `python rail.py --view` do the same directly. The results for the current geometry are in [`../../docs/06_cad/01_single/README.md`](../../docs/06_cad/01_single/README.md), under Checks.

What is modelled: the rails, the rocker's shelf and horns and the guard collide as boxes and convex pieces generated from the same dimensions as the CAD; the STL files from `06_cad/01_single/export` are only the picture. The back wall is flat and has no openings, one rim cannot pass another, and the capsules have a flat base. See the text at the top of `rail.py`.

## Earlier designs

Everything below describes the earlier modules: the two-tube module, which still runs, and the one-tube modules that the single dispenser replaced, which do not.

```
python run.py --scenario dual
python run.py --scenario dual --headless --loading dropped
python sweep.py --scenario dual --seeds 10
python sweep.py --scenario dual --only loading --seeds 20
```

> **Out of date.** The results below were obtained with an earlier capsule model that had a 23 mm wide flat top. With the capsule as measured (36.7 mm rim, 29.4 mm tall, 10 mm flat top) the capsules lean on each other in the tube and the one-tube module released exactly one capsule in only 43% to 68% of cycles. The tables have not been redone. Commands shown as `sweep.py --scenario single` or plain `sweep.py` in the results below were run on those earlier modules; today they run the rail dispenser.

- **One tube:** the pocket of a sliding plate rests under the tube, holding the next capsule on the weighing pad. A cycle slides the plate 52 mm forward to the exit hole and back. After each cycle the dispensed capsule is taken away and the pad is read.
- **Two tubes:** the pocket rests empty over the exit hole. A cycle fetches a capsule from one tube, brings it to the exit hole, backs off 8° and returns.

The scene shows the whole module on its stand, standing on the table. The servo is a position actuator limited to the MG90S's rated torque and to a quarter of its rated speed (`disc_speed_fraction` or `plate_speed_fraction`). A capsule counts as dispensed once it is below the floor plate.

For these modules `--loading` sets how the tube is filled; `--seed` picks the random fill.

| loading | meaning |
|---|---|
| `stacked` | every capsule upright and rim down |
| `mixed` | upright, each one randomly rim up or rim down |
| `dropped` | randomly rim up or down and tilted by up to 18°, then left to fall in |

A capsule cannot lie on its side: it is 33 mm tall and 37 mm wide, and the tube is 40 mm across, so about 20° is the most it can lean.

## What is modelled

- The tube, floor and disc (or plate) collide as convex wedges generated from the same dimensions as the CAD. The STL files from `06_cad/<variant>/export` are only the picture.
- Two tubes: the housing and the stand are pictured but take no part. A dispensed capsule falls straight through the exit channel onto the table.
- One tube: the weighing pad and the stand's base also collide, so the stack stands on the pad and a dispensed capsule lands on the base. The servo turns the horn, and a link joins the horn's crank pin to the pin under the plate. The plate is free to move forward, sideways and to turn; the two rails keep it straight, with 0.6 mm of play each side, so the sideways pull of the link rubs it against them. Both pins are rigid joints without play. The pad reading is the contact force on the pad, averaged over 0.1 s.
- Capsules are rigid: a thin rim and a tapered body, 6 g each.
- Not modelled: the exit channel's walls, the load cell's deflection, capsule denting, layer lines and print tolerances.

## Results: one tube

`sweep.py --scenario single --only loading --seeds 20`: twenty random fills of each loading, six capsules each.

| loading | cycles | released exactly one | released two | released none | jammed |
|---|---|---|---|---|---|
| stacked | 120 | 120 (100%) | 0 | 0 | 0 |
| mixed | 120 | 118 (98%) | 0 | 2 | 2 |
| dropped | 120 | 120 (100%) | 0 | 0 | 0 |

No cycle released two capsules. Both failures were jams: the servo stalled before the plate reached the exit hole, with an upside-down capsule in the pocket.

### Crank, link and rails

- **Torque:** with neatly stacked capsules the servo needs at most 0.026 N·m, 13% of its rated 0.196 N·m. Pushing a tilted capsule upright takes up to 0.19 N·m, close to the limit.
- **Racking:** the link pulls at an angle, so the plate turns up to 1.4° in the play between the rails and rubs along one of them. It does not bind.
- **Position:** the plate stays within 0.3 mm of where the crank geometry puts it.

### What the pad reads

After every cycle the pad reading was compared with the weight of the capsules left in the tube (6 g each).

| loading | largest error |
|---|---|
| stacked | 0.6 g |
| mixed | 3.6 g |
| dropped | 2.6 g |

The errors for mixed and dropped leave out the two jammed cycles.

- The pad carries the whole stack, so the count of capsules left is the reading divided by 6 g.
- Capsules that lean on the tube wall take up to 3.6 g off the reading. That is more than half a capsule, so one reading can round to the wrong count. Firmware should count dispensed capsules and use the pad to confirm.
- In a jammed cycle the plate pressed the capsule onto the pad and the reading jumped to about 250 g. A jam therefore shows on the load cell.

### Stroke

The plate travels the tube bore plus the pocket plus `stroke_margin`. Mixed and dropped loadings, ten fills each (120 cycles per row):

| `stroke_margin` (mm) | stroke (mm) | released exactly one |
|---|---|---|
| 3 | 47 | 78 (65%) |
| 5 | 49 | 89 (74%) |
| 7 | 51 | 106 (88%) |
| **8** (nominal) | 52 | 118 (98%) |
| 9 | 53 | 120 (100%) |

With a short stroke an upside-down capsule fails. It rides to the exit hole hanging back over the pocket's edge by its rim, the next capsule in the tube lands on that rim, and the pinned capsule does not drop. The rotating-disc modules never showed this because the pocket ended up 57 mm from the tube.

### Tolerance

`sweep.py --scenario single --seeds 10`: one value changes per row, tubes filled `mixed`, 60 cycles per value.

| setting | values | released exactly one |
|---|---|---|
| Plate thickness minus capsule height (mm) | -2.5 / -2.0 / -1.5 / **-1.0** / -0.5 / 0.0 / 0.5 | 13% / 100% / 98% / 96% / 100% / 100% / 100% |
| Air gap between plate and tube end (mm) | 1.0 / 1.5 / **2.0** / 2.5 / 3.5 | 100% / 100% / 96% / 100% / 96% |
| Pocket radius minus tube inner radius (mm) | 0.0 / 2.0 / **4.0** / 6.0 | 35% / 100% / 96% / 100% |
| Rim clearance in the tube (mm) | 0.75 / **1.5** / 2.5 | 100% / 100% / 75% |
| Chamfer on the pocket's top edge (mm) | 0 / **1.5** / 3.0 | 100% / 96% / 98% |
| Plate speed, fraction of rated | 0.1 / **0.25** / 0.5 / 1.0 | 100% / 96% / 95% / 100% |
| Friction coefficient | 0.15 / **0.3** / 0.5 | 100% / 96% / 65% |

The nominal value scores 58 of 60 in every row: the same two jams out of these ten fills. Differences of one or two cycles between neighbouring values are therefore noise.

The weak points are the same as for the disc: high friction, a loose tube, a pocket no wider than the tube, and a plate more than 2 mm thinner than the capsule.

## Results: the earlier one-tube modules

Before the sliding plate, the one-tube module turned a disc like the two-tube one. Its last version (track radius 40 mm, a quarter turn from tube to exit hole, the whole module weighed) released exactly one capsule in 359 of 360 cycles.

The results below are from the first version (track radius 38 mm, 120° of travel; its parameters are in the git history). The pocket, disc and tube dimensions they tuned are the ones both current modules still use.

Twenty random fills of each loading, six capsules per tube:

| loading | cycles | released exactly one | tubes emptied without a fault |
|---|---|---|---|
| stacked | 120 | 120 | 20 of 20 |
| mixed | 120 | 120 | 20 of 20 |
| dropped | 120 | 119 | 19 of 20 |

No cycle in any run released two capsules. The one failure was a jammed cycle with a rim-up capsule under another rim-up capsule.

### Tolerance

`sweep.py --seeds 10`: one value changes per table, tubes filled `mixed`, 60 cycles per row. "jam" counts cycles in which the disc did not reach its target angle.

**Disc thickness minus capsule height (`disc_extra_t`, mm)**

| value | single | none | jam |
|---|---|---|---|
| -2.5 | 4 (6%) | 56 | 57 |
| -2.0 | 59 (98%) | 1 | 1 |
| -1.5 | 60 (100%) | 0 | 0 |
| **-1.0** (nominal) | 60 (100%) | 0 | 0 |
| -0.5 | 60 (100%) | 0 | 0 |
| 0.0 | 60 (100%) | 0 | 0 |
| 0.5 | 60 (100%) | 0 | 0 |

**Air gap between disc and tube end (`tube_gap`, mm)**

| value | single | none | jam |
|---|---|---|---|
| 1.0 | 58 (96%) | 2 | 2 |
| 1.5 | 60 (100%) | 0 | 0 |
| **2.0** (nominal) | 60 (100%) | 0 | 0 |
| 2.5 | 60 (100%) | 0 | 0 |
| 3.5 | 59 (98%) | 1 | 1 |

**Pocket radius minus tube inner radius (`pocket_extra`, mm)**

| value | single | none | jam |
|---|---|---|---|
| 0.0 | 21 (35%) | 39 | 0 |
| 2.0 | 59 (98%) | 1 | 3 |
| **4.0** (nominal) | 60 (100%) | 0 | 0 |
| 6.0 | 60 (100%) | 0 | 0 |

**Other settings**

| setting | values | single |
|---|---|---|
| Disc speed, fraction of rated | 0.1 / **0.25** / 0.5 / 1.0 | 100% / 100% / 100% / 78% |
| Friction coefficient | 0.15 / **0.3** / 0.5 | 100% / 100% / 86% |
| Rim clearance in the tube (mm) | 0.75 / **1.5** / 2.5 | 100% / 100% / 75% |
| Chamfer on the pocket's top edge (mm) | 0 / **1.5** / 3.0 | 100% / 100% / 95% |

What still fails:

- **Full servo speed.** A capsule with little or nothing resting on it tips over in the pocket and wedges against the tube end. Keep the disc at half speed or below.
- **High friction** (0.5) and **a loose tube** (2.5 mm clearance) both bring jams back.
- **A pocket no wider than the tube.** The waiting capsule gets pushed off-centre and then rests on the pocket edge instead of dropping in.
- **A disc more than 2 mm thinner than the capsule.** The capsule in the pocket then hits the tube end.

## Results: two tubes

`sweep.py --only loading --seeds 20`: twenty random fills of each loading, twelve capsules per module, taken alternately from tube A and tube B.

| loading | cycles | released exactly one | released two | released none | from the wrong tube |
|---|---|---|---|---|---|
| stacked | 240 | 240 (100%) | 0 | 0 | 0 |
| mixed | 240 | 237 (98%) | 1 | 2 | 1 |
| dropped | 240 | 212 (88%) | 13 | 15 | 17 |

- **Neatly stacked and mixed-way-up tubes work.** The pocket never passes under the other tube, and no capsule left a tube it was not asked from directly.
- **Tilted capsules are the weak point.** Here the lowest capsule of each stack stands on the flat disc instead of in the pocket, and a tilted one does not always drop cleanly into the pocket when it arrives. Changing the back-off angle (8° or 12°) or the disc thickness (0.5 to 1.5 mm thinner than the capsule) did not improve this.
- **A missed capsule shows up one cycle late.** "From the wrong tube" and "released two" are the same event: a capsule that stayed in the pocket and dropped during the next cycle, which was for the other tube. The IR sensor sees this as nothing, then two. Firmware should retry a cycle that released nothing before moving to the other tube.
- **The back-off matters.** Without it only 69% of mixed cycles released exactly one capsule, because an upside-down capsule hangs by its rim on the pocket edge at the exit hole.

The tolerance tables above were made for one tube; `sweep.py` produces the same tables for two.

### Why not a pocket per tube

A disc with two pockets, one resting under each tube, was also simulated and then dropped. It matched the one-pocket disc with neatly stacked capsules (240 of 240 cycles) but released a capsule in only 43% of cycles with capsules loaded either way up, at every disc thickness tried. The pocket that is not dispensing carries its capsule away and back, and on its return that capsule collides with the one that has meanwhile stepped down onto the disc.

## How the design got here

The first version followed the usual rule for this mechanism: disc as thick as the capsule, tube ending 0.4 mm above it, pocket the same size as the tube. In simulation it worked only for neatly stacked, rim-down capsules, and only inside a 0.5 mm window of disc thickness:

| loading | first design | current design |
|---|---|---|
| stacked | 119 of 120 | 120 of 120 |
| mixed | 86 of 120 | 120 of 120 |
| dropped | 75 of 120 | 119 of 120 |

The cause was the capsule's thin rim. Whenever the disc top stood above the capsule in the pocket, the next capsule sank into the pocket and had to be lifted back onto the disc; its 1 mm rim was then dragged under the tube wall and clamped. An upside-down capsule put its rim exactly at that height and jammed in about half of its cycles.

The current design removes the lift. The disc is 1 mm thinner than the capsule and the tube ends 2 mm above it, so the next capsule steps down onto the disc. Because nothing holds that capsule centred any more, the pocket is 4 mm larger in radius than the tube, so it still drops in when it is off-centre.

## Limits

The result is qualitative. It shows which geometry cannot work and which dimensions matter; it does not show that the printed module will be reliable. Real capsules dent, real prints have layer lines, and the capsule, servo and friction figures are nominal values, not measurements. Firmware should still treat "the disc moved but the IR sensor saw no capsule" as a fault to retry and then report.
