# RideCast build.py update

This update keeps the existing command-line interface and adds selectors for the new
shared `esp_common/` application.

## Install

1. Back up the current project-root `build.py`.
2. Copy this `build.py` into the same project-root folder, replacing the old helper.
3. Keep `common/` and `esp_common/` beside `build.py`.
4. Do not move the existing STM32, Heltec, or legacy ESP32-S3 application folders.

## Existing commands retained

```powershell
python build.py --build
python build.py --release
python build.py --esp --build
python build.py --esp32s3 --build
python build.py --configure
python build.py --flash
python build.py --debug
python build.py --all
python build.py --ports
python build.py --monitor --port COM5
python build.py --clean
```

## New shared firmware commands

Build the shared `esp_common/` source for ESP32-S3:

```powershell
python build.py --esp-common --build
```

Build the same shared source for classic ESP32-WROOM-32:

```powershell
python build.py --esp-wroom --build
```

Equivalent explicit board override:

```powershell
python build.py --esp-common --board esp32_devkitc/esp32/procpu --build
```

Release builds:

```powershell
python build.py --esp-common --release
python build.py --esp-wroom --release
```

Configure only:

```powershell
python build.py --esp-common --configure
```

Build and flash:

```powershell
python build.py --esp-common --all --flash-port COM7
python build.py --esp-wroom --all --flash-port COM8
```

Use the actual COM ports for your boards.

## Isolated build directories

The helper keeps each app/board cache separate:

```text
build/
  stm32h7b3_dk_app/<board>/
  esp_app/<board>/
  esp32s3/<board>/
  esp_common/esp32s3_devkitc_esp32s3_procpu/
  esp_common/esp32_devkitc_esp32_procpu/
```

This allows the two `esp_common` board variants to be built in separate terminals
without sharing CMake or devicetree output.

## Parallel builds

Terminal 1:

```powershell
python build.py --esp-common --build -j 4
```

Terminal 2:

```powershell
python build.py --esp-wroom --build -j 4
```

The two targets use different build directories. Avoid running `--clean` while
either build is in progress.

## Important

- `--esp32s3` still selects the old `esp32s3/` application.
- `--esp-common` selects the new shared `esp_common/` application for S3.
- `--esp-wroom` selects the same new shared application for classic WROOM.
- `--board` can override the board selected by either new selector.
- The script expects the Zephyr workspace at `zephyr_workspace/` as before.
- This is a build-helper update only; it does not modify STM32H7 or ESP firmware logic.
