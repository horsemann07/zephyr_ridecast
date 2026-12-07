# RideCast v1.4.0-dev.1 — Offline H7 simulator and LVGL heap adjustment

Apply over the v1.4.0-dev six-tab STM32H7 package, from the repository root. No Android, ESP32, shared protocol or map decoder changes. The simulation source is conditionally compiled and disabled by default.

## Fix normal UI first

The new UI retained a 32 KiB LVGL pool. Repeated `lv_draw_finalize_task_creation: Check failed: t != NULL` warnings are consistent with draw-task allocation failure. This patch increases the internal LVGL pool to 64 KiB; it does not relocate the pool or change LCD/SDRAM configuration. The root cause and sufficiency of 64 KiB need on-target confirmation.

Keep `CONFIG_RIDECAST_SIMULATION=n` in `stm32h7b3_dk_app/prj.conf` and run `python build.py --all --pristine` from the root. Verify the light dashboard renders and serial warnings stop, then test each tab. If the linker reports RAM overflow, stop and inspect the linker RAM usage rather than moving the pool blindly. If the warning remains, capture the first boot messages and LVGL allocation errors. Do not suppress warnings.

## Enable standalone simulation

In `stm32h7b3_dk_app/prj.conf` change `CONFIG_RIDECAST_SIMULATION=n` to `CONFIG_RIDECAST_SIMULATION=y`, then run `python build.py --all --pristine`. In this build the physical RideCast UART init/processing and map ACK transmission are skipped. No phone or ESP32 is needed. Synthetic LOC1, NAV1 and RCM2 frames enter existing receive handlers; the offline schematic JPEG is embedded in flash and must not be used for navigation. The Home speed, RPM, fuel, gear, ODO, direction indicators, battery and clock use demo values. The automatic loop updates location/route and generates music, messages, call priority and Wi-Fi/BLE disconnect/reconnect events. The UART indicator represents a simulated heartbeat, not a physical link. Demo events use the existing UI handlers. Existing Settings > More settings > Debug demo controls allow manual call/message events. No real calls, contact synchronization, media playback or online requests occur.

| Second | Event |
|---:|---|
| 0 | Simulated links, offline map, stationary GPS |
| 5–20 | Acceleration |
| 10 | Active route |
| 15 | Music |
| 20 | SMS |
| 25 | Priority message and call; call takes precedence |
| 35 | Call ends; next song |
| 40 | Turn changes |
| 50 | Wi-Fi/BLE disconnect; GPS goes stale |
| 55 | Wi-Fi/BLE recover |
| 60 | Arrival |
| 65 | Repeat |

## Disable

Set `CONFIG_RIDECAST_SIMULATION=n` and rebuild with `--pristine`. The normal physical UART and live data path return. Synthetic code and JPEG are excluded from compilation. The original UI's Debug-only mock controls are independent of the new build-time simulator and remain present.

## Changed files

- `Kconfig`, `CMakeLists.txt`: define option and compile only when enabled.
- `prj.conf`: 64 KiB internal LVGL pool, simulation defaults off.
- `src/simulation.c`, `src/simulation.h`, `src/simulation_map.inc`: offline simulation logic, interfaces and embedded JPEG.
- `src/main.c`: conditional simulator init/tick or normal UART processing, under existing LVGL locking.
- `src/host_uart.c`: suppress physical map ACK in simulator build.
- `src/dashboard_ui.inc`: conditional simulation bindings and events.
- `tests/ui_host/check_sim.c`: mocked UI/protocol regression test.

## Verification limits

Host-side normal and simulation state tests passed with mocked LVGL and map receiver, including map header/chunk/CRC validation and UI event priority. These tests do not allocate the real LVGL heap or decode JPEG on target, exercise actual SDRAM, or prove a successful Zephyr build. Full target compilation and hardware tests are pending. The simulation is an automatic UI demonstration, not a complete vehicle or network emulator. Some future UI features (actual media artwork, contacts, real phone controls) remain mock placeholders.
