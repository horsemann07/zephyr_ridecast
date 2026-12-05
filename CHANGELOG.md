# Changelog — RideCast

**Current baseline: v1.3.3 — OSM + Dual Network Fix**  
**Date:** 6 December 2026  
**Scope:** learning and demonstration prototype.

See [README.md](README.md) for setup and [MILESTONE.md](MILESTONE.md) for validation and future milestones. Entries summarize documented releases, not every Git commit.

## v1.3.3 — OSM + Dual Network Fix (current)

### Fixed

- Explicit cellular acquisition when validated internet is unavailable; up to 12-second wait and request cleanup.
- Route/search and tile HTTP requests use the selected internet network. Vehicle TCP sockets stay bound to ESP32 Wi-Fi; no process-wide binding.
- Android-only changes: `AndroidManifest.xml`, `network/InternetNetwork.kt`, `navigation/v13/RouteProvider.kt`, `navigation/v13/OsmTileCache.kt` (Kotlin paths relative to the app package).

### Verified milestone

- Developer reports stationary navigation working on Android and H7: real street map, destination search, blue route, turn guidance, remaining distance and ETA.
- Dynamic journey, reroute, arrival and lifecycle/recovery validation remain pending. No independent full rebuild was performed for this documentation update.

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
- Historical Google key-entry and local quota behavior no longer describe the current v1.3.3 app.

## v1.2.0 — Geographic map integration

- RCM2 metadata, map refresh, local marker projection and geographic image transport development.

## v1.1.1 — Branding

- Navyantra Tech branding, centered Map tab and phone map preview.

## v1.1 — JPEG map transport

- TCP 4244, chunk/window acknowledgements, CRC32, H7 JPEG receiver and LVGL rendering; Windows test sender.

## v1.0 — GPS companion and communication foundation

- Android GPS, LOC1, TCP ACK/reconnect, foreground service and telemetry.
- Earlier firmware established Wi-Fi AP/DHCP, CRC-protected UART frames, PING/PONG and connection diagnostics.

## Next

- Preserve v1.3.3 as the stationary navigation baseline. Validate motion, rerouting, arrival and recovery; use v1.3.4 only if navigation fixes are released.
- Proposed v1.4.0 BLE, v1.5.0 smart notifications, v1.6.0 phone/media controls, v2.0.0 Android infotainment, v2.1.0 iOS integration.
