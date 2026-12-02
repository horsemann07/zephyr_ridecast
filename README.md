# RideCast — Embedded Platform & Android Companion

RideCast is a connected mobility platform with a Zephyr RTOS-based ESP32 networking processor, an STM32H7 display/host processor, an Android companion application and optional Windows diagnostics/live-map tools.

This README is the onboarding guide for a new developer. It explains the repository layout, Windows development environment, Zephyr workspace, Python dependencies, board toolchains, build commands, flashing, debugging, serial monitoring, Android application development, and the first validation steps.

> **Project baseline:** The existing development logs show Zephyr 4.5.0, Python 3.12.10, CMake 4.4.3, west 1.5.0, and Zephyr SDK 1.0.1. Keep the repository's pinned Zephyr checkout and the working SDK/tool versions together. Do not upgrade the Zephyr submodule or SDK independently without testing all targets.

---

## 1. System overview

RideCast uses the ESP32 for connectivity and the STM32H7 as the primary embedded host/display.

```text
                         Android phone
                         RideCast Android v1.0
                              |
                       Wi-Fi / TCP 4242
                         LOC1 messages
                              |
                              v
                    +-------------------+
                    |      ESP32        |
                    |                   |
                    | Wi-Fi AP + DHCP   |
                    | TCP GPS receiver  |
                    | BLE (future work) |
                    | UART bridge       |
                    | UDP map mirror    |
                    +-------------------+
                         |           |
             UART1       |           | UDP broadcast
          921600 baud    |           | port 4243
                         v           v
                 +-------------+  +----------------+
                 |  STM32H7    |  | Windows PC     |
                 |             |  | Python receiver|
                 | Primary LCD |  | Browser map    |
                 | Status      |  | Diagnostics    |
                 | Telemetry   |  +----------------+
                 | Future map  |
                 +-------------+
```

### Responsibilities

| Component                             | Responsibility                                                                                                     |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| ESP32-S3 / ESP32-WROOM / Heltec ESP32 | Wi-Fi access point, DHCP, Android TCP GPS input, LOC1 validation, UART forwarding, Windows UDP mirror              |
| STM32H7                               | Primary embedded display, UART protocol reception, connection notifications, GPS telemetry and future embedded map |
| Android companion v1.0                | Live GPS, Wi-Fi/TCP LOC1 streaming, ACK diagnostics, settings and foreground location service                      |
| Windows tools                         | Build/flash tools, serial diagnostics, optional live-map demonstration                                             |

### Important operating behaviour

- STM32H7 remains the primary embedded host and display.
- ESP32 can continue receiving Android GPS when STM32H7 is disconnected.
- A missing H7 heartbeat must not prevent the ESP32 from accepting a valid Android GPS connection.
- Valid Android location messages are acknowledged independently of optional UART/UDP forwarding.
- When H7 is connected, the ESP32 continues sending RideCast status and location frames over UART.
- Windows UDP mirroring is designed to work without STM32H7; end-to-end UDP reception is not yet verified and the last reported initialization failed with errno=109.
- The ESP UART worker answers PING/PONG independently of Wi-Fi, DHCP, TCP and BLE; network commands remain in the application service loop. UART TX is serialized with a mutex.
- Standalone ESP32 operation is for resilience and testing. It does not replace STM32H7.

The current shared ESP demo application reports BLE as future work; do not assume BLE functionality is implemented merely because BLE is part of the planned architecture.

---

## Getting Started – Clone RideCast Repository

### Step 1: Install Git

Install Git for Windows:

https://git-scm.com/downloads

Verify:

```powershell
git --version
```

### Step 2: Clone the complete RideCast repository

Open PowerShell and navigate to your development workspace:

```powershell
cd C:\Users\$env:USERNAME\workspace
```

Clone the repository with all registered submodules:

```powershell
git clone --recurse-submodules https://github.com/horsemann07/zephyr_ridecast.git
```

Enter the project:

```powershell
cd zephyr_ridecast
```

**Important:** Always use `--recurse-submodules` when cloning RideCast for the first time.

### Step 3: Understand what gets cloned

The repository contains the embedded firmware, Android application, shared protocol and desktop tools (see the full repository layout below). `common/` is a regular directory. Zephyr is a Git submodule pinned to the commit recorded by RideCast.

### Step 4: Initialize submodules if required

If the repository was cloned without `--recurse-submodules`, run:

```powershell
git submodule sync --recursive
git submodule update --init --recursive
```

This downloads and checks out Zephyr at the commit recorded by RideCast.

### Step 5: Verify the checkout

```powershell
git status
git submodule status --recursive
```

Check the Zephyr manifest:

```powershell
Test-Path .\zephyr_workspace\zephyr\west.yml
```

Expected:

```text
True
```

### Step 6: Continue with Zephyr environment installation

Once cloning and submodule initialization are complete, continue to the Development Environment Setup section below.

Do not manually clone another Zephyr repository into `zephyr_workspace/zephyr`.

## 2. Repository layout

Current logical layout (generated directories and optional files may not exist until setup/build):

```text
zephyr_ridecast/
├── .vscode/                       # tasks, extension recommendations, debug configurations
├── bringup/                       # hardware validation material
├── common/                        # shared UART and LOC1 protocol
├── docs/                          # project documentation
├── esp_common/                    # unified ESP firmware for all ESP selectors
│   ├── CMakeLists.txt
│   ├── Kconfig
│   ├── prj.conf
│   ├── include/
│   ├── src/
│   │   ├── main.c
│   │   ├── rc_esp_app.c
│   │   ├── rc_esp_uart.c
│   │   ├── rc_esp_command.c
│   │   ├── rc_esp_wifi.c
│   │   ├── rc_esp_dhcp.c
│   │   ├── rc_esp_tcp.c
│   │   └── rc_esp_udp.c
│   └── boards/                    # per-board overlays
├── stm32h7b3_dk_app/              # STM32H7 host/display application
├── android/
│   └── RideCast-Android/
│       ├── app/                   # Kotlin / Jetpack Compose sources
│       ├── gradle/                # wrapper configuration
│       ├── docs/                  # architecture, tests, Phase 6 roadmap
│       ├── tools/                 # mock TCP server and helper tools
│       ├── releases/              # milestone APKs (when copied here)
│       └── README.md
├── scripts/                       # helper and desktop tools, if present
├── zephyr_workspace/
│   ├── zephyr/                    # pinned Zephyr submodule
│   ├── .west/                     # generated workspace metadata
│   ├── .venv/                     # generated Python environment
│   └── modules/                   # West-managed dependencies
├── build/                         # generated, isolated firmware builds
├── build.py                       # main firmware build/flash/debug helper
├── README.md
└── .gitmodules
```

Legacy `esp32s3/` and `esp_app/` directories, if retained, are not selected by the current build helper. Do not assume they have been deleted from every checkout. Use actual source and board overlays as the authority.

### Which application should I work on?

| Application                 | Selector                      | Purpose                     |
| --------------------------- | ----------------------------- | --------------------------- |
| `stm32h7b3_dk_app/`         | No ESP selector               | STM32H7 host/display        |
| `esp_common/`               | `--esp32s3` or `--esp-common` | ESP32-S3 DevKitC            |
| `esp_common/`               | `--esp-wroom`                 | Classic ESP32-WROOM DevKitC |
| `esp_common/`               | `--esp` or `--esp-heltec`     | Heltec WiFi LoRa 32 V2      |
| `android/RideCast-Android/` | Gradle (not `build.py`)       | Android companion           |

`--esp32s3` and `--esp-common` are aliases for the same application and default board. All ESP selectors use `esp_common/`.

### Shared code

`common/` contains the shared UART framing and message identifiers. When changing shared IDs or payloads, update the common definitions, ESP encoder, STM32 decoder and dashboard together. Check Android and Windows compatibility before changing LOC1. Build both firmware targets before hardware tests.

---

## 3. Development host and required tools

The documented workflow is for **native Windows 10/11 using PowerShell**.

Use native Windows for the USB flashing/debugging workflow. WSL can be useful for other development tasks, but Windows USB device access and flashing can require additional configuration.

### 3.1 Required host tools

| Tool                         | Purpose                                         | Required for               |
| ---------------------------- | ----------------------------------------------- | -------------------------- |
| Git for Windows              | Clone repository and manage Zephyr submodule    | All targets                |
| Python 3.12.x                | Run build helper and create virtual environment | All targets                |
| CMake                        | Generate the build system                       | All targets                |
| Ninja                        | Execute the generated build                     | All targets                |
| Device Tree Compiler (`dtc`) | Compile Zephyr devicetree                       | All targets                |
| gperf                        | Zephyr build-time generation                    | All targets                |
| 7-Zip                        | Extract Zephyr SDK archive                      | SDK installation           |
| Zephyr SDK                   | Cross-compilers, GDB and host tools             | All targets                |
| STM32CubeProgrammer          | Default STM32H7 flash runner                    | STM32H7 flashing           |
| Espressif OpenOCD            | ESP32 JTAG debugging                            | ESP debug only             |
| USB serial driver            | Make a USB-UART device appear as a COM port     | Depending on board/adapter |

The project build helper installs Python packages. It does **not** install all Windows host tools, Zephyr SDK, STM32CubeProgrammer or Espressif OpenOCD.

### 3.2 Check whether tools are already installed

Open a new PowerShell window:

```powershell
python --version
py -3.12 --version
git --version
cmake --version
ninja --version
dtc --version
gperf --version
7z
```

The existing development logs showed:

```text
Python       3.12.10
CMake        4.4.3
Zephyr       4.5.0
west         1.5.0
Zephyr SDK   1.0.1
```

These are the observed working-environment versions, not a claim that every newer version is automatically compatible. Prefer the versions already used by the project when onboarding a new developer.

### 3.3 Install missing host tools with winget

First check that `winget` is available:

```powershell
winget --version
```

Install only the packages that are missing:

```powershell
winget install --id Git.Git -e
winget install --id Python.Python.3.12 -e
winget install --id Kitware.CMake -e
winget install --id Ninja-build.Ninja -e
winget install --id oss-winget.dtc -e
winget install --id oss-winget.gperf -e
winget install --id 7zip.7zip -e
```

Close and reopen PowerShell after installation so the updated PATH is loaded.

If a package ID is unavailable in your Windows package sources, install that tool from its official project website and add its executable directory to PATH.

---

## 4. Install the Zephyr SDK

The Zephyr SDK supplies the cross-compilers and related tools used by Zephyr. It is separate from Python, west, CMake and Ninja.

The existing RideCast build log detected:

```text
C:\Users\<username>\zephyr-sdk-1.0.1
```

If this SDK is already installed and your build log reports the Zephyr toolchain successfully, do not reinstall it just for this project.

### 4.1 Download Zephyr SDK 1.0.1

For a new Windows developer, use the SDK version that matches the current project baseline.

Official release asset:

```text
https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v1.0.1/zephyr-sdk-1.0.1_windows-x86_64_gnu.7z
```

Download it into the user profile directory:

```powershell
Set-Location $HOME

curl.exe -L `
  -o zephyr-sdk-1.0.1_windows-x86_64_gnu.7z `
  "https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v1.0.1/zephyr-sdk-1.0.1_windows-x86_64_gnu.7z"
```

Extract it:

```powershell
7z x .\zephyr-sdk-1.0.1_windows-x86_64_gnu.7z
```

The expected directory is:

```text
C:\Users\<username>\zephyr-sdk-1.0.1\
```

### 4.2 Run the SDK setup script

Open a normal (non-administrator) terminal:

```powershell
Set-Location "$HOME\zephyr-sdk-1.0.1"
.\setup.cmd
```

Complete the setup. If the setup asks which toolchains to install, select the architectures required by this repository:

- ARM for STM32H7.
- Xtensa for classic ESP32 and ESP32-S3.

Run the setup script again if you move the SDK directory after registering it.

### 4.3 Set SDK environment variables for the current PowerShell session

If automatic SDK discovery does not work, set:

```powershell
$env:ZEPHYR_SDK_INSTALL_DIR = "$HOME\zephyr-sdk-1.0.1"
$env:ZEPHYR_TOOLCHAIN_VARIANT = "zephyr"
```

These commands affect the current PowerShell session. To make them permanent, use Windows Environment Variables after confirming the path.

Verify that the directory exists:

```powershell
Test-Path "$HOME\zephyr-sdk-1.0.1"
```

---

## 5. Get the RideCast source and Zephyr submodule

### 5.1 Verify the cloned repository

Follow the Getting Started clone instructions above. The helper expects `zephyr_workspace\zephyr\west.yml` to exist. From the project root:

```powershell
Test-Path .\zephyr_workspace\zephyr\west.yml
```

If the result is `False`, initialize submodules before running setup.

### 5.2 Check the Zephyr version

```powershell
git -C .\zephyr_workspace\zephyr describe --tags --always
```

The current project baseline is Zephyr 4.5.0. If a new developer checks out a different commit or tag, confirm it with the project maintainer before building.

Do not run a random `git pull` inside the Zephyr submodule. The project should use a known, reviewed Zephyr revision.

---

## 6. Set up the Python environment and West

The project uses its own Python virtual environment:

```text
zephyr_workspace\.venv\
```

This is the Python environment used by `build.py`. It is separate from any other virtual environment that may appear in your PowerShell prompt.

### 6.1 What the build helper installs

The current `build.py --setup` implementation:

1. Creates `zephyr_workspace\.venv` if it does not exist.
2. Installs `west`.
3. Installs `pyserial`.
4. Installs `esptool`.
5. Installs the Python requirements from:

   ```text
   zephyr_workspace\zephyr\scripts\requirements.txt
   ```

6. Initializes the local West workspace if `.west\config` does not exist.
7. Runs `west update` only when `--fetch-deps` is supplied.
8. Runs `west zephyr-export`.

Do not manually install these packages into the system Python unless you have a specific reason. Use the project-managed environment.

### 6.2 First-time setup command

Run this from the RideCast project root:

```powershell
py -3.12 .\build.py --setup --fetch-deps
```

This is the full first-time setup. The first `west update` can take several minutes because it downloads the modules declared by the Zephyr manifest.

Wait until the command completes successfully.

For an already initialized workspace that only needs its Python environment repaired, use:

```powershell
py -3.12 .\build.py --setup
```

Do not add `--fetch-deps` to every normal build. Use it when initializing a fresh workspace or intentionally updating the West-managed modules.

### 6.3 Verify the project Python environment

From the project root:

```powershell
.\zephyr_workspace\.venv\Scripts\python.exe --version
.\zephyr_workspace\.venv\Scripts\python.exe -m pip --version
.\zephyr_workspace\.venv\Scripts\west.exe --version
```

Check installed packages:

```powershell
.\zephyr_workspace\.venv\Scripts\python.exe -m pip list
```

Important packages installed by the helper include:

| Package                            | Why it is installed                               |
| ---------------------------------- | ------------------------------------------------- |
| `west`                             | Zephyr workspace, build, flash and debug commands |
| `pyserial`                         | COM-port discovery and serial monitor             |
| `esptool`                          | ESP32 serial flashing support                     |
| Zephyr `requirements.txt` packages | Zephyr build and tooling dependencies             |

The helper installs the Zephyr requirements file as a whole. Its exact package list is controlled by the checked-out Zephyr revision.

### 6.4 If the Python environment was created with the wrong Python version

First check:

```powershell
.\zephyr_workspace\.venv\Scripts\python.exe --version
```

If it is not the intended Python version, close processes using that environment, rename or remove only:

```text
zephyr_workspace\.venv
```

Then recreate it:

```powershell
py -3.12 .\build.py --setup
```

Do not delete `zephyr_workspace\zephyr`, `.west`, or the whole workspace to repair a Python virtual environment.

---

## 7. Fetch Espressif Wi-Fi/Bluetooth binary blobs

The Espressif HAL uses vendor binary libraries for radio functionality. After `west update`, fetch the blobs required by the ESP32 application.

Run:

```powershell
Set-Location .\zephyr_workspace

.\.venv\Scripts\west.exe blobs fetch hal_espressif

Set-Location ..
```

This is separate from `build.py --setup`; the current helper does not run the blob-fetch command automatically.

If the blob fetch fails, check internet access, the West module checkout and the Zephyr module manifest before trying to build the ESP Wi-Fi application.

---

## 8. Install board-specific programming and debugging tools

### 8.1 STM32H7B3I-DK tools

The STM32H7B3I-DK board includes an onboard STLINK-V3E debug/programming interface.

Install **STM32CubeProgrammer** from STMicroelectronics:

```text
https://www.st.com/en/development-tools/stm32cubeprog.html
```

The Zephyr board configuration uses the STM32CubeProgrammer runner by default for flashing. The current `build.py` calls `west flash` without overriding the STM32 runner, so STM32CubeProgrammer must be available for the normal H7 flash flow.

After installation, verify that the command-line executable is available. A common installation location is:

```text
C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\
```

The exact directory depends on the installer version.

If the ST-LINK device is not detected:

1. Check the USB cable and board power.
2. Check Windows Device Manager.
3. Install or repair the ST-LINK USB driver supplied by ST.
4. Open STM32CubeProgrammer and check that the ST-LINK probe is detected.

Useful tools:

- STM32CubeProgrammer: flash, erase, verify and inspect the STM32.
- ST-LINK: onboard programming/debug interface.
- Zephyr SDK GDB: debugger client.
- OpenOCD: debug server used by the default `build.py --debug` path, if the installed SDK's OpenOCD supports the probe/board.

Official Zephyr board documentation:

```text
https://docs.zephyrproject.org/4.5.0/boards/st/stm32h7b3i_dk/doc/index.html
```

### 8.2 ESP32-S3 and classic ESP32 tools

The build helper installs `esptool` inside the project Python environment. This is used by the Zephyr ESP32 flash runner.

For ESP JTAG debugging, install Espressif's patched OpenOCD:

```text
https://github.com/espressif/openocd-esp32/releases
```

The current `build.py` debug configuration uses these fixed paths:

```text
C:\tools\openocd-esp32\bin\openocd.exe
C:\tools\openocd-esp32\share\openocd\scripts
```

Extract the Windows x64 release so those exact paths exist.

Verify:

```powershell
Test-Path C:\tools\openocd-esp32\bin\openocd.exe
Test-Path C:\tools\openocd-esp32\share\openocd\scripts
```

This OpenOCD installation is for ESP JTAG debugging. It is not needed for ordinary compilation. Serial flashing uses the ESP32 flash runner and `esptool`.

**Hardware note:** ESP32-S3 boards may expose native USB Serial/JTAG. A classic ESP32-WROOM DevKitC normally uses a USB-to-UART bridge for its console/programming port and may need an external JTAG adapter for JTAG debugging.

### 8.3 USB serial drivers

If a board or USB-to-UART adapter does not appear as a COM port in Device Manager, identify its USB bridge first.

Common bridges include:

- Silicon Labs CP210x.
- WCH CH340/CH341.
- FTDI USB-to-serial.

Install only the driver matching the actual USB bridge. Do not guess the driver based only on the ESP32 chip.

---

## 9. Configure RideCast Wi-Fi credentials

The shared ESP application keeps its Wi-Fi configuration in:

```text
esp_common\prj.conf
```

The current demo defaults are:

```ini
CONFIG_RC_DEMO_SSID="Ridcast"
CONFIG_RC_DEMO_PSK="RideCast123"
```

Change the SSID/password to the values required by your test setup.

The WPA2 password must satisfy the application's configured validation requirements. Keep the Android GPS Sender and Windows PC connected to the same ESP32 access point.

Do not commit personal or production Wi-Fi passwords to a public repository. Use a local configuration or a project-approved secret-management approach for non-demo credentials.

---

## 10. Build targets and commands

Run from the RideCast repository root. Each target uses its own build directory.

| Target              | Application         | Board                                | DEBUG build                            |
| ------------------- | ------------------- | ------------------------------------ | -------------------------------------- |
| STM32H7             | `stm32h7b3_dk_app/` | `stm32h7b3i_dk`                      | `python build.py --build`              |
| ESP32-S3            | `esp_common/`       | `esp32s3_devkitc/esp32s3/procpu`     | `python build.py --esp32s3 --build`    |
| ESP32-S3 alias      | `esp_common/`       | `esp32s3_devkitc/esp32s3/procpu`     | `python build.py --esp-common --build` |
| Classic ESP32-WROOM | `esp_common/`       | `esp32_devkitc/esp32/procpu`         | `python build.py --esp-wroom --build`  |
| Heltec ESP32        | `esp_common/`       | `heltec_wifi_lora32_v2/esp32/procpu` | `python build.py --esp-heltec --build` |

Use `--release` instead of `--build` to create a release build. Use `--pristine` when intentionally reconfiguring a target from scratch. Do not combine two board selectors.

The WROOM target is for classic ESP32 DevKitC-style boards with ESP32-WROOM. Confirm the actual module and overlay: WROVER may reserve GPIO16/17 for PSRAM. Heltec pin mapping and radio configuration must also be checked independently.

---

## 11. Build helper command reference

The current helper uses unified ESP source and supports all selectors listed below.

| Command                                                         | Meaning                                                   |
| --------------------------------------------------------------- | --------------------------------------------------------- |
| `python build.py --setup`                                       | Create/install the project Python/West environment        |
| `python build.py --setup --fetch-deps`                          | Set up and run `west update`                              |
| `python build.py --build`                                       | Build DEBUG profile for selected target                   |
| `python build.py --release`                                     | Build RELEASE profile for selected target                 |
| `python build.py --configure`                                   | Configure DEBUG build only; do not compile                |
| `python build.py --flash`                                       | Flash an existing selected build                          |
| `python build.py --all`                                         | DEBUG build, then flash; optional monitor with `--port`   |
| `python build.py --esp32s3 --all --flash-port COM7 --port COM7` | Build, flash and monitor S3 (example ports)               |
| `python build.py --debug --debug-runner openocd`                | Override the debug runner                                 |
| `python build.py --activate`                                    | Open activated PowerShell                                 |
| `python build.py --debug`                                       | Start the Zephyr GDB debug server for a prior DEBUG build |
| `python build.py --monitor --port COM5`                         | Open serial monitor                                       |
| `python build.py --ports`                                       | List detected COM ports                                   |
| `python build.py --clean`                                       | Delete the complete `build/` directory                    |
| `python build.py --pristine --build`                            | Force clean reconfiguration of the selected target        |
| `python build.py --board <board>`                               | Override the selected target's board                      |
| `python build.py -j 4`                                          | Use four parallel build jobs                              |

### Important distinction: `--build` versus `--debug`

- `--build` creates a DEBUG-configuration firmware image.
- `--debug` starts `west debugserver`; West can rebuild the selected image if needed. It does not automatically flash the image.
- `--debug` requires a previous DEBUG build for the selected application and board.

### Selecting the application

| Selector                 | Application folder  | Default board                        |
| ------------------------ | ------------------- | ------------------------------------ |
| No selector              | `stm32h7b3_dk_app/` | `stm32h7b3i_dk`                      |
| `--esp` / `--esp-heltec` | `esp_common/`       | `heltec_wifi_lora32_v2/esp32/procpu` |
| `--esp32s3`              | `esp_common/`       | `esp32s3_devkitc/esp32s3/procpu`     |
| `--esp-common`           | `esp_common/`       | `esp32s3_devkitc/esp32s3/procpu`     |
| `--esp-wroom`            | `esp_common/`       | `esp32_devkitc/esp32/procpu`         |

Show all options:

```powershell
python .\build.py --help
```

---

## 12. Build directories and parallel builds

The build helper creates a separate directory for each application and board.

Expected layout:

```text
build/
│
├── stm32h7b3_dk_app/
│   └── stm32h7b3i_dk/
│
└── esp_common/
    ├── esp32s3_devkitc_esp32s3_procpu/
    ├── esp32_devkitc_esp32_procpu/
    └── heltec_wifi_lora32_v2_esp32_procpu/
```

The exact folder names are derived from the board target by replacing `/` and `@` with `_`.

### Build ESP32-S3 and WROOM in parallel

Open two PowerShell terminals in the project root.

Terminal 1:

```powershell
python .\build.py --esp-common --build -j 4
```

Terminal 2:

```powershell
python .\build.py --esp-wroom --build -j 4
```

These commands use different build directories and therefore do not share CMake caches or generated devicetree files.

If the PC has limited CPU/RAM, use fewer jobs per build, for example `-j 2`.

Do not run two builds of the same application/board into the same build directory at the same time. In particular `--esp32s3` and `--esp-common` share one build directory.

### Incremental builds

Normal builds use the existing target build directory and Zephyr's automatic pristine detection. Do not use `--pristine` for every build; it forces reconfiguration and increases build time.

Use:

```powershell
python .\build.py --esp-common --build --pristine
```

only when you intentionally want to reconfigure that selected target from scratch.

`--clean` deletes the entire `build/` directory. Do not run it while another terminal is building.

---

## 13. Find the generated firmware

The build helper prints the `.elf` path at the end of a successful build.

Typical outputs:

```text
build\stm32h7b3_dk_app\stm32h7b3i_dk\zephyr\zephyr.elf

build\esp_common\esp32s3_devkitc_esp32s3_procpu\zephyr\zephyr.elf

build\esp_common\esp32_devkitc_esp32_procpu\zephyr\zephyr.elf
```

The Zephyr build directory also contains generated files such as:

```text
zephyr.elf
zephyr.hex
zephyr.bin
zephyr.dts
.config
```

Use the ELF for debugging and symbol inspection. The binary/hex files are generated flash images. Do not edit generated files manually.

---

## 14. Flashing the boards

### 14.1 STM32H7B3I-DK

Build and flash:

```powershell
python .\build.py --all
```

Or flash a previously built image:

```powershell
python .\build.py --flash
```

The default STM32 board runner is STM32CubeProgrammer. Connect the board through its ST-LINK USB interface and make sure Windows detects it.

### 14.2 ESP32-S3 and ESP32-WROOM

Find the correct COM port:

```powershell
python .\build.py --ports
```

Then use the matching target selector and port, for example:

```powershell
python .\build.py --esp-common --flash --flash-port COM7
```

For WROOM:

```powershell
python .\build.py --esp-wroom --flash --flash-port COM8
```

Use the COM port shown by Device Manager or `--ports`.

ESP32-S3 flashing has succeeded on the current development machine. If another checkout reports a missing `--esp-idf-path` runner argument, check the selected board's generated runner configuration and the pinned Zephyr runner before modifying the helper. This is not a confirmed blocker on the working S3 setup.

### 14.3 Entering download mode

Some ESP32 boards enter the ROM downloader automatically using their USB-UART bridge's DTR/RTS control lines.

If flashing cannot connect:

1. Hold the board's BOOT button.
2. Press and release RESET/EN.
3. Release BOOT.
4. Retry the flash command.

The exact button sequence can vary by board.

---

## 15. Serial monitoring and logs

List COM ports:

```powershell
python .\build.py --ports
```

Open a monitor:

```powershell
python .\build.py --monitor --port COM5 --baud 115200
```

The helper uses the project Python environment's PySerial miniterm. Exit the monitor with `Ctrl+]`.

Typical console rates:

| Device/console                  |                                              Typical rate |
| ------------------------------- | --------------------------------------------------------: |
| STM32 console                   |        Check the application's UART/console configuration |
| ESP32-S3 native USB Serial/JTAG | USB serial; no UART1 baud setting for the native USB link |
| Classic ESP32 UART0 USB console |                                           Commonly 115200 |
| ESP32 UART1 link to H7          |                                                    921600 |

Do not confuse the ESP32 console port with UART1 connected to STM32H7.

The S3 uses UART1 GPIO17/GPIO18 for H7. The earlier overlay selected native USB Serial/JTAG (GPIO19/20) for console; during crash diagnosis UART0 was recommended as an alternative. Check the active overlay and monitor the matching USB port. UART0 console is normally 115200 baud.

The classic WROOM overlay uses UART0 for its USB console and UART1 GPIO17/GPIO16 for the H7 link. Check the exact board schematic and module before wiring.

---

## 16. ESP32-to-STM32H7 UART connection

The shared ESP application uses UART1 at 921600 baud.

The S3 heartbeat fix adds a dedicated UART worker and a TX mutex. PING receives PONG without waiting for Wi-Fi or TCP. The H7 sends PING every 2 seconds; UART status should be based on heartbeat freshness, not Wi-Fi association. Keep the main service call for other commands.

### ESP32-S3 DevKitC

| ESP32-S3 signal |   GPIO |
| --------------- | -----: |
| UART1 TX        | GPIO17 |
| UART1 RX        | GPIO18 |
| GND             |    GND |

### Classic ESP32-WROOM DevKitC

| ESP32 signal |   GPIO |
| ------------ | -----: |
| UART1 TX     | GPIO17 |
| UART1 RX     | GPIO16 |
| GND          |    GND |

Connect TX to the other board's RX, RX to the other board's TX, and connect grounds.

Use 3.3 V UART logic. Do not connect a 5 V UART signal directly to ESP32 GPIO.

The STM32 side must use the UART peripheral and pin configuration selected by the STM32H7 application's overlay/devicetree. Check that configuration before wiring; do not infer STM32 pins from the ESP overlay.

---

## 17. RideCast GPS data path

The current demonstration path is:

1. Android obtains real GPS fixes.
2. Android joins the ESP32 access point using DHCP.
3. Android sends the existing ASCII `LOC1` line to TCP port `4242`.
4. ESP32 validates the line and sends `OK\n` to the Android client for a valid sample.
5. ESP32 forwards a RideCast binary DATA frame over UART1 to STM32H7.
6. ESP32 attempts to mirror the raw LOC1 sample to Windows by UDP broadcast on port `4243` (pending end-to-end verification).
7. STM32H7 displays connection status and telemetry.
8. Windows can render the location in its browser dashboard.

Example LOC1 message:

```text
LOC1,174373728,783665296,0,0,300,51
```

Fields:

| Field     | Meaning              |
| --------- | -------------------- |
| Latitude  | Degrees × 10,000,000 |
| Longitude | Degrees × 10,000,000 |
| Speed     | cm/s                 |
| Heading   | centidegrees         |
| Accuracy  | cm                   |
| Age       | ms                   |

### Network defaults in the current shared ESP demo

| Setting                  | Value                 |
| ------------------------ | --------------------- |
| ESP access point address | `192.168.4.1`         |
| Subnet                   | `192.168.4.0/24`      |
| Android TCP receiver     | `192.168.4.1:4242`    |
| Windows UDP mirror       | Broadcast port `4243` |
| DHCP pool start          | `192.168.4.10`        |
| DHCP leases              | 8                     |

The Android phone and Windows PC should use DHCP on the ESP access point. Avoid assigning a static `169.254.x.x` address; that is an IPv4 link-local address and is not the expected RideCast AP lease.

---

## 18. Optional Windows live-map demo

The Windows map receiver is a separate desktop tool, not a Zephyr firmware target.

If `ridecast_windows_map.py` is present in the repository, its UDP mode can listen for ESP32 broadcast packets:

```powershell
python .\ridecast_windows_map.py --transport udp
```

Then open:

```text
http://127.0.0.1:8080
```

The Windows PC must be connected to the same ESP32 access point/subnet to receive its UDP broadcast.

The current demo map uses Leaflet/OpenStreetMap tiles. Real street tiles require an internet connection. The ESP32 AP is a local network and does not automatically provide internet access. An offline schematic can still be used to validate marker movement and telemetry.

The Windows dashboard is designed to be independent of STM32H7. STM32H7 remains the primary embedded display and future embedded map target.

**Current blocker:** the last reported UDP initialization logged `Enable broadcast failed errno=109` and disabled the mirror. Android GPS/TCP works, but do not mark the Windows mirror working until packets have been received.

To test raw UDP independently, stop the map receiver first, connect phone and PC to the AP and run:

```powershell
python -u -c "import socket; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.bind(('0.0.0.0',4243)); print('Listening on UDP 4243'); exec('while True:\n data,addr=s.recvfrom(4096)\n print(addr,data.decode())')"
```

Start Android streaming and look for `LOC1` datagrams from `192.168.4.1`. Allow UDP 4243 through Windows Firewall on the intended trusted network only. A second Wi-Fi adapter can preserve internet access for map tiles. For the initial demo, keep map rendering on Windows, not embedded tile rendering on H7.

---

## 19. Common troubleshooting

### `west` is not found

Use the project-managed executable:

```powershell
.\zephyr_workspace\.venv\Scripts\west.exe --version
```

Run setup if it is missing:

```powershell
py -3.12 .\build.py --setup
```

### `Zephyr submodule missing`

Check:

```powershell
Test-Path .\zephyr_workspace\zephyr\west.yml
```

If missing:

```powershell
git submodule update --init --recursive
```

### `West workspace missing`

Check:

```powershell
Test-Path .\zephyr_workspace\.west\config
```

Run:

```powershell
py -3.12 .\build.py --setup --fetch-deps
```

### CMake cannot find Ninja, dtc or gperf

Check:

```powershell
cmake --version
ninja --version
dtc --version
gperf --version
```

Install the missing host tool and reopen PowerShell so PATH is refreshed.

### Zephyr SDK/toolchain not found

Check that the SDK directory exists and setup was run:

```powershell
Test-Path "$HOME\zephyr-sdk-1.0.1"
```

For the current session:

```powershell
$env:ZEPHYR_SDK_INSTALL_DIR = "$HOME\zephyr-sdk-1.0.1"
$env:ZEPHYR_TOOLCHAIN_VARIANT = "zephyr"
```

Then retry the selected build.

### ESP32 Wi-Fi build fails due to missing radio library/blob

From the West workspace:

```powershell
cd .\zephyr_workspace
.\.venv\Scripts\west.exe blobs fetch hal_espressif
cd ..
```

### ESP32 OpenOCD not found

Check the exact paths expected by `build.py`:

```powershell
Test-Path C:\tools\openocd-esp32\bin\openocd.exe
Test-Path C:\tools\openocd-esp32\share\openocd\scripts
```

If they are false, extract Espressif OpenOCD into the expected directory or update the paths in `build.py` deliberately.

### STM32 flash cannot find STM32CubeProgrammer

Install STM32CubeProgrammer and ensure its CLI directory is available to the build process. Reopen PowerShell after updating PATH.

### ESP32 does not appear as a COM port

Check Device Manager and the USB-UART bridge. Install the correct CP210x, CH340/CH341 or FTDI driver if needed. Try a known data-capable USB cable.

### Build appears stuck during CMake generation

The first configure is slower because CMake scans the Zephyr modules and generates devicetree/Kconfig outputs. Subsequent incremental builds should reuse the target build directory.

Avoid `--pristine` unless necessary. Use a smaller `-j` value if memory pressure is high.

### ESP flashing says `--esp-idf-path` is required

Check the pinned runner and generated runner arguments if this error occurs. The current S3 flash workflow has worked; do not change a working runner solely because of this historical warning.

---

### DHCP crash when a phone associates

A previously reproduced failure occurred in `net_socket_service` immediately after Wi-Fi association, with `EXCCAUSE 0` and `Invalid SP`. Increasing the socket service stack resolved the reported DHCP failure:

```ini
CONFIG_NET_SOCKETS_SERVICE_STACK_SIZE=8192
```

Keep this setting in `esp_common/prj.conf` for the current baseline. The improvement is confirmed by the developer; the exact low-level cause was not independently proven. If the crash returns, capture the fatal exception and thread stack data before changing other modules.

### UART online but Wi-Fi/BLE offline

This is a valid state. Check for `[UART RX] PING | [UART TX] PONG` on the ESP console. If these appear but H7 reports offline, inspect the H7 RX path and dashboard heartbeat logic separately.

---

## 20. First-day checklist for a new developer

Use this sequence for a clean workstation.

- [ ] Install Git, Python 3.12, CMake, Ninja, DTC, gperf and 7-Zip.
- [ ] Install Zephyr SDK 1.0.1 and run `setup.cmd`.
- [ ] Clone RideCast with submodules, or initialize them.
- [ ] Confirm `zephyr_workspace\zephyr\west.yml` exists.
- [ ] Run `py -3.12 .\build.py --setup --fetch-deps`.
- [ ] Fetch Espressif blobs with `west blobs fetch hal_espressif`.
- [ ] Install STM32CubeProgrammer for STM32H7 flashing.
- [ ] Install Espressif OpenOCD for ESP JTAG debugging.
- [ ] Confirm the board's USB serial port appears in Device Manager.
- [ ] Build STM32H7 using `python .\build.py --build`.
- [ ] Build ESP32-S3 shared application using `python .\build.py --esp-common --build`.
- [ ] Build classic ESP32-WROOM shared application using `python .\build.py --esp-wroom --build`.
- [ ] Record the exact Zephyr commit, SDK version and board revision used.
- [ ] Do not flash until the correct board and COM port have been confirmed.

---

## 21. Development rules

1. **Keep STM32H7 in the architecture.** Standalone ESP operation is an additional capability, not a replacement.
2. **Keep the unified ESP selectors documented.** All current ESP selectors use `esp_common/`; document any future selector changes.
3. **Keep build directories isolated.** Never share one CMake build directory between different boards.
4. **Do not run `--clean` during a build.**
5. **Do not run `west update` casually.** It changes module revisions and can change build behaviour.
6. **Keep protocol definitions shared.** Update ESP and STM32 together when changing frame IDs or payloads.
7. **Check overlays before wiring.** GPIO availability depends on the exact module/board.
8. **Do not confuse build success with flash success.** A generated ELF does not prove that the board was programmed.
9. **Keep secrets out of Git.** Do not commit production Wi-Fi passwords or private keys.
10. **Record reproducible versions.** Note Zephyr commit, west version, Zephyr SDK version, board revision and tool versions when reporting a build issue.

---

## 22. Official references

- Zephyr 4.5 Getting Started:  
  https://docs.zephyrproject.org/4.5.0/develop/getting_started/index.html

- Zephyr SDK documentation:  
  https://docs.zephyrproject.org/4.5.0/develop/toolchains/zephyr_sdk.html

- Zephyr SDK 1.0.1 release:  
  https://github.com/zephyrproject-rtos/sdk-ng/releases/tag/v1.0.1

- STM32H7B3I-DK board documentation:  
  https://docs.zephyrproject.org/4.5.0/boards/st/stm32h7b3i_dk/doc/index.html

- STM32CubeProgrammer:  
  https://www.st.com/en/development-tools/stm32cubeprog.html

- Espressif OpenOCD releases:  
  https://github.com/espressif/openocd-esp32/releases

- Espressif Zephyr binary blobs:  
  https://docs.zephyrproject.org/latest/boards/espressif/common/system-requirements.html

- Zephyr west build documentation:  
  https://docs.zephyrproject.org/4.5.0/develop/west/build-flash-debug.html

---

## 23. Android companion — v1.0 (Phases 1–5)

Project: [`android/RideCast-Android/`](android/RideCast-Android/README.md). Open this subdirectory in Android Studio, not the repository root. Kotlin/Jetpack Compose and Material 3 provide the dark dashboard with Home, Connection, Activity and Settings screens.

| Phase | Scope                                                                                 |
| ----- | ------------------------------------------------------------------------------------- |
| 1     | Dark UI, speedometer, navigation                                                      |
| 2     | Fused GPS, LOC1 encoding, TCP and ACK                                                 |
| 3     | Android system Wi-Fi association, network-bound TCP, automatic TCP reconnect          |
| 4     | Live telemetry, ACK counters and diagnostic logs                                      |
| 5     | Foreground location service, persistent notification and settings, stale-fix handling |

The current development conversation records a migration to AGP 9.4.0 and Gradle 9.6.0, with JDK 21 recommended. The developer reports a successful Android build. Check the committed Gradle files for exact versions; the original Android package documentation may still mention the older AGP 8.7.3 / Gradle 8.9 baseline. Keep the actual wrapper, AGP and Compose plugin versions aligned. Update the nested Android README to match the working checkout.

### Build and install (Windows)

From the repository root:

```powershell
Push-Location .\android\RideCast-Android
.\gradlew.bat --version
.\gradlew.bat :app:assembleDebug
.\gradlew.bat :app:testDebugUnitTest
adb devices
adb install -r app/build/outputs/apk/debug/app-debug.apk
Pop-Location
```

Use the committed Gradle wrapper; if it is missing, regenerate it for the version specified by the project's wrapper properties. Android Studio SDK Platform 35 is the original project baseline; use the actual `compileSdk` in the current build file. If APK installation reports a signature mismatch, do not uninstall the existing app without considering its data.

### Run and validate

1. Join `Ridcast` from Android Wi-Fi settings using DHCP. Keep the local connection when Android warns it has no internet.
2. Open RideCast, allow precise location and notifications, and enable device location.
3. Verify Settings points to `192.168.4.1:4242`, then start streaming while the app is visible.
4. Check fresh GPS and `OK` ACKs in Activity. A phone-to-ESP ACK does not prove H7 or Windows received a mirror.
5. Lock the screen, reconnect Wi-Fi, and test stopping through the notification. These lifecycle tests still need to be recorded on hardware.

Android manages Wi-Fi association; automatic TCP reconnect does not guarantee automatic AP reassociation. The foreground location service is subject to OS/OEM power policies. GPS data uses plaintext local TCP; use a trusted AP.

For UI-only development, create an Android Studio virtual device (Google Play system image), select it and press Run. Emulator Extended Controls → Location can supply simulated fixes. The included `tools/mock_esp_server.py` can test TCP without ESP; the Android Emulator host address is `10.0.2.2` if the app's Wi-Fi route selection permits it. Physical ESP Wi-Fi association still requires a real device.

### Commit source and milestone APKs

Commit source, Gradle scripts and wrapper, documentation and selected APKs. Exclude `.gradle/`, `.kotlin/`, `.idea/`, `**/build/`, `local.properties`, signing keys and secrets. In the Android `.gitignore`, ignore `*.apk` and `*.aab`, but allow `!releases/` and `!releases/*.apk`.

From the Android project root after building:

```powershell
New-Item -ItemType Directory -Force releases
Copy-Item app/build/outputs/apk/debug/app-debug.apk releases/RideCast-v1.0-debug.apk -Force
```

From repository root, stage the selected files and review `git status --short` before committing. Only keep milestone APKs; a debug-signed APK is for development/testing, not a production-signed release.

---

## 24. VS Code build and debugging workflow

Recommended extensions: [Dedicated Tasks](https://marketplace.visualstudio.com/items?itemName=janjoerke.dedicated-tasks), [Microsoft C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools), [RTOS Views](https://marketplace.visualstudio.com/items?itemName=mcu-debug.rtos-views). Open the main repository in VS Code. Use `.vscode/tasks.json` and the Dedicated Tasks sidebar (or Terminal → Run Task) to run build/flash/debug/monitor tasks.

Check existing task labels and ELF paths after the ESP consolidation. Previously separate legacy and shared S3 tasks now invoke the same target. Group tasks by STM32H7, ESP32-S3, WROOM, Heltec, Android and Workspace as applicable; do not assume Android tasks are already configured.

Start a debug server after building and flashing the matching debug firmware:

```powershell
# STM32H7 (onboard ST-Link via OpenOCD)
python build.py --debug
# ESP32-S3 (Espressif OpenOCD via native USB JTAG)
python build.py --esp32s3 --debug
```

Run only one default-port debug server at a time. Connect VS Code through a matching architecture-specific GDB and ELF (`localhost:3333` by default). STM32 uses ARM GDB; S3 uses Xtensa GDB. For S3, use the shared `build/esp_common/esp32s3_devkitc_esp32s3_procpu/zephyr/zephyr.elf` path. If halted in boot ROM, continue to a hardware breakpoint at `main` rather than source stepping immediately. S3 software flash breakpoints failed in the observed configuration; use hardware breakpoints and respect the hardware limit. The observed Zephyr OpenOCD runner reports no Xtensa RTOS thread awareness; XRTOS thread listing is not verified for ESP. STM32 RTOS awareness is supported by the relevant Cortex-M runner but must still be tested on the local setup.

---

## 25. Phase 6 — planned work

See [`android/RideCast-Android/docs/PHASE_6_TODO.md`](android/RideCast-Android/docs/PHASE_6_TODO.md) for the detailed roadmap. Finish Windows UDP and standalone validation before expanding features.

- [ ] Versioned navigation protocol, keeping LOC1 compatible.
- [ ] Android destination search, routing, turn-by-turn instructions and ETA.
- [ ] ESP forwarding of navigation messages and STM32 dashboard rendering.
- [ ] Evaluate full-screen embedded maps after the initial Windows-map demo.
- [ ] BLE discovery, pairing and optional fallback connectivity.
- [ ] Ride history, extended diagnostics and secure firmware-update design.

Phase 6 is planned, not implemented.

---

## 26. Current verification status

Developer-reported baseline after the UART and DHCP fixes:

| Area                                            | Status                                                       |
| ----------------------------------------------- | ------------------------------------------------------------ |
| ESP32-S3 build and flash                        | Working                                                      |
| STM32H7 ↔ ESP32-S3 PING/PONG                    | Verified in serial logs                                      |
| Wi-Fi AP and phone association                  | Working                                                      |
| DHCP                                            | Reported fixed after increasing socket service stack to 8192 |
| Android v1.0 build                              | Reported successful                                          |
| Android TCP GPS / ACK                           | Reported working                                             |
| Windows UDP mirror                              | Pending; last reported initialization failure errno=109      |
| Standalone ESP + Android + Windows without H7   | Supported by design; full test pending                       |
| H7 dashboard visual correctness                 | Separate work; not fully verified here                       |
| Android background streaming and recovery tests | Pending recorded validation                                  |
| WROOM and Heltec hardware validation            | Pending separate confirmation                                |
| BLE and Phase 6 navigation                      | Planned                                                      |

Other observed issues for follow-up: AP start/stop/start during boot, and 16 MB physical flash reported with an 8 MB image header. Neither is established as a current blocker. Verify actual board and flash configuration before changing them.

This README records the developer's reported milestone and supplied source/build-helper behavior. It does not claim that every target, feature or clean workstation has passed hardware validation. Record the exact Zephyr revision, SDK, board, firmware build and Android APK version for each test.
