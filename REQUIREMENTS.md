# RideCast — Final STM32H7 UI & Infotainment Requirements

**Design baseline revision 2 — six-tab UI and eight approved reference concepts**

**Navyantra Tech** | Requirements and development plan

| Item | Value |
|---|---|
| Working baseline | v1.3.3 — OSM navigation and dual-network fix |
| Next development step | Final STM32H7 UI shell (UI-first) |
| Proposed development target | v1.4.0-dev (UI checkpoint before BLE integration) |
| Final Android demo target | v2.0.0 |
| Hardware | STM32H7B3I-DK, ESP32-S3 DevKitC, Android phone |
| Display | 480 × 272, landscape touchscreen, Zephyr + LVGL |
| Status | Requirements only; no new implementation or release claimed |

## 1. Objective and scope

Build the final RideCast H7 user interface first, then integrate each real service into its corresponding screen. The current v1.3.3 stationary navigation demo is the protected baseline. Do not change the OSM/HeiGIT provider, existing GPS/navigation path, JPEG renderer or dual-network behavior merely to implement the new UI. Moving-route validation remains open.

The phone remains responsible for contacts, telephony, media playback, notification access, navigation and internet access. ESP32 bridges communication; STM32H7 displays state and sends user commands. Helmet audio stays on the direct phone-to-headset connection. No H7 audio processing is required.

### Design reference

![Approved RideCast dashboard reference](docs/images/ridecast-target-dashboard.png)

The above earlier reference is historical. The eight new images under `docs/images/ui/` supersede its layout. They are design concepts, not hardware screenshots. The written requirements and data-availability rules below take precedence over illustrative labels and values in any image.

![Target communication architecture](docs/images/ridecast-target-architecture.png)

![Helmet audio architecture](docs/images/ridecast-helmet-audio.png)

## 2. Global UI and interaction requirements

| ID | Requirement |
|---|---|
| UI-01 | Use a consistent 480 × 272 landscape layout with a compact top status bar, left navigation rail and central content area. Default to light mode. |
| UI-02 | Match the reference RideCast wordmark: **Ride** in dark navy, **Cast** in orange. In dark mode, use a light contrasting color for Ride and retain the orange accent. |
| UI-03 | Six permanent left-rail tabs in this exact order: Home, Maps, Calls, Music, Alerts, Settings. Home is the startup tab. Settings has its own rail entry; Home no longer owns system configuration. |
| UI-04 | Keep the top status bar visible on every screen: RideCast branding, GPS, Wi-Fi, BLE, UART, phone battery percentage and time. Connection icons show actual state; unavailable values show `--` or an inactive icon, never fabricated data. |
| UI-05 | Remove User/Debug selectors, last-map/retained-map text, frame counts, GPS status text and other technical messages from the normal top bar. Move User/Debug mode selection into Settings and detailed diagnostics into Debug mode. Keep existing stale-data detection; show only a concise user-facing unavailable/stale indication where needed. |
| UI-06 | Full map, coordinates, GPS bearing and accuracy footer belong exclusively to Maps. Home may show live GPS speed and a compact next-turn/ETA summary, not the full map or map-specific footer. Other tabs use their own content. |
| UI-07 | Use legible typography, clear selected-tab contrast, short labels, sufficiently large touch targets, consistent spacing and bounded text. Do not overflow or obscure controls at 480 × 272. |
| UI-08 | All tabs must open and switch correctly in the first UI checkpoint. Until live integrations exist, use clearly marked demo data or empty states; real command controls must be disabled when their service is unavailable. |
| UI-09 | Preserve the current route and map buffers across tab switching. Returning to Maps must not restart routing or fetch a map solely because the view changed. |

Suggested palette (implementation starting point sampled conceptually from the reference; exact colors may be tuned for LCD readability): light background `#F3F5F7`, panel `#E5EAF0`, navy `#173B64`, dark text `#172638`, orange `#F47720`, route blue `#2563EB`. Dark theme uses contrasting surfaces and text while preserving semantic status colors.

Use the initial 480 × 272 pixel grid defined in Section 12; preserve visual proportions rather than shrinking every detail of the high-resolution concepts. Validate touch targets and attribution on the LCD.

## 3. Maps screen

| ID | Requirement |
|---|---|
| MAP-01 | Integrate the existing working v1.3.3 real street-map and route-rendering functionality into the Maps tab. Do not replace it with a schematic map or a new provider. |
| MAP-02 | Display the map, current-position marker, existing blue route (orange in the latest design concept; retain the current renderer in this checkpoint), next-turn arrow/instruction, distance to maneuver, remaining distance and ETA when navigation data is available. |
| MAP-03 | Keep the map footer compact: speed as `42 km/h` (no redundant speed label), graphical bearing arrow rather than a heading number, latitude above longitude, and compact GPS accuracy such as `±3.3 m`. These are map-only values. |
| MAP-04 | Distinguish GPS bearing from the actual next-turn maneuver arrow. Never invent a turn instruction or represent missing bearing as a known direction. |
| MAP-05 | Preserve existing map rendering, freshness logic, route states and attribution. If fresh data is unavailable, retain the last valid image where appropriate and indicate stale/offline status unobtrusively. Hide obsolete guidance rather than present it as current. |

Acceptance: open Maps and see the existing live navigation content; switch to another tab and back without losing the active route. GPS footer is not visible in Calls, Music, Alerts or Home. No regression in current map transfer and display.

## 4. Calls screen and favorites

| ID | Requirement |
|---|---|
| CALL-01 | Android exposes the phone contact list after explicit permission. The user can choose up to 10 favorite contact entries for the initial demo; the data model must support at least 10. Only selected favorites are synchronized to RideCast, not the entire address book. |
| CALL-02 | H7 Calls screen shows a scrollable two-column favorite contact card grid, with name, selected phone number, initials/avatar placeholder and a Call action. At least 10 entries must be supported; page/scroll to show the rest. Handle zero favorites and missing phone connection cleanly. |
| CALL-03 | Persist synchronized favorites locally on H7 so the list survives reboot and phone disconnection. Prefer a dedicated external flash partition after checking the actual flash layout; do not overwrite firmware or other storage. SD card is a later fallback if needed. |
| CALL-04 | Favorite add/remove/reorder changes are made in Android and reflected on H7 after successful sync. A complete validated replacement is preferred over partially overwriting the saved list. Provide a way to clear favorites locally/through sync. |
| CALL-05 | Tapping Call sends an explicit command to the Android app for the selected contact. Phone performs the supported dialing action; H7 reports command success/failure and actual call state. Do not mark a call active merely because a command was sent. |
| CALL-06 | Incoming calls have high-priority top overlays across all tabs, subject to the selected Do Not Disturb policy. Show caller name/number when available and supported Accept/Reject actions. Active calls may offer End. Restore the previous screen after dismissal/end. |
| CALL-07 | Incoming call overlays stay actionable while ringing (or until dismissed/handled); the one-second message-alert timeout does not apply to calls. No blocking wait or audio processing on H7. |

**Storage design:** use a small versioned record format, bounded UTF-8 name/number lengths, stable contact identifiers, count, CRC/integrity check and recoverable update. Store only favorites and necessary metadata; do not persist arbitrary notification content with contacts. Verify external flash device, partition and filesystem/settings support before committing to an address or storage API. A 10-contact list is small, but actual usable flash space is not established by nominal board capacity alone.

**Android dependency:** verify contact permission and supported dial/answer/reject/end behavior on the target Android phone. Some operations may require a Telecom/default-dialer role or user confirmation. UI-first work must not imply these capabilities already exist. For unsupported operations, show unavailable or phone confirmation, not false success.

Acceptance: select favorites on phone, sync all 10, reboot H7, confirm names/numbers persist; call a selected favorite via the phone; verify incoming call overlay on Maps and other tabs and correct return to the prior screen. Run real telephony tests only after permissions and the required Android implementation are ready.

## 5. Music screen

| ID | Requirement |
|---|---|
| MUS-01 | Show now-playing title, artist and available album/artist artwork, with a neutral placeholder when artwork is absent. |
| MUS-02 | Provide Previous, Play/Pause and Next controls. Show playback progress; support seek backward/forward or progress-bar seeking when the active media session advertises support. Previous track and seek backward are distinct actions. |
| MUS-03 | Phone remains the audio source. Send control commands to Android and update state from its active media session. Disable unsupported actions and display an empty state when no session is active. |
| MUS-04 | Artwork is bounded in size and delivered separately from urgent event/control traffic. Do not let artwork transfer delay GPS, maps, call overlays or UART heartbeat. |
| MUS-05 | Music and navigation must coexist. Switching to Maps must not stop music. Helmet audio and calls are managed by Android/headset, not H7. |

Acceptance: view actual media title, artist and art/placeholder; previous/play-pause/next affect the phone and display the confirmed state. Seek controls reflect device/session capability. Verify route remains active while music plays.

## 6. Alerts screen and notification behavior

| ID | Requirement |
|---|---|
| ALT-01 | Display supported phone notifications (e.g., WhatsApp, SMS and app alerts) with source, sender/title, short preview and timestamp when supplied by the phone. |
| ALT-02 | Unread entries appear above read entries; within each group, newest first. Keep a bounded local history. Opening an entry marks it read; merely receiving or briefly displaying a popup does not. |
| ALT-03 | Show unread count on the Alerts rail item (badge). Count is also available on Alerts screen; update immediately after read or clear. |
| ALT-04 | If popups are allowed, show a small non-blocking top notification for approximately one second, then automatically remove it and restore the previous screen. Avoid queueing repeated stale popups. Incoming calls take priority over message popups. |
| ALT-05 | Provide a Clear All action in the bottom action bar of Alerts to remove all locally displayed notifications and reset the badge. Clearing RideCast history must not silently delete phone messages or dismiss phone notifications. |
| ALT-06 | DND controls presentation independently from reception. Hidden messages may remain in local history and unread count for later review; do not replay old popups when DND is turned off. |

Acceptance: receive multiple notifications on different tabs; popup disappears after about one second; unread count and sorting are correct; Clear empties the list. Verify call overlay takes priority and DND suppresses the configured popup types.

## 7. Home and Settings

Home is now the motorcycle/scooter instrument cluster, not the system overview. The upper instrument panel contains a large speed readout, a tachometer-style arc, left/right signal indicators, gear, fuel and odometer slots. Lower cards contain a compact next-turn/distance/ETA summary, connection summary, unread alert count and now-playing controls. Live GPS speed and available navigation values are bound immediately. RPM, fuel, gear, vehicle indicators and true odometer require vehicle sensors and are unavailable in the present setup; use `--` or dim indicators in User mode, or explicitly labeled synthetic values in the demo simulator. Do not infer turn signals from GPS bearing or navigation turns. Settings now owns detailed connectivity, pairing, preferences and system info.

| ID | Requirement |
|---|---|
| SET-01 | Settings offers Light/Dark theme switching, applying to all H7 screens and overlays. Default is Light. |
| SET-02 | Move User/Debug mode selection into Settings. Debug mode exposes existing diagnostics (map reception, frame counts, stale/retained state, GPS data, Wi-Fi/BLE/UART events and logs). Normal User mode keeps them out of the main status bar. |
| SET-03 | Do Not Disturb (DND) is available in Settings, with an optional exception to allow incoming call overlays while suppressing message popups. |
| SET-04 | Outside DND, allow independent popup preferences for Calls and Alerts so the demo can show both, calls only, alerts only or neither. |
| SET-05 | Save theme, mode and notification preferences locally and restore them after reboot; safe defaults are Light, User mode and both popup types allowed (proposed defaults). |
| SET-06 | Keep Home and all other tabs accessible from the permanent rail; preserve navigation while changing settings. Settings do not change Android system DND or silence actual phone/helmet audio unless such a feature is separately implemented and explicitly selected. |

### Popup policy matrix

| Effective profile | Incoming call overlay | Message/alert popup | Alerts history/badge |
|---|---|---|---|
| Calls + alerts | Yes | Yes (~1 s) | Updated |
| Calls only | Yes | No | Updated |
| Alerts only | No | Yes (~1 s) | Updated |
| DND / neither | No | No | Updated silently |

DND takes precedence over normal preferences, with the optional calls-only exception. A suppressed incoming call does not trigger an automatic reject. Call state may still be available in the Calls tab. This matrix defines RideCast screen behavior, not a change to the phone's own notification policy.

Acceptance: exercise all four profiles on every tab, including incoming calls and message alerts; check reboot persistence and light/dark contrast. Verify diagnostics are absent from normal screens.

## 8. Shared architecture and constraints for later integration

| Component | Responsibility |
|---|---|
| `android/` | Existing navigation; favorites picker and sync; contact, notification, media and supported call access; real phone state; permission UX |
| `esp_common/` | Preserve Wi-Fi AP, GPS/map TCP and UART bridge; add BLE GATT and bidirectional command/event routing in the later stage |
| `common/` | Preserve existing protocol contracts; define bounded, versioned messages for phone state, favorites, calls, media, alerts and control acknowledgements when integrating services |
| `stm32h7b3_dk_app/` | LVGL UI shell, screen state, overlay policy, persistent settings/favorites, received map rendering, command requests |

- Keep existing TCP 4242 (LOC1/NAV1), TCP 4244 (RCM1/RCM2 JPEG) and UART 921600 baud contracts. No protocol churn for UI-only work.
- Later BLE carries small events and control commands; retain Wi-Fi for large image/map data. Artwork transport to be decided after measuring size and coexistence.
- Prioritize call/control/heartbeat traffic over bulk map/artwork transfers. Bound queues and payloads; no long blocking operation on the UI thread. Deduplicate commands and match acknowledgements to requests.
- UI consumes a common state model rather than reading transport directly. Separate screen lifecycle, persistent device state and navigation session lifecycle.
- Use permission-aware Android APIs, authenticated/bonded device communication when BLE is added, and avoid logging private contact or message contents by default. Do not commit secrets or real contact datasets.
- No commercial certification, cloud backend, iPhone work or unrelated refactoring in this UI-first checkpoint. Do not operate touchscreen controls or debug while riding; use bench/simulated or supervised tests.

## 9. Implementation order and milestone checklist

**Do not implement all phone integrations at once.** First finalize the H7 UI and keep the working map connected; then implement one service at a time against the completed UI shell. Version numbers below are proposed development checkpoints, not released versions or tags.

| Checkpoint | Scope | Gate to next step |
|---|---|---|
| v1.3.3 (existing) | Stationary navigation demo | Preserve known working baseline |
| v1.4.0-dev / UI checkpoint | H7 UI-first: six permanent tabs, top bar, live Maps binding, mock/empty service states, overlays, theme/DND | Actual H7 UI accepted and navigation unchanged |
| v1.4.0 | BLE, reconnect, battery/time and real connectivity state | Concurrent Wi-Fi navigation and BLE verified |
| v1.5.0 | Notification reception and incoming-call state/overlays | Alerts and DND verified with real phone events |
| v1.6.0 | Favorites sync/storage, supported call and music controls, headset integration | Real contact persistence, call/media commands and state verified |
| v2.0.0 | Final Android infotainment demo | All tabs, overlays, settings and navigation work together |
| v2.1.0 | iPhone integration | Separate later scope |

### Immediate checkpoint — final H7 UI

- [ ] Preserve and tag/reference the existing v1.3.3 baseline; inspect actual H7 source before changing it.
- [ ] Match reference branding and light theme; implement compact global status bar with GPS, Wi-Fi, BLE, UART, battery and time slots.
- [ ] Implement Home, Maps, Calls, Music, Alerts and Settings in that rail order; Home is the instrument cluster.
- [ ] Bind the existing live map, turn guidance and map-only footer to Maps.
- [ ] Remove user/debug selectors and diagnostic text from normal status panel; relocate mode switch and diagnostics.
- [ ] Build Calls card grid, Music panel, Alerts list/count/Clear, Home instrument cluster and Settings connectivity/preferences screens using labeled mock/empty states as necessary.
- [ ] Implement screen-wide call overlay and ~1-second alert overlay with simulated events; DND profile behavior.
- [ ] Implement theme toggle and Settings UI; validate persistence path before writing flash.
- [ ] Compile H7 firmware; flash and verify real display, touch, map rendering, tab switching and UI responsiveness.
- [ ] Obtain UI approval before beginning BLE/phone-service changes.

### Later checkpoints — functional integration

- [ ] BLE pairing/reconnection, simultaneous Wi-Fi/BLE, phone battery/time and accurate connection indicators.
- [ ] Real notifications, unread tracking and clearing, incoming-call detection and global overlay policy.
- [ ] Android favorites picker (10 favorites), sync, validated persistent H7 storage and reboot recovery.
- [ ] Supported outgoing/incoming call actions and confirmed phone call state; headset audio behavior.
- [ ] Media session metadata, artwork, playback controls and supported seeking.
- [ ] Actual moving-route verification, reconnect/stale behavior, DND/theme persistence and simultaneous call/music/navigation tests.
- [ ] Update README, MILESTONE and CHANGELOG with actual verified results; publish final demo package only after the integration gate.

## 10. Decisions and open technical checks

The following interpretations are proposed to make the requirements implementable, not claims that the code already supports them:

- Six permanent rail tabs are now explicitly requested. Settings is separate and Home is first. This supersedes revision 1.
- 'Ten minimum favorites' means support at least ten entries; cap the first demo at ten selected favorites. The user need not select ten to use the screen.
- Coordinates refer to latitude and longitude from the existing LOC1 contract, not altitude. No altitude field added in this UI iteration. Home vehicle-only signals are unbound until a real source exists.
- Message popups expire after about one second; calls remain actionable while ringing. DND suppresses RideCast overlays, but history and badge remain available.
- Light is the default theme; dark is now an explicit optional setting as requested. The exact RGB palette and pixel budget are initial design values.
- Battery means phone battery; clock source can use a synchronized phone time or valid board time, to be verified. Show unavailable until known.
- External flash availability, partition layout, persistence mechanism, display memory budget and artwork limits require source/hardware inspection. No fixed flash address chosen.
- Android call control permissions, media capabilities and notification access require target-device verification. No blanket promise of controlling every application or call type.
- The UI checkpoint is not a completed BLE or phone-control release. Current navigation evidence is a stationary demo, not a road-validated system.

## 11. Reference documents

- [README.md](README.md) — setup, architecture and approved reference images.
- [MILESTONE.md](MILESTONE.md) — verified baseline and release history.
- [CHANGELOG.md](CHANGELOG.md) — implemented changes.

This file is the requirements baseline for the next development cycle. Update it deliberately when scope changes, and record actual implementation/validation in MILESTONE and CHANGELOG rather than treating planned features as completed.


## 12. Canonical visual specification — revision 2

These eight original generated concepts are stored in the repository unchanged. Use them on every implementation turn. Do not generate a new design from memory. Values, people, numbers, artwork, version strings and status labels in the images are fictional examples, not live hardware readings or release metadata.

### 12.1 Shared 480 × 272 layout contract

| Region | Initial pixel rectangle (x, y, w, h) | Behavior |
|---|---|---|
| Global status header | 0, 0, 480, 24 | Always visible; Ride navy + Cast orange, GPS, Wi-Fi, BLE, UART, time, phone battery. No developer status text. |
| Navigation rail | 4, 28, 48, 240 | Six 40 px slots in order Home, Maps, Calls, Music, Alerts, Settings; selected navy with light icon/text; unread badge on Alerts. |
| Content viewport | 56, 28, 420, 240 | All content clipped here; screen-specific layout, scroll only where needed. |
| Map footer | 56, 238, 420, 30 | Maps only; speed, bearing arrow, stacked lat/lon, accuracy. |
| Global overlay layer | Above active content | Independent of tab; keep status/rail visible and avoid hiding speed or next-turn guidance where practical. |

These are proposed implementation coordinates, not measured image pixel positions. Use 4 px spacing, compact radii (4–7 px), simple solid LVGL colors, concise labels, 11–14 px body text and larger primary values; touch controls target at least ~36 px high where space allows. Reduce secondary detail or use scrolling/subscreens rather than scaling the source image into a tiny unreadable UI. The UI is native LVGL widgets, not PNG backgrounds with invisible hitboxes. Screen transitions must not restart the data session. Use one persistent status bar, navigation rail and overlay manager.

### 12.2 Home — instrument cluster (default tab)

![Home instrument cluster](docs/images/ui/01-home.png)

- Upper panel: navy instrument background, speed centered in large white digits with km/h, arc above, dim/active left and right signals, gear slot on left, fuel gauge on right, ODO strip beneath. Real data only for available signals. The arc is a speed scale in User mode until real RPM exists; if RPM is simulated, label it DEMO and use the RPM scale shown in the reference.
- Lower area: compact navigation maneuver/ETA card at left; connection and unread-count shortcuts above a now-playing card at right. These are summaries, not a duplicate full map. Tap navigation, alerts, music or connection card to open the corresponding screen (connection opens Settings). Use unavailable/idle text when no source exists.
- Proposed layout: instrument cluster y=28–174, lower cards y=178–268. Do not make the mockup's example gear D, 78% fuel or 12,480 km a real reading.

### 12.3 Maps — live navigation

![Maps screen](docs/images/ui/02-maps.png)

- Preserve the current working OSM/HeiGIT image/route and LVGL render path. Content y=28–234, footer y=238–268. Upper turn banner contains a maneuver arrow, distance and street/instruction text; lower route card has remaining distance and ETA. Keep marker and attribution visible.
- Footer uses km/h without duplicate Speed label, bearing arrow without redundant heading digits, latitude/longitude stacked, compact accuracy. Missing bearing uses a neutral icon/`--`.
- Reference shows orange route and zoom/compass controls. Retain the existing blue route and current supported map controls in the UI checkpoint; optional future route recolor and touch zoom require actual implementation, not decorative enabled buttons. Destination selection remains on Android.
- Hide the map surface when another tab is active without discarding navigation state, buffers or map reception. Returning to Maps shows latest accepted map. A missing or stale route cannot produce made-up turn instructions.

### 12.4 Calls — favorite contact cards

![Calls screen](docs/images/ui/03-calls.png)

- Compact header with Favorites, phone connection and headset status when known. Two-column contact grid, avatar/initials, name, phone number and orange Call button. Initial capacity ten favorites; scroll to reach all entries (typically 4–6 visible). Bottom strip shows local storage/sync state only when available.
- First checkpoint: empty state with 'No favorites synced' and a disabled Call action; optionally ten explicitly labeled fictional demo entries in Debug/Demo. No contacts permission, sync or flash writes required now. Later Android selects and syncs favorites; H7 persists to verified external flash partition. Headset status describes phone-to-headset, not H7 audio.

### 12.5 Music — now playing

![Music screen](docs/images/ui/04-music.png)

- Upper panel: square artwork on left, title/artist, progress bar, previous/play-pause/next. Lower cards: helmet audio status, volume/source where reported, optional queue. Primary controls stay accessible; extra queue details can scroll or hide at 480 × 272.
- First checkpoint: no active media session, neutral artwork, disabled real commands, optional demo playback state. Later bind metadata, artwork, seek/shuffle/repeat/volume/queue only where supported by phone session. No simulated waveform implying real audio processing. Audio is phone-to-helmet; H7 is control/display only.

### 12.6 Alerts — notification center

![Alerts screen](docs/images/ui/05-alerts.png)

- Header: title, unread count, optional All/Unread/Calls/System filters; scrollable list with source icon, sender/title, brief preview, time and unread marker. Unread/priority items above read items, newest first within each group; use source groups only if they preserve unread-first order. Orange accent for unread/priority. Bottom sticky Clear All button (written requirement overrides top-right Clear in the concept).
- First checkpoint: empty state or labeled injected sample events. Badge is derived from unread records, never a separate guessed number. No real phone notification access yet. Clear affects local list only. Sensitive previews and full message reading are stationary/demo interactions.

### 12.7 Settings — device status and preferences

![Settings screen](docs/images/ui/06-settings.png)

- Main Settings: Wi-Fi, Bluetooth, GPS, UART connectivity cards; pair/add phone, system info and a More settings entry. At 480 × 272 use two-column compact cards or a scrollable list, then a separate More settings screen rather than tiny dense text. Display actual known link states. AP `Ridcast`, UART 921600 baud; do not copy fictional AP name or 115200 baud from reference. No helmet pairing on H7.
- More settings: Light/Dark, User/Debug, DND, call popup and message popup toggles, About/version. Settings and diagnostics are not part of the global header. Actual version comes from the build, not image version strings. Pair action disabled until BLE is implemented. Debug shows existing logs, stale map state, frame counters, network details and optional event injection controls.
- First checkpoint: theme, UI mode, popup policy work locally. Restore defaults at boot unless a verified existing persistence backend is available; add persistent preferences only after checking storage. Do not write unverified flash addresses.

### 12.8 Incoming call — global priority overlay

![Incoming call overlay](docs/images/ui/07-incoming-call.png)

- Show a compact top-of-content overlay with caller identity/avatar, Accept and Reject. Keep current tab and navigation state intact; the concept's mixed Home/Map background is not a requirement. Use a smaller banner if necessary to avoid obscuring the next maneuver. Dismiss on ringing end, action confirmation, timeout reported by phone or policy change; do not auto-reject. While an action is pending, disable duplicate actions. Active call may become compact status/End control if supported.
- First checkpoint: simulate incoming/ringing/accepted/rejected/ended state in explicitly labeled Demo/Debug only. Test on all six tabs. Live calls require later Android integration and permissions.

### 12.9 Message alert — global transient overlay

![Priority message popup](docs/images/ui/08-priority-alert.png)

- Small top banner with source, sender/short preview, priority marker if supplied, optional dismiss; auto-hide after 1000 ms. Use a nonblocking LVGL timer. No full-screen modal, no automatic tab change, no delayed replay. Store event and update unread badge even if popup suppressed. A call preempts this banner; it is not resumed after the call.

## 13. Data binding and availability contract

| Field/service | Current checkpoint source | User-mode value when unavailable |
|---|---|---|
| GPS fix, speed, lat/lon, bearing, accuracy | Existing LOC1 decoder and freshness state | `--`, stale/unavailable indicator |
| Map, marker and route | Existing RCM1/RCM2 receiver, renderer and NAV1 | Last valid frame if appropriate, no fabricated guidance |
| Turn, ETA, remaining distance | Existing NAV1/navigation state | No active route / `--` |
| Wi-Fi and UART | Existing status events / heartbeat | Disconnected or unknown, not green |
| BLE status | Existing valid event if any; no new BLE service | Not connected / unavailable |
| Phone battery and time | Existing validated source if present; otherwise future phone sync or valid RTC | `--%` / `--:--` |
| RPM, fuel, gear, turn signals, true odometer | No vehicle sensor source established | Dim or `--`; Demo-only synthetic values |
| Favorites and call status | No new integration in checkpoint | No favorites / no active call |
| Music/artwork/queue/headset | No new integration in checkpoint | No media / unknown headset |
| Alerts | Local demo event source only until phone sync | No notifications |

All bindings are to be verified against actual v1.3.3 source before implementation. One shared UI model exposes values, validity and freshness; UI callbacks render that model. Never set a real connection indicator from a mock. Use separate live/demo state, clearly label DEMO, and clear synthetic state when leaving demo. No recurring provider calls or sync traffic for changing tabs.

## 14. Overlay priority and policy

| Rank | Event | Behavior |
|---:|---|---|
| 1 | Existing essential route/speed information | Remains visible where practical; never discard active navigation |
| 2 | Incoming call | Highest transient popup priority; interrupt existing message banner; persists while ringing, subject to DND |
| 3 | Priority message | One-second banner only when allowed and no call overlay; unread history retained |
| 4 | Normal message | Same one-second policy, may be dropped visually if busy; history retained |
| 5 | Routine connection/debug events | Update status icon/state, diagnostics only; no user popup |

The route information is persistent screen content, not a queued popup. Popup arbitration is call > priority message > normal message. For equal priority, prefer the newest event; no backlog of obsolete banners. DND/Calls only/Alerts only/Calls + Alerts use Section 7 matrix. On a policy change dismiss now-disallowed overlays; no auto-reject or phone DND side effects. Alert history remains available. UI demo injection must test all priorities without phone services or BLE.

## 15. Implementation gates — fast UI-first plan

| Step | Work | Gate |
|---|---|---|
| A | Inspect latest tagged source; retain renderer and transport; identify UI model and existing live inputs | Correct v1.3.3 source, build config and board confirmed |
| B | Shared native LVGL header, six-tab rail, theme and screen lifecycle | All tabs open, correct highlight, no text clipping |
| C | Bind Maps and Home to current real state | Maps continue receiving/rendering off-tab; return shows latest; Home speed matches LOC1 |
| D | Calls, Music, Alerts, Settings layouts and separate local demo state | Empty/disabled states honest; demo cards, list scrolling, clear badge, preferences operate |
| E | Global call/message overlays and priority rules | Test across all six tabs, DND profiles, 1 s timeout, call preemption and return to prior tab |
| F | One consolidated H7 target build and bench test | No navigation regression, heartbeat and map reception intact; real LCD layout accepted |

Ship a single H7 UI checkpoint patch only after source review and available checks. Internal stages need not become separate distributed patches. Do not modify Android, ESP, common protocol, routing provider, quotas or flash layout for this checkpoint unless a specific verified blocker requires an explicitly agreed change. Later BLE, sync, phone calls/media and alerts remain separate functional milestones from Section 9. No firmware implementation is claimed by this documentation revision.

### Acceptance checklist (UI checkpoint)

- [ ] Home opens by default and rail order is Home, Maps, Calls, Music, Alerts, Settings.
- [ ] Status header contains only branding and requested real indicators; no mode selector or retained-map counters.
- [ ] Maps retains existing real navigation; switch all tabs during a live route and return without reset.
- [ ] Home speed and guidance summary match live data; unsupported sensors show unavailable outside DEMO.
- [ ] Calls supports ten demo slots; no live call action without service; Music controls reflect capability.
- [ ] Alerts unread-first, badge, read and Clear All behavior verified using injected events.
- [ ] Settings and More settings work; Light/Dark, User/Debug and popup profiles affect all tabs.
- [ ] Call overlay preempts a message popup, survives tab changes, and clears correctly; 1-second message banner does not block UI.
- [ ] Actual H7 build, flash and bench touch/render tests pass; record any unverified item rather than declaring completion.

## 16. Handoff rule for future chats and developers

Read this entire file, the eight referenced images, `MILESTONE.md` and the actual latest source before changing the UI. Revision 2 supersedes the old five-tab design. If a reference image conflicts with the written data contract, use the written contract; disclose deviations. Preserve the v1.3.3 navigation baseline. Do not implement new phone sync/services until the UI checkpoint is accepted. A new chat should receive this requirements file (or the full documentation ZIP) and the latest source export; conversational memory alone is not the design authority.


## 17. v2.0.0-dev implementation addendum

The [integration guide](docs/06_V2_COMPANION_INTEGRATION.md) records implemented features, explicit deviations, optional storage configuration, tests and open items. It does not replace this visual contract.
