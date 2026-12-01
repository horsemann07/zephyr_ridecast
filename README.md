# RideCast Embedded Platform

RideCast is a Zephyr RTOS-based embedded project with an ESP32 networking processor and an STM32H7 display/host processor.

This README is the onboarding guide for a new developer. It explains the repository layout, Windows development environment, Zephyr workspace, Python dependencies, board toolchains, build commands, flashing, debugging, serial monitoring, and the first validation steps.

> **Project baseline:** The existing development logs show Zephyr 4.5.0, Python 3.12.10, CMake 4.4.3, west 1.5.0, and Zephyr SDK 1.0.1. Keep the repository's pinned Zephyr checkout and the working SDK/tool versions together. Do not upgrade the Zephyr submodule or SDK independently without testing all targets.

---

## 1. System overview

RideCast uses the ESP32 for connectivity and the STM32H7 as the primary embedded host/display.

```text
                         Android phone
                         GPS sender app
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

| Component | Responsibility |
|---|---|
| ESP32-S3 / ESP32-WROOM | Wi-Fi access point, DHCP, Android TCP GPS input, LOC1 validation, UART forwarding, Windows UDP mirror |
| STM32H7 | Primary embedded display, UART protocol reception, connection notifications, GPS telemetry and future embedded map |
| Android GPS Sender | Supplies real phone GPS over Wi-Fi/TCP |
| Windows tools | Build/flash tools, serial diagnostics, optional live-map demonstration |

### Important operating behaviour

- STM32H7 remains the primary embedded host and display.
- ESP32 can continue receiving Android GPS when STM32H7 is disconnected.
- A missing H7 heartbeat must not prevent the ESP32 from accepting a valid Android GPS connection.
- Valid Android location messages are acknowledged independently of optional UART/UDP forwarding.
- When H7 is connected, the ESP32 continues sending RideCast status and location frames over UART.
- Windows can independently receive the ESP32 UDP mirror for the desktop demonstration.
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

The main repository contains the RideCast application source:

```text
zephyr_ridecast/
│
├── common/                  Shared RideCast protocol definitions
├── esp_common/              Common ESP32 firmware
├── esp32s3/                 Legacy ESP32-S3 application
├── esp_app/                 Existing ESP32 application
├── stm32h7b3_dk_app/         STM32H7 application
├── build.py                 Main build helper
├── docs/                    Documentation
│
└── zephyr_workspace/
    └── zephyr/              Zephyr RTOS Git submodule
```

`common/` is a regular directory in the main RideCast repository. It is not cloned separately.

The Zephyr source is a Git submodule pinned to a specific commit by the RideCast repository.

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

The following layout is based on the project-root directory listing used for this onboarding guide.

```text
zephyr_ridecast/
│
├── .vscode/
│   └── VS Code workspace/editor settings
│
├── bringup/
│   └── Board bring-up notes, hardware experiments and validation material
│
├── build/
│   └── Generated Zephyr build directories and output files
│
├── common/
│   └── Shared RideCast protocol headers and definitions
│
├── docs/
│   └── Project design notes, protocol documentation and development guides
│
├── esp32s3/
│   └── Legacy ESP32-S3 DevKitC Zephyr application
│
├── esp_app/
│   └── Existing Heltec ESP32 / LoRa32 Zephyr application
│
├── esp_common/
│   └── New shared ESP32 application
│       ├── CMakeLists.txt
│       ├── Kconfig
│       ├── prj.conf
│       ├── src/
│       │   └── main.c
│       └── boards/
│           ├── esp32s3_devkitc_esp32s3_procpu.overlay
│           └── esp32_devkitc_esp32_procpu.overlay
│
├── scripts/
│   └── Project helper and automation scripts
│
├── stm32h7b3_dk_app/
│   └── STM32H7B3I-DK Zephyr host/display application
│
├── zephyr_workspace/
│   ├── zephyr/             Zephyr source Git submodule
│   ├── .west/              West workspace metadata
│   ├── .venv/              Project-managed Python environment
│   └── modules/            West-managed modules (after west update)
│
├── build.py                Main RideCast build/flash/debug helper
├── build (2).py            Backup/duplicate; do not use as the main helper
├── CMakeLists.txt          Repository-root file; applications have their own CMakeLists
├── README.md               This document
└── .gitmodules             Git submodule declarations
```

Some folders may contain additional files as development progresses. Use the actual source files and each application's `CMakeLists.txt`, `prj.conf`, overlay and board configuration as the authority for implementation details.

### Which application should I work on?

| Application | Build selector | Purpose |
|---|---|---|
| `stm32h7b3_dk_app/` | No ESP selector (default) | STM32H7 host and display |
| `esp_app/` | `--esp` | Existing Heltec ESP32 application |
| `esp32s3/` | `--esp32s3` | Legacy ESP32-S3 application |
| `esp_common/` | `--esp-common` | Shared ESP32-S3 application |
| `esp_common/` | `--esp-wroom` | Same shared application for classic ESP32-WROOM DevKitC target |

**Important:** `--esp32s3` and `--esp-common` are not aliases. The first builds the legacy `esp32s3/` folder; the second builds the new shared `esp_common/` folder for ESP32-S3.

### Shared code

`common/` contains definitions that must remain compatible between the ESP and STM32 applications, especially the RideCast UART frame format and message identifiers.

When changing a shared message ID or payload definition:

1. Update the shared header in `common/`.
2. Check the ESP sender/encoder.
3. Check the STM32 receiver/decoder.
4. Check the dashboard/event rendering code.
5. Build both sides before testing the hardware link.

Avoid creating separate, conflicting copies of protocol message IDs in the ESP and STM32 applications.

---

## 3. Development host and required tools

The documented workflow is for **native Windows 10/11 using PowerShell**.

Use native Windows for the USB flashing/debugging workflow. WSL can be useful for other development tasks, but Windows USB device access and flashing can require additional configuration.

### 3.1 Required host tools

| Tool | Purpose | Required for |
|---|---|---|
| Git for Windows | Clone repository and manage Zephyr submodule | All targets |
| Python 3.12.x | Run build helper and create virtual environment | All targets |
| CMake | Generate the build system | All targets |
| Ninja | Execute the generated build | All targets |
| Device Tree Compiler (`dtc`) | Compile Zephyr devicetree | All targets |
| gperf | Zephyr build-time generation | All targets |
| 7-Zip | Extract Zephyr SDK archive | SDK installation |
| Zephyr SDK | Cross-compilers, GDB and host tools | All targets |
| STM32CubeProgrammer | Default STM32H7 flash runner | STM32H7 flashing |
| Espressif OpenOCD | ESP32 JTAG debugging | ESP debug only |
| USB serial driver | Make a USB-UART device appear as a COM port | Depending on board/adapter |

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

### 5.1 Clone the repository

Use the repository URL supplied by the RideCast project maintainer:

```powershell
git clone --recurse-submodules <RIDECAST_REPOSITORY_URL>
cd zephyr_ridecast
```

If the repository was cloned without submodules, initialize them from the project root:

```powershell
git submodule update --init --recursive
```

The build helper expects the Zephyr repository at:

```text
zephyr_workspace\zephyr\
```

Check that the Zephyr manifest exists:

```powershell
Test-Path .\zephyr_workspace\zephyr\west.yml
```

Expected result:

```text
True
```

If it returns `False`, do not continue to `build.py --setup`; first resolve the missing submodule or incorrect folder layout.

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

| Package | Why it is installed |
|---|---|
| `west` | Zephyr workspace, build, flash and debug commands |
| `pyserial` | COM-port discovery and serial monitor |
| `esptool` | ESP32 serial flashing support |
| Zephyr `requirements.txt` packages | Zephyr build and tooling dependencies |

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

Run all `build.py` commands from the **RideCast project root**, where `build.py` is located.

The helper selects an application and board, then uses an isolated output directory for that application/board combination.

### 10.1 Default target: STM32H7

Board:

```text
stm32h7b3i_dk
```

Build debug firmware:

```powershell
python .\build.py --build
```

Build release firmware:

```powershell
python .\build.py --release
```

Build and flash:

```powershell
python .\build.py --all
```

The STM32 build is the default when no ESP target selector is supplied.

### 10.2 Existing Heltec ESP32 application

Application:

```text
esp_app\
```

Board:

```text
heltec_wifi_lora32_v2/esp32/procpu
```

Build:

```powershell
python .\build.py --esp --build
```

Release:

```powershell
python .\build.py --esp --release
```

### 10.3 Legacy ESP32-S3 application

Application:

```text
esp32s3\
```

Board:

```text
esp32s3_devkitc/esp32s3/procpu
```

Build:

```powershell
python .\build.py --esp32s3 --build
```

Release:

```powershell
python .\build.py --esp32s3 --release
```

### 10.4 New shared ESP32 application: ESP32-S3

Application:

```text
esp_common\
```

Board:

```text
esp32s3_devkitc/esp32s3/procpu
```

Build:

```powershell
python .\build.py --esp-common --build
```

Release:

```powershell
python .\build.py --esp-common --release
```

### 10.5 New shared ESP32 application: classic ESP32-WROOM

Application:

```text
esp_common\
```

Board:

```text
esp32_devkitc/esp32/procpu
```

Build:

```powershell
python .\build.py --esp-wroom --build
```

Release:

```powershell
python .\build.py --esp-wroom --release
```

This is the same `esp_common/` source. Only the board target and board-specific overlay differ.

The WROOM target is for a classic ESP32 DevKitC-style board with an ESP32-WROOM module. Confirm the actual module/board before wiring. ESP32-WROVER modules may use GPIO16/GPIO17 for PSRAM, so do not assume the WROOM pin mapping is safe for WROVER.

---

## 11. Build helper command reference

The current helper retains the existing command structure and adds `--esp-common` and `--esp-wroom`.

| Command | Meaning |
|---|---|
| `python build.py --setup` | Create/install the project Python/West environment |
| `python build.py --setup --fetch-deps` | Set up and run `west update` |
| `python build.py --build` | Build DEBUG profile for selected target |
| `python build.py --release` | Build RELEASE profile for selected target |
| `python build.py --configure` | Configure DEBUG build only; do not compile |
| `python build.py --flash` | Flash an existing selected build |
| `python build.py --all` | DEBUG build, then flash |
| `python build.py --debug` | Start the Zephyr GDB debug server for a prior DEBUG build |
| `python build.py --monitor --port COM5` | Open serial monitor |
| `python build.py --ports` | List detected COM ports |
| `python build.py --clean` | Delete the complete `build/` directory |
| `python build.py --pristine --build` | Force clean reconfiguration of the selected target |
| `python build.py --board <board>` | Override the selected target's board |
| `python build.py -j 4` | Use four parallel build jobs |

### Important distinction: `--build` versus `--debug`

- `--build` creates a DEBUG-configuration firmware image.
- `--debug` starts the GDB debug server. It does not compile the application.
- `--debug` requires a previous DEBUG build for the selected application and board.

### Selecting the application

| Selector | Application folder | Default board |
|---|---|---|
| No selector | `stm32h7b3_dk_app/` | `stm32h7b3i_dk` |
| `--esp` | `esp_app/` | `heltec_wifi_lora32_v2/esp32/procpu` |
| `--esp32s3` | `esp32s3/` | `esp32s3_devkitc/esp32s3/procpu` |
| `--esp-common` | `esp_common/` | `esp32s3_devkitc/esp32s3/procpu` |
| `--esp-wroom` | `esp_common/` | `esp32_devkitc/esp32/procpu` |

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
├── esp_app/
│   └── heltec_wifi_lora32_v2_esp32_procpu/
│
├── esp32s3/
│   └── esp32s3_devkitc_esp32s3_procpu/
│
└── esp_common/
    ├── esp32s3_devkitc_esp32s3_procpu/
    └── esp32_devkitc_esp32_procpu/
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

Do not run two builds of the same application/board into the same build directory at the same time.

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

**Zephyr 4.5 ESP flash-runner integration note:** the Zephyr 4.5.0 `esp32` runner declares `--esp-idf-path` as a required runner argument. The current RideCast `build.py` flash helper passes `--runner esp32` and `--esp-device`, but does not currently forward `--esp-idf-path`. Therefore, treat ESP `--flash` / `--all` through this helper as requiring a small helper update if West reports that `--esp-idf-path` is missing. ESP build-only commands are separate and can be validated first. Do not mistake a successful compile for a successful flash.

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

| Device/console | Typical rate |
|---|---:|
| STM32 console | Check the application's UART/console configuration |
| ESP32-S3 native USB Serial/JTAG | USB serial; no UART1 baud setting for the native USB link |
| Classic ESP32 UART0 USB console | Commonly 115200 |
| ESP32 UART1 link to H7 | 921600 |

Do not confuse the ESP32 console port with UART1 connected to STM32H7.

The S3 overlay reserves GPIO19/GPIO20 for native USB Serial/JTAG and uses UART1 GPIO17/GPIO18 for the H7 link.

The classic WROOM overlay uses UART0 for its USB console and UART1 GPIO17/GPIO16 for the H7 link. Check the exact board schematic and module before wiring.

---

## 16. ESP32-to-STM32H7 UART connection

The shared ESP application uses UART1 at 921600 baud.

### ESP32-S3 DevKitC

| ESP32-S3 signal | GPIO |
|---|---:|
| UART1 TX | GPIO17 |
| UART1 RX | GPIO18 |
| GND | GND |

### Classic ESP32-WROOM DevKitC

| ESP32 signal | GPIO |
|---|---:|
| UART1 TX | GPIO17 |
| UART1 RX | GPIO16 |
| GND | GND |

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
6. ESP32 mirrors the raw LOC1 sample to Windows by UDP broadcast on port `4243`.
7. STM32H7 displays connection status and telemetry.
8. Windows can render the location in its browser dashboard.

Example LOC1 message:

```text
LOC1,174373728,783665296,0,0,300,51
```

Fields:

| Field | Meaning |
|---|---|
| Latitude | Degrees × 10,000,000 |
| Longitude | Degrees × 10,000,000 |
| Speed | cm/s |
| Heading | centidegrees |
| Accuracy | cm |
| Age | ms |

### Network defaults in the current shared ESP demo

| Setting | Value |
|---|---|
| ESP access point address | `192.168.4.1` |
| Subnet | `192.168.4.0/24` |
| Android TCP receiver | `192.168.4.1:4242` |
| Windows UDP mirror | Broadcast port `4243` |
| DHCP pool start | `192.168.4.10` |
| DHCP leases | 8 |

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

The Windows dashboard is independent of STM32H7. STM32H7 remains the primary embedded display and future embedded map target.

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

This is a known integration gap between the current RideCast `build.py` flash wrapper and the Zephyr 4.5.0 ESP32 runner. Build-only is unaffected. Update the helper's ESP flash command to forward the required runner argument before relying on `--all` for ESP targets.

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
2. **Preserve the existing build helper interface.** Add new targets without silently changing legacy selectors.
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

## 23. Current verification status

This README documents the supplied RideCast root layout, the current `build.py` target selectors and setup behaviour, the previously shared Zephyr build environment, and the shared ESP application architecture.

It is an onboarding guide, not a claim that every board has already passed a clean build/flash test on every developer's PC.

Before declaring a workstation ready, complete the first-day checklist and save the successful build output for STM32H7, ESP32-S3 and ESP32-WROOM separately.
