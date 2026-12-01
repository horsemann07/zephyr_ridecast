#!/usr/bin/env python3
"""RideCast Zephyr build helper (native Windows/PowerShell).

Layout:
  build.py                  - this script\n    --debug                 - start target-specific Zephyr GDB server
  common/                   - shared RideCast protocol and code
  stm32h7b3_dk_app/         - STM32 host Zephyr application
  esp_app/                  - Heltec ESP32 Zephyr application
  esp32s3/                  - legacy ESP32-S3 DevKitC Zephyr application
  esp_common/               - new shared ESP32 / ESP32-S3 Zephyr application
  zephyr_workspace/
    zephyr/                 - Zephyr Git submodule
    .west/                  - West workspace metadata
    .venv/                  - Python environment created by --setup
  build/
    stm32h7b3_dk_app/<board>/ - STM32 generated build
    esp32s3/<board>/          - legacy ESP32-S3 generated build
    esp_app/<board>/          - Heltec generated build
    esp_common/<board>/       - shared ESP32 / ESP32-S3 generated build
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import venv

ROOT = Path(__file__).resolve().parent
WORKSPACE = ROOT / "zephyr_workspace"
ZEPHYR_DIR = WORKSPACE / "zephyr"
VENV_DIR = WORKSPACE / ".venv"
BUILD_ROOT = ROOT / "build"
DEFAULT_BOARD = "stm32h7b3i_dk"
ESP_BOARD = "heltec_wifi_lora32_v2/esp32/procpu"
ESP32S3_BOARD = "esp32s3_devkitc/esp32s3/procpu"

# New shared application: the same esp_common/ source builds for both targets.
ESP_COMMON_S3_BOARD = "esp32s3_devkitc/esp32s3/procpu"
ESP_WROOM_BOARD = "esp32_devkitc/esp32/procpu"


def venv_python():
    return VENV_DIR / ("Scripts/python.exe" if os.name == "nt" else "bin/python")


def venv_bin():
    return VENV_DIR / ("Scripts" if os.name == "nt" else "bin")


def cmd_env():
    env = os.environ.copy()
    env["VIRTUAL_ENV"] = str(VENV_DIR)
    env["PATH"] = str(venv_bin()) + os.pathsep + env.get("PATH", "")
    env["ZEPHYR_BASE"] = str(ZEPHYR_DIR)
    env.pop("PYTHONHOME", None)
    return env


def run(command, *, env=None):
    print("\n$ " + " ".join(str(part) for part in command), flush=True)
    try:
        subprocess.run(
            [str(part) for part in command],
            cwd=WORKSPACE,
            env=env,
            check=True,
        )
    except FileNotFoundError as exc:
        raise RuntimeError(f"Executable not found: {command[0]}") from exc
    except subprocess.CalledProcessError as exc:
        raise RuntimeError(f"Command failed with exit code {exc.returncode}") from exc


def west_exe():
    path = venv_bin() / ("west.exe" if os.name == "nt" else "west")
    if not path.is_file():
        raise RuntimeError("West missing. Run: python build.py --setup")
    return path


def needs_workspace():
    if not (ZEPHYR_DIR / "west.yml").is_file():
        raise RuntimeError("Zephyr submodule missing under zephyr_workspace/zephyr")
    if not (WORKSPACE / ".west" / "config").is_file():
        raise RuntimeError("West workspace missing. Run: python build.py --setup")
    west_exe()


def setup(fetch_deps=False):
    if not (ZEPHYR_DIR / "west.yml").is_file():
        raise RuntimeError(
            "Initialize Zephyr submodule first: git submodule update --init"
        )
    if not venv_python().is_file():
        print(f"Creating Python environment: {VENV_DIR}")
        venv.EnvBuilder(with_pip=True).create(VENV_DIR)

    env = cmd_env()
    run(
        [
            venv_python(),
            "-m",
            "pip",
            "install",
            "west",
            "pyserial",
            "esptool",
            "-r",
            ZEPHYR_DIR / "scripts" / "requirements.txt",
        ],
        env=env,
    )
    west = west_exe()
    if not (WORKSPACE / ".west" / "config").is_file():
        run([west, "init", "-l", "zephyr"], env=env)
    if fetch_deps:
        run([west, "update"], env=env)
    run([west, "zephyr-export"], env=env)
    print("\nWorkspace ready. Virtual environment activation is optional.")


def activate_shell():
    if not venv_python().is_file():
        raise RuntimeError("Python environment missing. Run --setup first")
    if os.name != "nt":
        print(f"Run: source '{venv_bin() / 'activate'}'")
        return
    activate = str(venv_bin() / "Activate.ps1").replace("'", "''")
    root = str(ROOT).replace("'", "''")
    run(
        [
            "powershell.exe",
            "-NoExit",
            "-ExecutionPolicy",
            "Bypass",
            "-Command",
            f"& '{activate}'; Set-Location -LiteralPath '{root}'",
        ]
    )


def validate_board(board):
    allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-@"
    if not board or any(char not in allowed for char in board):
        raise RuntimeError("Invalid Zephyr board target")


def target_build_dir(app_dir, board):
    """Return an isolated build directory for one application and board."""
    safe_board = board.replace("/", "_").replace("@", "_")
    return BUILD_ROOT / app_dir.name / safe_board


def current_build(state_file):
    if not state_file.is_file():
        return None
    try:
        return json.loads(state_file.read_text(encoding="utf-8"))
    except (ValueError, OSError):
        return None


def build(board, profile, app_dir, pristine=False, configure_only=False, jobs=4):
    needs_workspace()
    validate_board(board)
    if not (app_dir / "CMakeLists.txt").is_file():
        raise RuntimeError(f"Application CMakeLists.txt missing: {app_dir}")

    build_dir = target_build_dir(app_dir, board)
    state_file = build_dir / ".ridecast-profile.json"

    wanted = {"board": board, "profile": profile, "app": app_dir.name}
    # Each application/board has its own CMake cache and generated files.
    # Only a profile change or --pristine requires cleaning this target.
    old = current_build(state_file)
    must_clean = pristine or (
        (build_dir / "CMakeCache.txt").is_file() and old != wanted
    )
    if must_clean:
        print(f"Cleaning this target build directory: {build_dir}")
    else:
        print(f"Using target build directory: {build_dir}")

    # Zephyr uses Kconfig optimization choices, not merely CMAKE_BUILD_TYPE.
    if profile == "debug":
        config = [
            "-DCONFIG_DEBUG=y",
            "-DCONFIG_DEBUG_OPTIMIZATIONS=y",
            "-DCONFIG_ASSERT=y",
            "-DCONFIG_DEBUG_THREAD_INFO=y",
            "-DCONFIG_THREAD_STACK_INFO=y",
        ]

        if app_dir.name in ("esp32s3", "esp_app", "esp_common"):
            config += [
                "-DOPENOCD=C:/tools/openocd-esp32/bin/openocd.exe",
                "-DOPENOCD_DEFAULT_PATH=C:/tools/openocd-esp32/share/openocd/scripts",
            ]
    else:
        config = [
            "-DCONFIG_DEBUG=n",
            "-DCONFIG_SIZE_OPTIMIZATIONS=y",
            "-DCONFIG_ASSERT=n",
        ]

    command = [
        west_exe(),
        "build",
        "-b",
        board,
        "-s",
        app_dir,
        "-d",
        build_dir,
        "-p",
        "always" if must_clean else "auto",
    ]
    if configure_only:
        command.append("--cmake-only")
    else:
        command.append(f"-o=-j{jobs}")
    command += ["--", *config]

    run(command, env=cmd_env())
    build_dir.mkdir(parents=True, exist_ok=True)
    state_file.write_text(json.dumps(wanted, indent=2) + "\n", encoding="utf-8")
    print(f"\n{profile.capitalize()} output: {build_dir / 'zephyr' / 'zephyr.elf'}")


def flash(board, app_dir, flash_port=None):
    needs_workspace()
    build_dir = target_build_dir(app_dir, board)
    state_file = build_dir / ".ridecast-profile.json"
    current = current_build(state_file)
    if current is None or current.get("board") != board or current.get("app") != app_dir.name:
        raise RuntimeError(f"Build target differs from {app_dir.name} ({board}). Build it first.")
    if not (build_dir / "zephyr" / "zephyr.elf").is_file():
        raise RuntimeError(f"No firmware in {build_dir}. Build this target first.")
    command = [west_exe(), "flash", "-d", build_dir]
    if flash_port:
        command += ["--runner", "esp32", "--esp-device", flash_port]
    run(command, env=cmd_env())


def debugserver(board, app_dir, debug_runner=None):
    """Start the Zephyr GDB server for the selected target.

    OpenOCD is used for the STM32 and ESP targets:
      - STM32H7B3I-DK: OpenOCD uses the board's ST-LINK interface.
      - Heltec ESP32: Espressif-patched OpenOCD.
      - Legacy ESP32-S3: Espressif-patched OpenOCD.
      - Shared esp_common ESP32 / ESP32-S3: Espressif-patched OpenOCD.
    """
    needs_workspace()
    build_dir = target_build_dir(app_dir, board)
    state_file = build_dir / ".ridecast-profile.json"
    current = current_build(state_file)

    if current is None or current.get("board") != board or current.get("app") != app_dir.name:
        raise RuntimeError(
            f"Build target differs from {app_dir.name} ({board}). Build it first."
        )
    if current.get("profile") != "debug":
        raise RuntimeError(
            "Debug server requires a DEBUG build. Run the build command first: "
            "python build.py --build (add --esp, --esp32s3, --esp-common, "
            "or --esp-wroom as appropriate)."
        )

    elf = build_dir / "zephyr" / "zephyr.elf"
    if not elf.is_file():
        raise RuntimeError(f"No firmware ELF found: {elf}. Build this target first.")

    # The STM32H7B3I-DK's OpenOCD runner talks to its onboard ST-LINK.
    # ESP32 targets require Espressif's patched OpenOCD.
    runner = debug_runner or "openocd"
    print(f"Starting Zephyr debug server: target={app_dir.name}, runner={runner}")
    command = [
        west_exe(),
        "debugserver",
        "-d",
        build_dir,
        "--runner",
        runner,
    ]
    run(command, env=cmd_env())


def list_ports():
    if not venv_python().is_file():
        raise RuntimeError("Run --setup first")
    code = (
        "from serial.tools import list_ports\n"
        "ports = list(list_ports.comports())\n"
        "for p in ports: print(f'{p.device} | {p.description}')\n"
        "if not ports: print('No serial ports found.')"
    )
    run([venv_python(), "-c", code], env=cmd_env())


def monitor(port, baud):
    if not port:
        print("Supply --port COMx (check using --ports):")
        list_ports()
        return
    print("Serial monitor: exit with Ctrl+]")
    run([venv_python(), "-m", "serial.tools.miniterm", port, str(baud)], env=cmd_env())


def main():
    parser = argparse.ArgumentParser(
        description=(
            "RideCast build helper: STM32 (default), legacy Heltec/ESP32-S3, "
            "or shared esp_common ESP32 / ESP32-S3 firmware"
        ),
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    actions = parser.add_mutually_exclusive_group(required=False)
    actions.add_argument("--setup", action="store_true", help="Set up Python/West")
    actions.add_argument(
        "-a", "--activate", action="store_true", help="Open activated PowerShell"
    )
    actions.add_argument(
        "-b", "--build", action="store_true", help="Build DEBUG firmware"
    )
    actions.add_argument(
        "-r", "--release", action="store_true", help="Build RELEASE firmware"
    )
    actions.add_argument(
        "--configure", action="store_true", help="Configure DEBUG only"
    )
    actions.add_argument(
        "--debug", action="store_true",
        help="Start the Zephyr GDB debug server (OpenOCD/ST-LINK or ESP32)"
    )
    actions.add_argument("-c", "--clean", action="store_true", help="Delete build/")
    actions.add_argument(
        "-f", "--flash", action="store_true", help="Flash existing build/"
    )
    actions.add_argument("-m", "--monitor", action="store_true", help="Serial console")
    actions.add_argument("--ports", action="store_true", help="List Windows COM ports")
    actions.add_argument(
        "--all", action="store_true", help="DEBUG build + flash + optional monitor"
    )

    targets = parser.add_mutually_exclusive_group()
    targets.add_argument("--esp", action="store_true", help="Build legacy Heltec esp_app/")
    targets.add_argument(
        "--esp32s3", action="store_true",
        help="Build legacy ESP32-S3 application from esp32s3/"
    )
    targets.add_argument(
        "--esp-common", action="store_true",
        help=(
            "Build the new shared esp_common/ application for ESP32-S3 "
            "(default board; override with --board)"
        ),
    )
    targets.add_argument(
        "--esp-wroom", action="store_true",
        help="Build the new shared esp_common/ application for classic ESP32-WROOM-32",
    )
    parser.add_argument("--board", help="Override the selected application's board target")
    parser.add_argument("--port", help="Serial monitor COM port, e.g. COM5")
    parser.add_argument("--flash-port", help="ESP flashing COM port, e.g. COM7")
    parser.add_argument(
        "--debug-runner",
        help="Override debug runner (default: openocd; e.g. stlink_gdbserver if supported)",
    )
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate")
    parser.add_argument(
        "--pristine", action="store_true", help="Force clean reconfiguration"
    )
    parser.add_argument(
        "--fetch-deps", action="store_true", help="With --setup: west update"
    )
    parser.add_argument("-j", "--jobs", type=int, default=4, help="Parallel build jobs")

    args = parser.parse_args()
    if args.esp_wroom:
        app_dir, default_board = ROOT / "esp_common", ESP_WROOM_BOARD
    elif args.esp_common:
        app_dir, default_board = ROOT / "esp_common", ESP_COMMON_S3_BOARD
    elif args.esp32s3:
        app_dir, default_board = ROOT / "esp32s3", ESP32S3_BOARD
    elif args.esp:
        app_dir, default_board = ROOT / "esp_app", ESP_BOARD
    else:
        app_dir, default_board = ROOT / "stm32h7b3_dk_app", DEFAULT_BOARD

    board = args.board or default_board
    is_esp_target = args.esp or args.esp32s3 or args.esp_common or args.esp_wroom
    if args.flash_port and not (is_esp_target and (args.flash or args.all)):
        parser.error("--flash-port requires an ESP target and --flash or --all")
    if args.fetch_deps and not args.setup:
        parser.error("--fetch-deps requires --setup")
    if args.jobs < 1 or args.baud < 1:
        parser.error("--jobs and --baud must be positive")

    try:
        if not (args.setup or args.activate or args.clean or args.ports or args.monitor):
            print(
                f"Selected target: app={app_dir.name}, board={board}",
                flush=True,
            )
        if args.setup:
            setup(args.fetch_deps)
        elif args.activate:
            activate_shell()
        elif args.clean:
            if BUILD_ROOT.exists():
                shutil.rmtree(BUILD_ROOT)
                print(f"Removed {BUILD_ROOT}")
            else:
                print("Already clean")
        elif args.ports:
            list_ports()
        elif args.monitor:
            monitor(args.port, args.baud)
        elif args.flash:
            flash(board, app_dir, args.flash_port)
        elif args.debug:
            debugserver(board, app_dir, args.debug_runner)
        elif args.configure:
            build(board, "debug", app_dir, args.pristine, True, args.jobs)
        elif args.all:
            build(board, "debug", app_dir, args.pristine, False, args.jobs)
            flash(board, app_dir, args.flash_port)
            if args.port:
                monitor(args.port, args.baud)
            else:
                print(
                    "Build and flash complete. Use --ports and -m --port COMx to monitor."
                )
        else:
            # No action: build the selected application in debug mode.
            build(board, "release" if args.release else "debug", app_dir,
                  args.pristine, False, args.jobs)
        return 0
    except (RuntimeError, OSError) as exc:
        print(f"\nERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
