# ESP32 location receiver demo

This Zephyr application receives location samples over Wi-Fi and forwards them to
the existing STM32 host using [the shared RC protocol](../common/rc_protocol.h).
It contains no map renderer. Start with the laptop sender below, then replace the
sender with a phone companion. See the [two day plan](../docs/05_ESP32_DEMO_PLAN.md).

## Hardware and build

The initial target follows [the build helper](../build.py):
`heltec_wifi_lora32_v2/esp32/procpu`. Confirm the physical board before flashing.
Other ESP32 variants need their own board target and UART overlay.

| ESP32 Heltec V2 | STM32H7B3I DK | Purpose |
| --- | --- | --- |
| GPIO17 TX, UART2 | PH14 RX, UART4 | Location and status |
| GPIO22 RX, UART2 | PH13 TX, UART4 | Host commands and heartbeat |
| GND | GND | Common reference |

Use 3.3 V UART signals and USB power for each board. Confirm the connector pins
against the board schematics before wiring. GPIO16 is the Heltec OLED reset and
is deliberately unused. USB UART0 remains the ESP console at 115200 baud.
The inter-board UART is 921600 baud, 8N1, without hardware flow control.

From the repository root, with the existing environment:

```powershell
.\zephyr_workspace\.venv\Scripts\python.exe .\build.py --esp -b
.\zephyr_workspace\.venv\Scripts\python.exe .\build.py --esp -f
.\zephyr_workspace\.venv\Scripts\python.exe .\build.py --ports
.\zephyr_workspace\.venv\Scripts\python.exe .\build.py --esp -m --port COMx
```

To switch to STM32, omit `--esp`. Both applications use the existing shared build
directory; the helper performs a pristine build on target changes. Flash each
application immediately after building it. The helper lets the ESP runner select
the flash port; `--port` currently selects only the serial monitor.

## Run the first data path

1. Build and flash the existing STM32 application. It sends PING every two seconds.
2. Build and flash ESP32 and wire the UART. STM32 should receive PONG and AP status.
3. Join `RideCast-Demo`, WPA2 password `ridecast-demo`, from the laptop. This network
   has no Internet access. These public credentials are for an isolated bench only.
4. Run this synthetic sender from the repository root:

```powershell
.\zephyr_workspace\.venv\Scripts\python.exe .\esp_app\tools\send_location.py --count 30 --step-e7 100
```

The sender prints `OK` acknowledgments, and the current STM32 screen shows a
`LOC1,...` payload under Last Wi-Fi message. **It does not yet move a map marker.**
`OK` means bytes were written to the ESP UART, not that STM32 rendered or acknowledged
them. The example Bengaluru coordinates are synthetic and must be replaced with
coordinates inside a georeferenced map when adding the renderer.

## Demo protocol

One TCP client connects to `192.168.4.1:4242` and sends ASCII lines:

```text
LOC1,129716000,775946000,0,0,500,0\n
```

Here `\n` represents one LF byte. Fields are latitude and longitude in degrees
times 10^7, speed in cm/s, heading in hundredths of a degree, accuracy in cm and
fix age in milliseconds. No spaces, floating point, JSON or API keys are sent.
Maximum line content is 96 bytes. CRLF is also accepted within this bound.

The receiver validates latitude ±90 degrees, longitude ±180 degrees, speed
0–100 m/s, heading 0–359.99 degrees, accuracy 0–1000 m and age 0–3000 ms.
Replies are `OK`, `ERR invalid`, or `ERR rate`, each terminated by LF.
Send at 1 Hz for the demo; the maximum accepted rate is 5 Hz. Invalid or overlong
lines are discarded through the next LF. Partial TCP reads are assembled.

Accepted content becomes an RC `eRcTypeData/eRcMsgSendData` Wi-Fi frame, with the
existing big-endian fields and CRC16. The UART payload contains the line without
LF. This is an explicitly **bench-only LOC1 extension to the current code**, not
the proposed COBS/TLV protocol in Document 04. The shared protocol is unchanged.

After six seconds without host PING, or five seconds without TCP input, ESP closes
the client. A new sender must reconnect. WiFiStop/StopAll immediately block
forwarding and request AP shutdown. WiFiStart/StartAll request AP startup; actual
AP readiness is reported from driver events. Payload-bearing commands, BLE,
Bluetooth Classic, configuration writes and reset are not implemented.

The AP starts automatically for this bench target, and heartbeat establishes only
host liveness. The shared WPA2 password does not implement the product's phone
identity, enrollment or host approval requirements. Production pairing and secure
returning-phone reconnection remain separate milestones.

## Validation

Portable tests exercise coordinate bounds, integer overflow, stale samples,
malformed content, the current frame encoder/decoder and CRC corruption:

```powershell
clang -std=c11 -Wall -Wextra -Werror -Icommon esp_app/tests/test_location.c -o build-location-test.exe
.\build-location-test.exe
```

On hardware, also check split and combined TCP lines, disconnect/reconnect, a
stopped host heartbeat and WiFiStop. Then run a ten minute 1 Hz stream and confirm
no resets or UART drops. Firmware compilation and native tests cannot establish
Wi-Fi association, actual wiring or display behavior.
