# Changelog — RideCast

**Current milestone: v2.0.0 — Integrated Android Infotainment Demo**  
**Date:** 7 December 2026  
**Scope:** learning and demonstration prototype.

See [README.md](README.md) and [MILESTONE.md](MILESTONE.md). Versions v1.4.0–v1.6.0 below are feature milestones consolidated into v2.0.0, not claims of separately published Git releases. The developer reports the integrated acceptance checks completed and working, with Wi-Fi credential reuse as the last reported defect; its fix is now included in the frozen v2.0.0 source candidate.

## v2.0.0 — Integrated Android Infotainment Demo (current)

- Six-tab Android and H7 interfaces: Home, Maps, Calls, Music, Alerts and Settings/Setup; canonical requirements and eight reference images retained.
- Compact Android live speed, expandable Wi-Fi/BLE setup, network selection, password visibility, connection progress, permissions and readiness indicators; GPS diagnostics and display preferences in Setup.
- Local-only Wi-Fi with user consent, scoped cellular internet acquisition, no persistent cellular request or process-wide binding; separate Wi-Fi/TCP/GPS readiness.
- H7 compact bottom call, pairing PIN and alert overlays, contrasting popup colors, active-call dot, expandable favorites, newest-first alerts, speed/fuel header, 12-hour clock, light/dark themes and circular notification settings.
- Existing OSM/HeiGIT navigation, GPS/map transport, UART heartbeat and automatic favorites synchronization preserved; BLE RX stack 8192 B and LVGL heap 65536 B retained.
- Real data bindings and standalone simulator (disabled by default); optional NOR favorites storage configuration. Host UI, simulation, protocol, Kotlin and manifest checks previously reported passed.
- Developer reports target builds, integrated hardware acceptance, concurrent connectivity and moving-navigation checks completed. No independent rebuild or detailed test logs reviewed for this documentation update.
- Final Android-only fix: securely remember the last successfully connected local Wi-Fi SSID and password using Android Keystore AES-GCM; restore on app launch or Start, retry on connection loss while foreground, and offer Connect saved Wi-Fi, Disconnect and Forget. Android system approval may still be required. Host lifecycle tests and Kotlin syntax checks passed; final APK build and Realme credential/reconnect verification pending.
- Fuel remains unavailable without sensor data; full cross-device notification read/dismiss synchronization and shuffle/repeat are not established as implemented.

## v1.6.0 — Phone and media controls (feature milestone)

- Native dialer retained; supported outgoing, answer, reject and end-call actions, permission-gated caller identification using the complete contact list, and preservation of valid caller numbers.
- Automatic synchronization of up to ten favorites; H7 expandable list.
- Three customizable reject-with-SMS presets, current-call identity checks and permission gating; supported notification quick replies. SMS submission is not delivery confirmation.
- Media session metadata, artwork, play/pause, previous/next and volume commands/readback; Bluetooth audio device reporting. Audio stays between phone and headset.

## v1.5.0 — Smart notifications (feature milestone)

- Opt-in Android notification access, user-selectable applications, privacy filtering, notification history, unread count and clear controls.
- Incoming call names/numbers, priority events and compact notification banners; ringing-only call overlay and active-call indicator.
- Notification modes: Calls + Alerts, Calls only, Alerts only and Do Not Disturb; popup preferences and debug controls.

## v1.4.0 — BLE connectivity (feature milestone)

- Authenticated Android BLE client and ESP32 GATT bridge, device scan/selection, pairing PIN on H7, phone battery and connection status.
- Persistent bonds using Zephyr settings/NVS, authenticated subscription checks, stale GATT cleanup and bounded reconnects; disconnect and forget controls (system unpairing via Android settings).
- Prioritized BLE status and alert forwarding alongside Wi-Fi GPS/maps and UART heartbeat.

## v1.3.3 — OSM + Dual Network Fix (navigation baseline)

### Fixed

- Explicit cellular acquisition when validated internet is unavailable; up to 12-second wait and request cleanup.
- Route/search and tile HTTP requests use the selected internet network. Vehicle TCP sockets stay bound to ESP32 Wi-Fi; no process-wide binding.
- Android-only changes: `AndroidManifest.xml`, `network/InternetNetwork.kt`, `navigation/v13/RouteProvider.kt`, `navigation/v13/OsmTileCache.kt` (Kotlin paths relative to the app package).

### Verified milestone

- Developer reports stationary navigation working on Android and H7: real street map, destination search, blue route, turn guidance, remaining distance and ETA.
- These were pending at the v1.3.3 checkpoint; the developer subsequently reported integrated acceptance complete. No independent full rebuild was performed for this documentation update.

## v1.3.2 — OSM Demo

- Replaced Google Maps SDK, Google search/routing/static-image calls and Google Play Services location dependency with native Android GPS, OSM raster tiles and HeiGIT search/directions.
- Android composes map and route JPEG with RCM2 bounds, tile cache and attribution; existing firmware contracts retained.
- No paid fallback. Local monthly allowance 1,000 per search/routing/network-tile service; shared cutoff at 950 attempts and HTTP 429 lockout.

## v1.3.1 — Google navigation (superseded)

- Added Google Geocoding, Routes and Static Maps integration; removed manual provider URLs; shared 95% usage cutoff.
- Superseded because of account activation/payment requirements for the demo.

## v1.3.0 — Navigation integration

- Destination search, route preview, start/stop, progress, rerouting and arrival detection.
- NAV1 over TCP 4242 and UART ID 0x45; preserved LOC1, RCM1/RCM2, map ACKs and heartbeat.
- H7 maneuver arrow, turn distance, ETA and remaining distance; User/Debug mode.
- TJpgDec include path and LVGL flag API compatibility corrections during development.

## v1.2.5 — H7 light UI and transport fixes

- Light H7 map dashboard, compact speed/bearing/coordinates/accuracy bar and native RGB565 decode path.
- Shared GPS validation, TCP listener recovery, bounded ACK writes, streaming CRC32 and map failure handling; legacy wire compatibility retained.

## v1.2.4 — SDK snapshot demo (historical)

- Simplified Android map controls and SDK snapshot pipeline using existing RCM1 transfer; Static Maps controls hidden for that demo.
- Superseded by the v1.3.2 OSM migration; not the current map provider.

## v1.2.3 / v1.2.1 — Android map lifecycle fixes

- Separate SDK/Static Maps usage, snapshot and JPEG tests, build-time key configuration, tab lifecycle and stop-streaming fixes.
- Historical Google key-entry and local quota behavior no longer describe the current app.

## v1.2.0 — Geographic map integration

- RCM2 metadata, map refresh, local marker projection and geographic image transport development.

## v1.1.1 — Branding

- Navyantra Tech branding, centered Map tab and phone map preview.

## v1.1 — JPEG map transport

- TCP 4244, chunk/window acknowledgements, CRC32, H7 JPEG receiver and LVGL rendering; Windows test sender.

## v1.0 — GPS companion and communication foundation

- Android GPS, LOC1, TCP ACK/reconnect, foreground service and telemetry.
- Earlier firmware established Wi-Fi AP/DHCP, CRC-protected UART frames, PING/PONG and connection diagnostics.

## Release freeze

- The Wi-Fi credential fix is merged into v2.0.0; no separate v2.0.1 release or tag is planned.
- Build and install the final Android APK and verify saved Wi-Fi reconnection and SIM internet before moving the existing v2.0.0 tag.
- Freeze further development after this acceptance; resume only when required. iOS integration remains deferred, not an active next milestone.
