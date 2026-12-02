# RideCast Android — v1.0 (Phases 1–5)

A Kotlin / Jetpack Compose companion application for the RideCast ESP32 / ESP32-S3 firmware. Dark automotive interface, real phone GPS, local Wi-Fi TCP transmission, ACK diagnostics, reconnect logic and user-initiated background location streaming.

**Status:** source implementation, not a certified or hardware-validated release. This is a clean replacement project because the original Android Studio source was not supplied. It retains the original application ID and documented LOC1 wire protocol. The approved concept image is included in `docs/`; the running Compose interface implements its layout and colors, but is not pixel-identical. Satellite count, RSSI graphs and sequence IDs from the concept are not invented: the existing protocol has no sequence field, and the current GPS/network modules do not expose satellite count or RSSI. Activity provides real telemetry, logs and counters instead.

## Quick start (Windows / Android Studio)

1. Extract this archive into a new directory (keep the old app as a backup). Open the folder containing `settings.gradle.kts`.
2. Install Android SDK Platform 35 and select JDK 17 as the Gradle JDK in Android Studio. This project pins AGP 8.7.3, Kotlin 2.0.21, Gradle 8.9 and compile/target SDK 35. Minimum Android 8.0 (API 26); a device with Google Play services is required for fused GPS. Internet is needed for first dependency sync.
3. The official Gradle wrapper binary and scripts could not be fetched in the packaging environment. Before opening/syncing, run from the project root in PowerShell:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\tools\bootstrap-wrapper.ps1
   ```
   This downloads the three official Gradle 8.9 wrapper files. Alternatively generate the wrapper using an installed Gradle 8.9 (`gradle wrapper --gradle-version 8.9`). Do not mix an old wrapper distribution setting with this project's AGP version. The wrapper properties file is included.
4. Open the project in Android Studio, let it sync, then run:
   ```powershell
   .\gradlew.bat :app:assembleDebug :app:testDebugUnitTest
   ```
   Debug APK: `app/build/outputs/apk/debug/app-debug.apk`.
5. Connect the Android device with USB debugging enabled, select it in Android Studio and click Run. Alternatively `adb install -r app/build/outputs/apk/debug/app-debug.apk`. If signatures differ from the old app, back up needed data before uninstalling the old app. The package name stays `com.ridecast.gpssender`.
6. Start the ESP32/ESP32-S3 firmware. In RideCast → Connect → Open Wi-Fi settings, join the RideCast AP (keep the connection when Android reports no internet). Go to Home and tap Start RideCast while the app is visible; allow precise location and notifications. Ensure device location is enabled. The app will attempt TCP once a usable local Wi-Fi route is available. Default server is `192.168.4.1:4242`.
7. Wait for a fresh GPS fix (outdoors if necessary) and ACK. Check Activity → Logs for `TX LOC1,...` and `RX OK`. Press Stop streaming on Home or in the notification to stop.

## Folder structure

```text
RideCast-Android/
├── app/
│   ├── build.gradle.kts
│   └── src/
│       ├── main/
│       │   ├── AndroidManifest.xml
│       │   ├── res/                 # icons, Android window theme
│       │   └── java/com/ridecast/gpssender/
│       │       ├── MainActivity.kt  # permissions, Wi-Fi settings, sharing
│       │       ├── model/           # Settings, Fix, RideState, Event
│       │       ├── data/            # StateFlow repository, DataStore
│       │       ├── protocol/        # exact LOC1 encoder / ACK validation
│       │       ├── location/        # fused location manager
│       │       ├── network/         # Wi-Fi route selection, TCP client
│       │       ├── service/         # foreground service, notifications
│       │       ├── viewmodel/       # UI-facing control and state
│       │       └── ui/
│       │           ├── Theme.kt
│       │           ├── RideCastApp.kt
│       │           ├── components/ # speedometer, cards, status pills
│       │           └── screens/    # Home, Connection, Activity, Settings
│       └── test/                   # JUnit LOC1 tests
├── docs/                           # concept, architecture, acceptance, Phase 6
├── tools/                          # wrapper bootstrap, mock server, smoke test
├── gradle/wrapper/gradle-wrapper.properties
├── build.gradle.kts
├── settings.gradle.kts
├── gradle.properties
└── README.md
```

## What each phase implements

| Phase | Implementation |
| --- | --- |
| 1 | Dark Material 3 UI, Compose Canvas speed gauge, four tabs, original-style RideCast vector icon, Android Studio preview |
| 2 | Real fused GPS, integer LOC1 encoder with range checks, Wi-Fi-bound TCP socket and exact OK acknowledgement |
| 3 | System Wi-Fi join UI, local IPv4 route detection, automatic TCP reconnect with capped backoff, manual stop/start |
| 4 | Live fix, speed/course/accuracy, packet/ACK/failure counters, RTT, newest-first logs and Android share sheet |
| 5 | Location foreground service, ongoing notification with stop action, stale-fix rejection, configurable background streaming and DataStore settings |

### Connection behavior

Android owns Wi-Fi association and security. The app opens Android's Wi-Fi panel instead of silently changing Wi-Fi or storing passwords. It selects a Wi-Fi network whose non-default route covers the configured ESP IPv4 address and creates the socket with that network's socket factory (mobile data can remain the default internet connection). If the Wi-Fi route disappears, it waits for Android/user to restore it; if TCP fails, it retries with a 1–15 second backoff when enabled. It cannot guarantee Android will rejoin an AP automatically. If multiple Wi-Fi networks advertise the same subnet, use only the intended AP. The UI shows phone IP separately from the ESP endpoint. Connection/TX/ACK statuses are separate.

### Background behavior

Streaming is explicitly started while the app is visible. On Android 14+, foreground service type `location` and corresponding permissions are declared. No always-on background location permission or boot restart is requested. With background streaming enabled, the foreground service continues when the screen locks or app UI is closed, subject to OS/OEM power policy. If disabled, leaving the activity stops the session (including switching apps); stop/start after settings changes. Notification permission can be denied, in which case the service notification might not be visible in the drawer. Force stop, system kill, user task-manager stop and reboot are not automatically recovered. Battery policy and lock-screen behavior must be tested on the actual phone. No artificial wake lock is held. All settings apply to the next session and cannot be changed during streaming.

### Data and privacy

There are no cloud calls or map tiles. Location is sent over plaintext TCP to the configured local IPv4 address. Use a trusted protected AP; the protocol has no authentication or encryption. Logs may contain GPS coordinates and are bounded to 250 in-memory events; the share action explicitly exports text to a user-selected app. Settings persist; ride history/logs do not persist across process termination. Missing speed/course are displayed as unavailable and sent as 0 because the legacy format has no validity flags. Stale fixes are never transmitted. ACK counts are phone-to-ESP only, not proof of STM32 delivery. No claimed packet-loss percentage.

## LOC1 compatibility

`LOC1,lat_e7,lon_e7,speed_cm_s,heading_cdeg,accuracy_cm,age_ms\n`

Example: `LOC1,174373728,783665296,0,0,300,51` followed by LF. Server responds `OK\n` (CRLF accepted). There is no sequence number or timestamp field. Age uses monotonic Android elapsed time. Limits match the earlier RideCast sender: latitude ±900000000, longitude ±1800000000, speed 0–10000 cm/s, heading 0–35999 cdeg, accuracy 0–100000 cm, age 0–3000 ms. Reject out-of-range fixes instead of sending invalid data. TCP connect timeout 2500 ms; read timeout 2000 ms. On missing/invalid ACK or EOF, close socket before retrying; delivery may be ambiguous if the packet arrived but ACK was lost. No automatic replay of old fixes. More detail: `docs/ARCHITECTURE.md`.

## Test locally without ESP (optional)

Connect phone and PC to the same trusted Wi-Fi, set server IP in app Settings to the PC's Wi-Fi IPv4, port 4242. Start `python tools/mock_esp_server.py` on PC; allow the port in Windows Firewall only on the trusted private network. `--mode eof`, `--mode timeout`, and `--mode bad-ack` exercise failure/retry. Restore ESP IP afterward. Do not expose port 4242 to the internet. See `docs/TEST_PLAN.md` for device acceptance tests.

## Next steps

- Run the full build and JUnit tests in Android Studio (not executed in packaging environment, which has no Android SDK/Gradle dependency access).
- Validate all flows on the actual phone and ESP firmware.
- Use `docs/PHASE_6_TODO.md` for navigation, optional BLE, and future dashboard integration. No Phase 6 code is included.
- The initial demo remains phone → ESP → STM32 status / Windows map; embedded map rendering is outside this package.

Official reference links: https://developer.android.com/develop/background-work/services/fgs/service-types ; https://developer.android.com/develop/ui/compose/setup-compose-dependencies-and-compiler ; https://developer.android.com/build/releases/past-releases/agp-8-7-0-release-notes
