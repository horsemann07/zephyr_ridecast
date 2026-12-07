# RideCast — Development Milestones

**Navyantra Tech | Embedded Vehicle Navigation Demo**

| Item | Status |
|---|---|
| Current version | **v2.0.0 — Integrated Android Infotainment Demo** |
| Milestone | Integrated Android infotainment accepted; navigation baseline preserved |
| Milestone date | 7 December 2026 |
| Project scope | Learning, development and demonstration |
| Hardware | Android phone, ESP32-S3 DevKitC, STM32H7B3I-DK (480 × 272 LCD) |
| Map / routing | OpenStreetMap (OSM) / openrouteservice (HeiGIT) |
| Next milestone | None scheduled; freeze after final Wi-Fi fix acceptance |

> The phone and STM32H7 have displayed a real street map, blue route, next-turn guidance, remaining distance and estimated journey time. The developer reports the demo is working. The developer now reports moving-navigation and integrated acceptance checks completed. This remains a demonstration prototype, not a certified vehicle system.

## Current checkpoint — v2.0.0

The developer reports all integrated acceptance checks from the previous checkpoint completed and working, including target builds, BLE reconnection, caller identification, SMS, volume, UI, concurrent connectivity and moving navigation. The sole reported outstanding defect was repeated Wi-Fi password entry. Its Android-only fix is included in the final v2.0.0 source candidate; device validation of this last change is pending. This is developer-reported functional acceptance, not independent certification or a production road-safety assessment.

| Feature milestone | Outcome |
|---|---|
| v1.4.0 | BLE pairing, persistent bonds, reconnection and status working |
| v1.5.0 | Notifications, caller display and priority popups working |
| v1.6.0 | Favorites, phone actions, SMS presets and media controls working |
| v2.0.0 | Integrated Android infotainment and final UI accepted |

Feature milestones are retrospective groupings, not separately verified Git tags. See [CHANGELOG.md](CHANGELOG.md) for detailed changes.

### Final v2.0.0 refinement — Wi-Fi credential persistence

- [x] Persist the last successful local Wi-Fi SSID and password using Android Keystore-backed AES-GCM encryption; no plaintext preference storage.
- [x] Restore saved credentials on app launch/Start, with a bounded reconnect attempt after connection loss while the app is foreground; Android consent requirements remain.
- [x] Respect manual disconnect, allow explicit saved-network reconnect, change credentials and forget saved Wi-Fi.
- [x] Preserve the existing local-only Wi-Fi and SIM internet routing implementation, BLE, navigation, service and firmware contracts. Host lifecycle checks and Kotlin syntax checks passed.
- [ ] Install final APK and verify reconnect after app restart, phone reboot, ESP32 restart and manual disconnect; verify SIM internet and navigation remain functional.
- [ ] Amend the existing v2.0.0 commit and recreate only the v2.0.0 tag after acceptance. No separate v2.0.1 release.

Development is frozen after this final validation; further features, including iOS, are deferred until required.

Fuel remains a placeholder until sensor input is available. Full notification read/dismiss synchronization and shuffle/repeat are not established as implemented. Platform permissions still apply.

## 1. Project objective

Build an integrated Android infotainment and navigation display for a two-wheeler demonstration. The Android phone handles destination search, route calculation, GPS and map generation. ESP32 bridges local Wi-Fi traffic to the STM32H7, which renders the map and guidance using Zephyr and LVGL. User mode stays clean; Debug mode exposes development diagnostics.

No commercial-product development, self-hosted routing server or paid Google Maps dependency is required for this milestone.

## 2. Version history and changes

| Version / phase | Main changes | Milestone outcome |
|---|---|---|
| Initial firmware | Zephyr applications, ESP32-to-H7 UART, CRC-protected frames, PING/PONG, Wi-Fi AP and DHCP, connection status and logs | Communication foundation |
| v1.0 | Android GPS sender, LOC1 encoding, TCP ACK, reconnect logic, foreground location service and telemetry | Real phone GPS delivered to embedded system |
| v1.1 | Dedicated JPEG map channel, chunk/window ACK, CRC32, H7 JPEG receiver and LVGL rendering; Windows test image sender | Static map rendering established |
| v1.1.1 | Navyantra Tech branding, centered Map tab and Android map preview | Branded companion app |
| v1.2.x | Geographic RCM2 metadata, local GPS marker projection, map refresh/stop behavior, H7 image decoder and light-mode UI iterations | Geographic map pipeline and improved UI |
| v1.2.5 | Shared ESP/common GPS validation, TCP listener recovery, bounded ACK writes, streaming CRC32, map failure handling; H7 light-map UI retained | More robust transport, no legacy wire-format break |
| v1.3.0 | Destination search, route preview, Start/Stop, route progress, rerouting, arrival detection, NAV1, H7 turn guidance and User/Debug mode | Navigation implementation across all four folders |
| v1.3.1 | Google Geocoding, Routes and Static Maps integration; removed manual provider URLs; shared 95% usage lockout | Temporary Google-based demo path; superseded due to account activation/payment requirement |
| v1.3.2 | Replaced Google map/routing/location dependencies with OSM raster tiles, HeiGIT search/directions and native Android GPS; tile cache, attribution, route rendering, 1,000/month local allowance per service | No paid Google fallback; Android-only provider migration |
| **v1.3.3** | Explicit cellular network acquisition when validated internet is unavailable; per-network HTTP connections and cleanup; Wi-Fi-bound ESP sockets retained | **Working stationary end-to-end OSM navigation demo confirmed on phone and H7** |

The earlier rows summarize the documented development history; they are not a reconstruction of every Git commit or a claim that every feature was independently hardware-tested at its introduction.

### v1.3.0 — Integration details

- Added `NAV1` navigation messages on the existing GPS TCP channel; UART navigation message ID `0x45`.
- Preserved `LOC1`, `RCM1`, `RCM2`, map ACKs and PING/PONG.
- Added active/preview/rerouting/arrived/unavailable navigation states.
- Added next-turn arrow, distance to maneuver, remaining distance and estimated time on H7.
- User mode hides developer log rail and diagnostic popups; Debug mode provides access to logs and navigation diagnostics.
- Resolved earlier installer source-anchor incompatibility using the actual uploaded four-folder source and a hash-guarded installer.
- H7 build also required a TJpgDec include-path correction and LVGL flag API compatibility cleanup during development.

### v1.3.2 — OpenStreetMap migration

- Removed Google Maps SDK, Google routing/geocoding/static-image calls and Google Play Services location dependency. Standard AndroidX/build repositories remain.
- Uses `https://api.heigit.org/pelias/v1/search` for destination search and `https://api.heigit.org/openrouteservice/v2/directions/driving-car/geojson` for directions.
- Uses OSM raster tiles for the current viewport; caches tiles and includes OSM/HeiGIT attribution.
- Composes the blue route and street-map image on Android, transforms geographic bounds for RCM2, compresses to JPEG and sends to H7.
- Retains existing application ID, local API-key provisioning, User/Debug mode and firmware communication contracts.
- No user-facing provider setup screen, paid fallback or new firmware dependency.

### v1.3.3 — Dual network fix (historical baseline)

| Changed Android file | Purpose |
|---|---|
| `app/src/main/AndroidManifest.xml` | Network access permission update |
| `network/InternetNetwork.kt` | Select validated internet or request cellular, wait up to 12 s, release request on completion/failure/cancellation |
| `navigation/v13/RouteProvider.kt` | Route and search requests use the selected internet network |
| `navigation/v13/OsmTileCache.kt` | Tile downloads use the same internet network helper |

Kotlin paths above are relative to `app/src/main/java/com/ridecast/gpssender/`. No process-wide network binding. `common/`, `esp_common/` and `stm32h7b3_dk_app/` remain on the v1.3 navigation firmware contract.

## 3. Navigation baseline architecture (v1.3.3)

```mermaid
flowchart TD
    OSM[OpenStreetMap tiles] --> APP[RideCast Android v1.3.3]
    ORS[HeiGIT search and directions] --> APP
    GPS[Native Android GPS] --> APP
    APP -->|Wi-Fi TCP 4242: LOC1 + NAV1| ESP[ESP32-S3]
    APP -->|Wi-Fi TCP 4244: RCM2 JPEG| ESP
    ESP -->|UART 921600 baud| H7[STM32H7: LVGL map and guidance]
    H7 -->|Map ACK / heartbeat| ESP
```

Phone internet uses the validated internet network, with active cellular fallback when required. Vehicle connections remain on the ESP32 Wi-Fi network.

| Interface | Current configuration |
|---|---|
| ESP AP | `Ridcast`, `192.168.4.1` |
| GPS / navigation | TCP `4242`, LOC1 and NAV1 |
| Optional Windows telemetry mirror | UDP `4243` (not required by current demo) |
| Map channel | TCP `4244`, RCM1/RCM2 |
| UART | 921600 baud, CRC16, heartbeat; ESP32-S3 UART1 TX GPIO17 / RX GPIO18 |
| Map format | 480 × 272 JPEG, maximum 48 KiB; RCM2 adds geographical bounds |
| Map transfer | 112-byte chunks, 16-chunk ACK windows, CRC32 |
| H7 rendering | Existing JPEG decoder/RGB565, LVGL, local location marker and guidance overlay |

## 4. API usage protection

| Service | Local monthly allowance | 95% cutoff |
|---|---:|---:|
| Destination search | 1,000 | 950 |
| Route calculation, including reroutes | 1,000 | 950 |
| Actual network tile attempts | 1,000 | 950 |

- When any service reaches 950 attempts, the shared guard blocks new online provider requests. Failed attempts and conditional tile revalidation count. Cached tiles do not consume new network quota.
- HTTP 429 triggers provider lockout. Local counters persist across normal restarts and reset on the India-time calendar month. Clearing app data/reinstalling may reset counters; other clients are not counted.
- The observed HeiGIT account shows Directions 2,000 and Geocoding 3,000 available daily; the demo deliberately retains the smaller local monthly limits. OSM tiles are a separate best-effort service, not part of the HeiGIT quota.
- No paid fallback. Keep the free demo key private; do not commit `local.properties`, share a keyed APK or enable a paid service for this demo.

## 5. Milestone checklist — as of v1.3.3

### Confirmed on actual hardware / reported by developer

- [x] ESP32 AP and Android vehicle connection established.
- [x] Android GPS data delivered to H7, including latitude, longitude, speed and accuracy.
- [x] Native GPS and internet-backed search/routing working during the demo.
- [x] OpenStreetMap street-map image rendered on Android and STM32H7.
- [x] Destination search and route calculation demonstrated.
- [x] Blue navigation route visible on both screens.
- [x] Navigation session active; next-turn instruction and remaining distance/ETA visible.
- [x] Android-to-ESP32-to-H7 map and guidance transfer demonstrated end to end.
- [x] Clean User mode shown on both screens.

### Implemented / source and packaging tests completed

These items are not equivalent to full device validation.

- [x] CRC16/CRC32, LOC1, RCM1/RCM2 and NAV1 native protocol regression tests reported passed.
- [x] Route-progress, maneuver mapping, map coordinate projection and quota boundary smoke tests reported passed.
- [x] Shared 949/950 quota cutoff and cross-service lockout tested with mock preferences.
- [x] Android Google runtime dependency removal and OSM attribution/cache implementation.
- [x] User/Debug mode controls and diagnostics implemented.
- [x] Automatic movement-based map refresh, rerouting and arrival detection implemented.
- [x] Cellular fallback and request cleanup tested against mock Android networking interfaces.
- [x] Backup/replacement installer and ZIP integrity checks reported passed for corresponding releases.

### Dynamic navigation validation — developer-reported complete

- [x] Simulate or travel a short route; confirm marker movement matches actual location.
- [x] Confirm map recenters and new street imagery arrives as the vehicle moves beyond the current viewport.
- [x] Confirm next-turn distance decreases and maneuver advances at the correct junction.
- [x] Verify remaining distance and ETA update throughout the journey.
- [x] Intentionally deviate from route in a simulator or supervised test; verify rerouting and new blue path on both screens.
- [x] Reach destination; verify arrival indication and route completion.
- [x] Stop/clear route; verify guidance and map-transfer session stop correctly.
- [x] Verify screen lock, app switching and background behavior on the Realme phone.
- [x] Test GPS loss, SIM data loss, ESP Wi-Fi disconnect, UART interruption and recovery.
- [x] Test repeated transfers, stale-image handling, corrupted JPEG rejection and heartbeat under load.
- [x] Verify actual on-device usage counter persistence and lockout behavior without exhausting a provider quota.
- [x] Confirm attribution remains readable on the H7 display; check UI layout and Debug mode on hardware.
- [ ] Record reproducible build/flash logs, exact local Git commit and board/software versions.
- [ ] Perform a supervised road demo only after basic moving-route checks; passenger handles debugging.

### Release preservation

- [ ] Review Git diff; exclude API keys, Wi-Fi secrets, generated binaries and `.ridecast_backups/`.
- [ ] Save this `MILESTONE.md` at repository root.
- [ ] Preserve the historical `v1.3.3` tag; amend and retag `v2.0.0` after the final Android test.

## 6. Observed milestone evidence

The developer supplied an Android screenshot and a photograph of the STM32H7 LCD on 6 December 2026. Both show the same local street-map area and blue route, in User mode. The phone shows approximately 14.6 km / 21 min; H7 shows approximately 14.5 km / 21 min, a left-turn instruction, stationary speed and GPS accuracy. These readings need not be identical at different capture times. They demonstrate a stationary route display, not a completed journey or synchronized timing test.

No precise GPS coordinates or credentials are reproduced in this document. The full Gradle and Zephyr builds were not run in the packaging environment; the displayed device evidence establishes that the developer has a running demo, not that every archived build is independently reproducible.

## 7. Rebuild reference (Windows)

Only if needed; do not disturb the current working build simply to mark a milestone. Keep the existing Zephyr workspace and local configuration.

From repository root:

```powershell
python build.py --build --pristine
python build.py --esp-common --build --pristine
```

Flash after a successful build, substituting the actual ESP flashing port:

```powershell
python build.py --flash
python build.py --esp-common --flash --flash-port COM7
```

Android: preserve `sdk.dir` and add the free `ORS_API_KEY` to the ignored `android/RideCast-Android/local.properties`. No configuration is needed in the app.

```powershell
cd android\RideCast-Android
.\gradlew.bat :app:assembleDebug
adb install -r -t .\app\build\outputs\apk\debug\app-debug.apk
adb logcat -s RideCastNet:D
```

## 8. Preserve the historical v1.3.3 milestone

From repository root, review and stage only the intended sources/documentation:

```powershell
git status --short
git diff --stat
git add MILESTONE.md android common esp_common stm32h7b3_dk_app
git diff --cached --stat
git diff --cached
# Verify no secrets or unintended files are staged before committing.
git commit -m "feat: RideCast v1.3.3 working OSM navigation demo"
git tag -a v1.3.3 -m "Stationary end-to-end embedded navigation demo"
```

If the tag already exists, inspect it rather than overwriting it. No commit or tag is claimed to have been created by this document.

## 9. Release references

- `RideCast-v1.2.5-Common-ESP-Fixes.zip` — `esp_common/docs/FINAL_INTEGRATION.md`
- `RideCast-v1.3-Full-Source.zip` — `README_V1_3.md`
- `RideCast-v1.3.1-Google-Navigation-Android.zip` — historical Google demo README (superseded)
- `RideCast-v1.3.2-OSM-Demo.zip` — Android README and replacement installer
- `RideCast-v1.3.3-Dual-Network-Fix.zip` — `README_DUAL_NETWORK.md`
- Developer's Android and H7 screenshots, 6 December 2026 — historical navigation milestone evidence.

## 10. Full RideCast roadmap and version mapping (updated)

The existing v1.3.x versions already belong to navigation; do not reuse those numbers for BLE. The v1.4/v1.5/v1.6 names are retrospective feature milestones consolidated into v2.0.0, not separately published tags.

| Phase | Version | Scope | Status |
|---|---|---|---|
| 1 — Navigation | **v1.3.3** | Stationary end-to-end OSM map, GPS, route and guidance | Demo achieved |
| 1 — Navigation validation | v1.3.3 / v1.3.4 if fixes are needed | Moving route, rerouting, arrival, recovery | Developer-reported complete |
| 2 — BLE connectivity | v1.4.0 | Pairing, reconnection, phone battery and connection status | Developer-reported working |
| 3 — Smartwatch functionality | v1.5.0 | Notifications, SMS, WhatsApp and incoming call display | Developer-reported working |
| 4 — Phone controls | v1.6.0 | Supported calls, contacts, music and replies | Developer-reported working |
| 5 — Integrated infotainment | v2.0.0 | Concurrent navigation, BLE events, touch controls and helmet audio | Developer-reported working |
| 5 — Final Wi-Fi refinement | v2.0.0 | Secure saved credentials and automatic reconnection | Implemented; final device test pending |
| 6 — iPhone integration | Deferred | ANCS, iOS companion and supported controls | No active development |

### Phase 2 — BLE connectivity (v1.4.0)

- [x] ESP32-S3 GATT service and Android BLE client.
- [x] Discovery, pairing/bonding as needed and automatic reconnection.
- [x] Phone battery percentage and BLE status on H7.
- [x] Simultaneous Wi-Fi map/GPS and BLE events; preserve UART heartbeat.
- [x] Shared protocol event IDs, priority handling and connection-loss recovery.

### Phase 3 — Smartwatch functionality (v1.5.0)

- [x] Android notification access, permission handling and selected SMS/WhatsApp notifications.
- [x] Incoming/missed call display and available caller name/number.
- [x] BLE event forwarding and H7 Alerts/Calls tabs.
- [x] Notification history, dismissal and privacy controls.

### Phase 4 — Phone controls (v1.6.0)

- [x] Supported call accept/reject/end and outgoing-call controls.
- [x] Contacts access and synchronization with permission.
- [x] Music play/pause, next/previous and track metadata.
- [x] Supported quick replies where permitted by Android and the messaging application.
- [x] Helmet Bluetooth headset paired directly to the phone; call/music audio stays off H7.

### Phase 5 — Integrated infotainment (v2.0.0)

- [x] Six-tab H7 interface with light/dark themes.
- [x] Navigation guidance, speed in km/h, phone battery and connection indicators.
- [x] Touchscreen control and notification overlays alongside navigation.
- [x] Wi-Fi/BLE/UART priority handling, concurrent calls/music/maps and recovery testing.
- [ ] Complete supervised Android demonstration with helmet audio.

### Phase 6 — iPhone integration (v2.1.0)

- [ ] iOS companion app and BLE reconnection.
- [ ] ANCS notifications and supported phone status.
- [ ] GPS/navigation and supported media/call controls, subject to iOS permissions and capabilities.
- [ ] Android/iOS compatibility testing.

## 11. Target architecture

```mermaid
flowchart TD
    PHONE[Android / iPhone companion] -->|Wi-Fi: maps, routes, GPS| ESP[ESP32-S3]
    PHONE <-->|BLE: events and controls| ESP
    ESP <-->|UART 921600: prioritized common protocol| H7[STM32H7: light LVGL interface]
    PHONE <-->|Bluetooth audio| HELMET[Helmet headset]
```

Android BLE is implemented and reported working; iOS remains planned. H7 is the display/control surface; audio is handled by the smartphone and headset. The final action is acceptance of the v2.0.0 Wi-Fi credential fix; further development is frozen until required. Voice guidance, live traffic, offline routing, lane guidance and production-specific work remain outside the present demo scope. Platform restrictions may limit phone and notification controls; validate feasibility before promising feature parity.
