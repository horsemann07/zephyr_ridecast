# RideCast v1.3.2 — OSM learning/demo build

Android-only replacement for v1.3.1. No Google Maps SDK, Google navigation API calls, or Google Play Services location dependency. Android Gradle Plugin, AndroidX and the Google Maven repository are still necessary for Android builds; they do not make Google Maps billing requests.

## Setup

Create a free Basic/Standard API key at https://account.heigit.org/ using the full Copy button beside the key. This build uses the current endpoints `https://api.heigit.org/pelias/v1/search` and `https://api.heigit.org/openrouteservice/v2/directions/driving-car/geojson`. The previous ORS hostname was removed November 24, 2026. Search prefers the current GPS area when available and accepts latitude, longitude as an alternative. Add `ORS_API_KEY=your_actual_key` to `local.properties` alongside your existing `sdk.dir`; or set `RIDECAST_ORS_API_KEY` before building. Do not commit/share local.properties or the keyed APK. A key in an APK is extractable; use only a demo key, monitor its quota and revoke it after use. No runtime provider settings. No Google account or billing needed. Do not pay for a new provider plan for this demo.

Replace the old Android project using the supplied installer, not a folder merge. It removes obsolete source and backs up the full original project. From the existing repo root in PowerShell, after extracting the ZIP as a sibling update folder:

```powershell
python .\RideCast-v1.3.2-OSM-Demo\install_android.py .
notepad .\android\RideCast-Android\local.properties
cd .\android\RideCast-Android
.\gradlew.bat :app:assembleDebug
adb install -r -t .\app\build\outputs\apk\debug\app-debug.apk
```

Existing application ID/signing and on-phone settings retained. If signing differs, do not uninstall without backing up app settings. Keep `.ridecast_backups/` out of Git. If the script fails to rename a locked folder, close Android Studio and Gradle daemons and try again. No firmware files changed; v1.3 NAV1 and RCM2 receivers must already be flashed.

## Use

Connect phone to RideCast Wi-Fi and leave mobile data enabled. Open Map, press Connect vehicle, grant precise location permission, wait for GPS and TCP. Search, select a destination, wait for route/map transfer, press Start navigation. Stop/clear or Done ends the route. User mode is default; Debug adds Usage and diagnostics. The location foreground service and navigation state continue across tab changes; turning off Background streaming intentionally stops them when leaving the app. This demo is process-local: Android killing the process stops the session. Native GPS may take longer indoors than fused location.

Route preview fits the 1-degree RCM2 span limit; very long routes are rejected explicitly. Driving-car routing (not motorcycle-specific), locally estimated ETA and maneuver progress, no live traffic. Map refresh uses a 35 m movement threshold with 15 s minimum and 60 s refresh; resends cached image over local TCP every ~15 s to avoid H7 map-stale status while stationary. A request or transfer may take longer. No prefetch; only current view tiles. OSM raster is transformed from Mercator to linear latitude matching RCM2, with route and attribution drawn before JPEG compression (480x272 <=48 KiB). User position remains a local H7 overlay. OSM tile service is best-effort and may refuse requests; no automatic retry storm. Attribution: © OpenStreetMap contributors | Routing: openrouteservice by HeiGIT. Tile policy: https://operations.osmfoundation.org/policies/tiles/ and https://www.openstreetmap.org/copyright. Search and routes send destination/location to HeiGIT; map tile coordinates go to OSM. GPS sent in plaintext to local ESP, not a cloud service.

## Limits and testing

Search, route (including reroute) and actual network tile attempts each have a 1,000/month local allowance. The 950th attempt triggers the shared guard; no further provider requests until the next India-time calendar month. Failed requests and conditional tile revalidation count. HTTP 429 also locks all providers until next month. Cached tiles do not consume network quota. Counts are per installation, not actual provider-account quota; provider limits may be lower, and reinstall/clear storage resets counters. Persistent cache honors expiry and conditional validators, with seven-day fallback where headers are absent. No paid fallback.

Native Kotlin smoke tests passed for existing LOC1, RCM2 header, viewport geometry/tile coverage, route progress, ORS maneuver mapping, 949/950 boundary and cross-provider lockout with mock Android preferences. The replacement installer passed a temporary project test (old files removed, settings preserved, backup intact). Changed navigation/GPS Kotlin files passed compile-only checks against narrow mock Android interfaces, not the real Android SDK. Android SDK/device and authenticated provider requests not available here: full Gradle build, hardware, live internet, GPS and visual checks still required. Test stationary, then with passenger monitoring. Do not treat this as safety-critical vehicle guidance.

## Disable old Google services

If the Google project is dedicated to RideCast, go to https://console.cloud.google.com/apis/dashboard, select the correct project, disable the Maps/Places/Routes/Geocoding and other mapping APIs you enabled. In https://console.cloud.google.com/apis/credentials delete/revoke RideCast keys if no longer used. In Billing > My projects, unlink billing for the dedicated project (only if no other workloads use it). This does not cancel any past charges. Do not delete shared projects or disable unrelated services. See https://docs.cloud.google.com/billing/docs/how-to/modify-project and https://docs.cloud.google.com/service-usage/docs/enable-disable.
