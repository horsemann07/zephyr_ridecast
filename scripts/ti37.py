#!/usr/bin/env python3
"""Build, flash and serial-monitor STM32H7B3I-DK using TI Zephyr 3.7.

Place this file either at zephyr_ridecast/ti37.py or at
zephyr_ridecast/zephyr_ti37_workspace/ti37.py.

Examples (PowerShell, all commands are single lines):
    python .\ti37.py                            # Interactive test/action menu
    python .\ti37.py -t 3 -b -f -m -p COM7       # LVGL build -> flash -> monitor
    python .\ti37.py -t 2 -b -f                 # LCD build -> flash
    python .\ti37.py -t all -b                  # Build all five board tests
    python .\ti37.py -t 4 -f -m -p COM7         # Flash prebuilt touch sample
    python .\ti37.py -l                        # List tests

Test numbers:
    0 = Hello World / serial console
    1 = LED blink (Zephyr 3.7 sample)
    2 = LCD display
    3 = LVGL display
    4 = Touch draw events
    5 = CC3351 RideCast demo (when bringup/cc3351_ti37 exists)
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

BOARD = "stm32h7b3i_dk"
SDK_DEFAULT = Path.home() / "zephyr-sdk-0.16.8"
CUBE_DEFAULT = Path(r"C:\ST\STM32CubeProgrammer\bin")

# Keep each test's build artifacts in a separate, SHORT Windows path.
# Source paths are relative to the active TI Zephyr 3.7 workspace, except test 5.
TESTS = {
    "0": ("Hello World / serial", "zephyr/samples/hello_world", "hello"),
    "1": ("LED blink", "zephyr/samples/basic/blinky", "blinky"),
    "2": ("LCD display", "zephyr/samples/drivers/display", "lcd"),
    "3": ("LVGL display", "zephyr/samples/subsys/display/lvgl", "lvgl"),
    "4": ("Touch draw events", "zephyr/samples/subsys/input/draw_touch_events", "touch"),
    "5": ("CC3351 RideCast demo", "bringup/cc3351_ti37", "cc3351"),
}


def find_workspace() -> tuple[Path, Path]:
    here = Path(__file__).resolve().parent
    if (here / ".west").is_dir() and (here / "zephyr").is_dir():
        return here, here.parent
    workspace = here / "zephyr_ti37_workspace"
    if (workspace / ".west").is_dir() and (workspace / "zephyr").is_dir():
        return workspace, here
    raise RuntimeError(
        "TI 3.7 West workspace was not found. Put ti37.py in "
        "zephyr_ridecast/ or zephyr_ridecast/zephyr_ti37_workspace/. "
        "The TI workspace must contain .west/ and zephyr/."
    )


def show_tests(workspace: Path | None, root: Path | None) -> None:
    print("\nSTM32H7B3I-DK — TI Zephyr 3.7 tests")
    for key, (label, relative, _) in TESTS.items():
        if workspace and root:
            base = root if key == "5" else workspace
            suffix = " [ready]" if (base / relative / "CMakeLists.txt").is_file() else " [not found]"
        else:
            suffix = ""
        print(f"  {key}. {label}{suffix}")
    print("  a. Build all 0–4 (build-only)\n")


def choose_tests(raw: str, parser: argparse.ArgumentParser) -> list[str]:
    raw = raw.strip().lower()
    if raw in ("a", "all"):
        return [str(i) for i in range(5)]
    values = [part.strip() for part in raw.replace(" ", ",").split(",") if part.strip()]
    if not values or any(item not in TESTS for item in values):
        parser.error("Choose test 0, 1, 2, 3, 4, or 5; use 'all' for build-only 0–4.")
    return list(dict.fromkeys(values))


def choose_actions(args: argparse.Namespace, parser: argparse.ArgumentParser) -> None:
    if args.build or args.flash or args.monitor:
        return
    if not sys.stdin.isatty():
        parser.error("Select -b, -f, or -m (or launch interactively).")
    raw = input("Action [b=build, bf=build+flash, bfm=all, f=flash, fm=flash+monitor, m=monitor] (default bf): ").strip().lower() or "bf"
    raw = "".join(raw.split())
    if raw not in ("b", "bf", "bfm", "f", "fm", "m"):
        parser.error("Invalid action. Choose b, bf, bfm, f, fm or m.")
    args.build = "b" in raw
    args.flash = "f" in raw
    args.monitor = "m" in raw


def app_for_test(key: str, workspace: Path, root: Path) -> Path:
    _, relative, _ = TESTS[key]
    return (root if key == "5" else workspace) / relative


def run_west(cmd: list[str], env: dict[str, str], workspace: Path) -> None:
    west = shutil.which("west", path=env.get("PATH"))
    if not west:
        raise RuntimeError("West not found on PATH. Install/activate the Python environment containing west.")
    command = [west, *cmd]
    print("\n> " + subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, cwd=workspace, env=env, check=True)


def list_ports() -> list[str]:
    try:
        from serial.tools import list_ports as port_tools
    except ImportError as exc:
        raise RuntimeError("Monitor needs PySerial. Install with: python -m pip install pyserial") from exc
    ports = list(port_tools.comports())
    if ports:
        print("\nAvailable serial ports:")
        for entry in ports:
            print(f"  {entry.device}: {entry.description}")
    else:
        print("\nNo serial ports detected. Check ST-LINK USB / Device Manager.")
    return [p.device for p in ports]


def serial_monitor(port: str, baud: int) -> None:
    try:
        import serial
    except ImportError as exc:
        raise RuntimeError("Monitor needs PySerial. Install with: python -m pip install pyserial") from exc
    print(f"\nMonitoring {port} at {baud} baud; Ctrl+C exits. Reset STM32 to show boot output.\n", flush=True)
    try:
        with serial.Serial(port=port, baudrate=baud, timeout=0.2) as ser:
            while True:
                data = ser.read(ser.in_waiting or 1)
                if data:
                    sys.stdout.buffer.write(data)
                    sys.stdout.buffer.flush()
    except KeyboardInterrupt:
        print("\nSerial monitor stopped.")
    except serial.SerialException as exc:
        raise RuntimeError(f"Cannot open {port}: {exc}. Close PuTTY/other monitors first.") from exc


def main() -> int:
    parser = argparse.ArgumentParser(description="TI Zephyr 3.7 STM32 test selector: build / flash / monitor")
    parser.add_argument("-t", "--test", help="Test number 0–5, multiple numbers (0,2,3), or 'all' (0–4 build-only)")
    parser.add_argument("-l", "--list", action="store_true", help="List built-in tests and available sample paths")
    parser.add_argument("-b", "--build", action="store_true", help="Build selected test")
    parser.add_argument("-f", "--flash", action="store_true", help="Flash using West / STM32CubeProgrammer")
    parser.add_argument("-m", "--monitor", action="store_true", help="Open UART serial monitor")
    parser.add_argument("-p", "--port", help="Serial COM port, e.g. COM7")
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate (default: 115200)")
    parser.add_argument("--board", default=BOARD, help=f"Board target (default: {BOARD})")
    parser.add_argument("--pristine", action="store_true", help="Clean selected build directory before rebuilding")
    parser.add_argument("--sdk-dir", type=Path, default=SDK_DEFAULT, help="Zephyr SDK 0.16.8 directory")
    parser.add_argument("--cube-bin", type=Path, default=CUBE_DEFAULT, help="STM32CubeProgrammer bin folder")
    parser.add_argument("--build-dir", type=Path, help="Override build directory (single test only)")
    parser.add_argument("--app", type=Path, help="Custom app directory (relative to RideCast root)")
    parser.add_argument("--ports", action="store_true", help="List serial COM ports and exit")
    args = parser.parse_args()

    if args.ports:
        list_ports()
        return 0

    workspace, root = find_workspace()

    if args.list:
        show_tests(workspace, root)
        return 0

    if args.app and args.test:
        parser.error("Use --app or --test, not both.")

    if args.app:
        selected = ["custom"]
    elif args.test is not None:
        selected = choose_tests(args.test, parser)
    elif sys.stdin.isatty():
        show_tests(workspace, root)
        selected = choose_tests(input("Select test number [0–5 or a]: "), parser)
    else:
        parser.error("Choose -t 0 (or another test) when running non-interactively.")

    if len(selected) > 1 and not (args.build or args.flash or args.monitor):
        args.build = True  # Selecting all from the menu defaults to build-only.
    choose_actions(args, parser)
    if len(selected) > 1 and (args.flash or args.monitor):
        parser.error("Multiple tests are BUILD-ONLY; select one test for -f/-m (the STM32 holds one firmware image at a time).")
    if len(selected) > 1 and args.build_dir:
        parser.error("--build-dir can only be used with one test.")
    if args.pristine and not args.build:
        parser.error("--pristine requires -b.")
    if args.monitor and args.baud <= 0:
        parser.error("--baud must be positive.")

    sdk = args.sdk_dir.expanduser().resolve()
    if (args.build or args.flash) and not (sdk / "cmake" / "Zephyr-sdkConfig.cmake").is_file():
        raise RuntimeError(f"Zephyr SDK not found: {sdk}. Expected the 0.16.8 SDK. Use --sdk-dir if installed elsewhere.")

    env = os.environ.copy()
    env.pop("ZEPHYR_BASE", None)  # Prevent accidental selection of RideCast's Zephyr 4.5.
    env["ZEPHYR_TOOLCHAIN_VARIANT"] = "zephyr"
    env["ZEPHYR_SDK_INSTALL_DIR"] = str(sdk)
    cube_bin = args.cube_bin.expanduser().resolve()
    if cube_bin.is_dir():
        env["PATH"] = str(cube_bin) + os.pathsep + env.get("PATH", "")
    elif args.flash and not shutil.which("STM32_Programmer_CLI", path=env.get("PATH")):
        print(f"WARNING: STM32CubeProgrammer was not found at {cube_bin}; flashing may fail.")

    for key in selected:
        if key == "custom":
            app = args.app.expanduser()
            app = app if app.is_absolute() else root / app
            suffix = "custom"
            name = "Custom application"
        else:
            app = app_for_test(key, workspace, root)
            name, _, suffix = TESTS[key]
        app = app.resolve()
        build_dir = (args.build_dir.expanduser().resolve() if args.build_dir else Path.home() / f"zbti37_{suffix}")

        if args.build and not (app / "CMakeLists.txt").is_file():
            raise RuntimeError(f"{name} sample not found in TI Zephyr 3.7: {app}. Run -l to see available tests.")
        if args.flash and not args.build and not (build_dir / "CMakeCache.txt").is_file():
            raise RuntimeError(f"No existing build for {name} at {build_dir}. Build it first with -b.")

        # The original bringup/ CMakeLists.txt is for the separate Zephyr 4.5 tree.
        # Alert if someone explicitly passes it as a custom application.
        if args.build and (app / "CMakeLists.txt").is_file():
            if "zephyr_workspace/zephyr" in (app / "CMakeLists.txt").read_text(encoding="utf-8", errors="replace"):
                raise RuntimeError(f"{app} hardcodes the Zephyr 4.5 workspace. Use a TI 3.7-specific application instead.")

        print(f"\n--- [{key}] {name} ---", flush=True)
        print(f"Workspace: {workspace}\nApp:       {app}\nBoard:     {args.board}\nSDK:       {sdk}\nBuild dir: {build_dir}", flush=True)
        if args.build:
            run_west(["build", "-p", "always" if args.pristine else "auto", "-b", args.board, "-s", str(app), "-d", str(build_dir)], env, workspace)
        if args.flash:
            cube_cli = args.cube_bin.expanduser().resolve() / "STM32_Programmer_CLI.exe"

            if not cube_cli.is_file():
                raise RuntimeError(f"STM32CubeProgrammer CLI not found: {cube_cli}")

            run_west(
                ["flash", "-d", str(build_dir), "--", "--cli", str(cube_cli)],
                env,
                workspace,
            )

    if args.monitor:
        port = args.port
        if not port:
            if not sys.stdin.isatty():
                parser.error("-m needs -p COMx in non-interactive mode.")
            list_ports()
            port = input("COM port to monitor (example COM7): ").strip()
            if not port:
                parser.error("No COM port entered.")
        serial_monitor(port, args.baud)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"\nERROR: {exc}", file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        print("\nCancelled.", file=sys.stderr)
        sys.exit(130)
