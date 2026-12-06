# RideCast v2.0.0-dev — integrated Android companion candidate

Baseline: e987fcc52781441a5b49a38469e7490844549ec8 (uploaded RideCast-v2-Base.zip). The eight UI references and revision-2 REQUIREMENTS.md have been restored from the previously approved design package. The exact six-tab H7 design remains the authority. This is one source package, not a hardware-certified final release.

## What changed

- Android: six-tab navigation, explicit BLE scan/device selection, PIN-based pairing, reconnect within an active RideCast GPS service, phone-picked ten favorites saved in app preferences, transactional H7 sync, optional default-dialer role with InCallService and phone-side call controls, filtered opt-in notifications, media-session playback and seeking, track artwork, battery/charging and clock, Bluetooth audio device presence, two-way H7 display/popup preferences.
- ESP32-S3: Zephyr BLE peripheral, authenticated encryption (L3; display-only pairing PIN printed in serial console), bounded priority receive queues and GATT notifications for H7 commands. Existing UART lock and heartbeat worker retained.
- H7: consumes real companion events, retains six tabs, uses verified favorite transaction and command acknowledgements, real call overlay, playback state and 40x40 RGB565 artwork, priority notification banner, DND and theme synchronization. Normal mode enabled by default; simulation remains selectable at build time.
- The pre-existing OSM/HeiGIT, dual-network, LOC1, NAV1 and RCM1/RCM2 map files are not rewritten. The H7 main loop now locks LVGL during UART processing because incoming companion events can change overlay labels.
- Optional external NOR NVS favorite storage is included but disabled pending flash-partition verification. Bond persistence is also optional pending checking ESP32 flash settings partition. The default firmware performs no new favorite flash writes.

## One-package installation (Windows PowerShell)

Start from your original Git repository with its pinned Zephyr workspace and Android local.properties intact. Commit your working simulator baseline or back it up first. Extract this ZIP at the repository root; it has no outer directory. It does not contain SDKs, generated builds, APKs, local.properties or personal credentials. Do not remove your existing ORS key. The AP development PSK from the uploaded source is unchanged; change it before sharing a device.

```powershell
Expand-Archive -Path "$env:USERPROFILE\Downloads\RideCast-v2.0.0-dev-Integrated.zip" -DestinationPath . -Force
# Build both before flashing if possible.
python build.py --esp32s3 --build --pristine
python build.py --build --pristine
# Adjust ESP32 port to actual port.
python build.py --esp32s3 --flash --flash-port COM7
python build.py --flash
cd android/RideCast-Android
.\gradlew.bat :app:assembleDebug
adb install -r -t .\app\build\outputs\apk\debug\app-debug.apk
```

If a target build fails, keep the first error and full build log. The host-only tests in this package are not a substitute for target builds.

## First real-session test (stationary)

1. Keep `CONFIG_RIDECAST_SIMULATION=n` in `stm32h7b3_dk_app/prj.conf` (already set). Connect the usual UART TX/RX and ground. Boot both boards. Confirm normal H7 navigation with phone connected to Ridcast Wi-Fi, cellular internet still usable, and ESP32 heartbeat.
2. Open Android RideCast Home and start the existing GPS streaming session. Open Settings or Home companion controls, grant Nearby Devices (Android 12+) and tap Scan again. Select the address of your own ESP32-S3. Read the six-digit PIN printed on ESP32 console and enter on the phone. Never accept a PIN from an unknown board. ESP32 console is UART0 at 115200 in this baseline. H7 BLE should turn connected after authenticated CCC subscription and periodic SYS messages.
3. In Android Calls, add up to ten favorites using the system phone-number picker; reorder/remove and Sync. Check H7 shows them. Phone-side commands use the current confirmed favorite revision; a partial or unconfirmed replacement is not actionable. Do not test call commands until default-dialer permissions are set.
4. For notifications/media, enable Android Notification access from RideCast Settings. Enable only selected notification sources in Alerts, and enable message forwarding explicitly. Play audio in an app with a media session. H7 shows title, artist, progress, artwork if available, and available controls. The phone remains responsible for actual audio routing to the helmet; a connected output device is not proof of the active route.
5. Calls: only on a spare/test phone while stationary, request the default phone app role. This is a development dialer, not a validated emergency or primary phone replacement. Test regular incoming/outgoing calls and reject/end, locked-screen notification controls, and restoration of the original dialer. Restore your usual default dialer after testing. Do not place test calls to emergency services. If role or CALL_PHONE permission is unavailable, call commands must fail instead of pretending they worked.
6. Test four notification profiles, theme and User/Debug both directions. Send an alert while viewing Maps, then call while alert is visible. Call wins; banner expires after one second; navigation continues. Test disconnect, reconnect and phone screen locked. Test movement as passenger or with a safe prerecorded route; do not operate screens while riding.

## Optional persistent storage (separate build configuration, not a code patch)

The public upstream STM32H7B3I-DK DTS describes an external 64 MiB NOR controller, but the pinned local Zephyr DTS and actual contents must be checked before reserving space. The optional overlay `stm32h7b3_dk_app/favorites-storage.overlay` shrinks the existing `partition@0` by 64 KiB and defines a dedicated partition at the end. **Do not enable it until you verify that last 64 KiB is unused and backed up, the actual devicetree matches, and the NOR driver and page geometry work.** No internal firmware flash address is guessed. The record is versioned, bounded, CRC-protected and written by a separate worker using NVS; startup loads only valid records, and cached favorites remain non-actionable until the live phone confirms them. Names are currently ASCII-sanitized because the existing H7 font set is limited.

Once verified, add `favorites-storage.conf` via `-DEXTRA_CONF_FILE=<absolute path>` and `favorites-storage.overlay` via `-DEXTRA_DTC_OVERLAY_FILE=<absolute path>` in a pristine west build for `stm32h7b3i_dk`. Keep both files with the normal app overlay. The existing build.py does not expose those CMake extras; use your configured west environment or add the two CMake args there. Verify the generated DTS and memory report before flashing. Test a reboot, interrupted write, replacement and clearing all favorites.

ESP32 bonding: default uses authenticated pairing with runtime bond state. After ESP32 reboot, re-pairing may be required. Optional `esp_common/ble-bond-storage.conf` enables Zephyr settings/NVS and BT_SETTINGS, after confirming the board's dedicated settings partition and backend in the generated DTS. Apply with EXTRA_CONF_FILE and pristine ESP32-S3 build. Verify bond persistence across power cycles. Android Forget removes the saved address, not the OS bond. Disconnect/forget in RideCast, remove OS bond, and press H7 Settings Reset BLE bond while disconnected before pairing another phone. Protect the serial PIN from observers.

## Supported versus incomplete

| Capability | Source status / limitations |
|---|---|
| OSM/HeiGIT maps, GPS, route | Existing paths preserved; regression host tests pass; concurrent movement test pending. |
| BLE discovery, pairing, reconnect | Implemented; actual ESP32-S3 HCI, Wi-Fi coexistence and PIN UX unverified; persistent bonds optional. |
| Contacts | Android picker and preferences; atomic H7 RAM replacement, live revision confirmation; external NOR NVS optional, reboot persistence unverified. |
| Calls | Optional Android default-dialer path and correlated commands; one displayed primary call, no comprehensive multi-call/hold/emergency/locked-screen certification; requires real-phone validation. |
| Alerts | Opt-in WhatsApp, Telegram, SMS, Gmail and missed-call previews, best-effort OTP filter; local history and clear-all. No arbitrary-app filter, quick replies, notification dismissal/read synchronization or guaranteed OTP redaction yet. |
| Music | Title/artist, position/duration, artwork, play/pause/previous/next/seek based on reported actions. No queue, shuffle/repeat or volume controls yet. Artwork is 40x40 RGB565 over low-priority BLE, not Wi-Fi; reattempted periodically. |
| Settings | Display theme, popup policy, popups enabled, debug preference synchronized; phone prefs persistent; H7 standalone prefs not persisted. |
| Battery/clock/audio | Reported phone battery, charging, time and presence of a Bluetooth output device; not proof of active audio route. |
| Vehicle RPM/fuel/gear/turn/ODO | Unavailable in normal mode without vehicle sensor input. Simulation only. |
| iOS | Out of scope. |

## Validation actually performed

Run `python scripts/test_infotainment_host.py` with GCC/Clang and optionally JDK/Kotlin compiler. The following ran successfully in the development environment: normal UI mocked test; simulation UI mocked test; new companion event test (incomplete favorite transaction rejection, revision ACK, call token and submission ACK, DND, artwork CRC/offset rejection, stale state); existing common protocol test (LOC1, RCM1/RCM2, CRC16, streaming CRC32, projection, UART ACK); pure Kotlin wire smoke test (length, sanitization and event encoding). These tests do not compile Android framework APIs or Zephyr drivers or test LCD, BLE, NOR, radio concurrency, media apps or Telecom. The uploaded archive excludes the pinned Zephyr workspace and Android SDK; no full firmware or APK built here. No claim of successful hardware integration. Review and resolve any compile errors and test feature gates before tagging v2.0.0.

## Protocol reference

Existing UART header/CRC16 and 9-byte empty H7 command frame preserved. ESP -> H7: eRcTypeData, 0x46, transport 0x02 (BLE). GATT UUIDs 9b050001/2/3-731a-4e4a-a38b-50c78e12aa01. ATT write with response and authenticated CCC, negotiated MTU >=127, payload max 124 printable ASCII bytes. User strings replace non-ASCII and `|` with `?` and truncate. Only one GATT operation in flight. Commands are not automatically retried after a failure/timeout (avoid duplicate calls). GATT ACK does not mean physical display updated or call connected.

| Message | Format |
|---|---|
| SYS | `SYS|battery(-1 unknown)|HH:mm|charging(0/1)|bt_output_present(0/1)` |
| Favorites | `FBEGIN|revision|count`, `FAV|revision|slot|name|number`, `FEND|revision`. H7 returns 0x69 with sequence=revision only for complete matching transaction. |
| CALL | `CALL|0 idle/1 ringing/2 active-or-dialing|caller|call_token` |
| MEDIA | `MEDIA|playing|title|artist|position_s|duration_s|Android_action_mask|art_revision` |
| Artwork | `ARTBEGIN|rev|crc32_decimal`, `ART|rev|byte_offset|hex`, `ARTEND|rev`; exactly 3200 little-endian RGB565 bytes; commit after CRC. |
| ALERT | `ALERT|priority(0/1)|source|preview` |
| SET | `SET|policy(0..3)|popups|dark|debug` |
| H7 commands | Existing empty UART command frame, new IDs 0x60..0x6a, 0x70..0x79, 0x80..0x89; see common/rc_infotainment.h. ESP GATT TX `CMD|sequence|id`. For call controls, sequence is current call token. |
| ACK | `ACK|sequence|1 submitted/0 rejected` (call/media state is separately reported) |

Ordering: call and command ACK queues before normal events, artwork bounded low priority on Android. Existing map transfers still use Wi-Fi and bounded UART chunks. Worst-case scheduling latency and memory footprint require target measurement. No external cloud/backend added.

References for implementation verification: Zephyr GATT/MTU docs (https://docs.zephyrproject.org/latest/samples/bluetooth/mtu_update/README.html), Android BluetoothGatt (https://developer.android.com/reference/android/bluetooth/BluetoothGatt), Android Telecom InCallService (https://developer.android.com/reference/android/telecom/InCallService), upstream H7 DTS (https://github.com/zephyrproject-rtos/zephyr/blob/main/boards/st/stm32h7b3i_dk/stm32h7b3i_dk.dts). The actual pinned workspace is authoritative for build and flash layout.
