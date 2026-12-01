# RideCast ESP32 and STM32 two day demo plan

Deliver the smallest visible demonstration: a phone or laptop sends position over
Wi-Fi to ESP32, ESP32 forwards it over UART, and STM32 displays a moving marker
on a map. Keep both Zephyr applications in this workspace and select the target
with the existing build helper. ESP32 owns communication; STM32 owns rendering.

## What already exists

- [STM32 host](../stm32h7b3_dk_app/src/main.c): UART4 framing, heartbeat and LVGL
  status display at 921600 baud.
- [Offline interactive map](../bringup/openstreetmap/interactive/src/main.c): map
  bitmap, pan/zoom and a simulated centre marker. This is not a live GPS map.
- [Shared protocol](../common/rc_protocol.h): current binary frame format and CRC.
- [Build helper](../build.py): selects STM32 by default and ESP32 with `--esp`,
  using one generated build directory.

The [ESP receiver](../esp_app/README.md) adds the initial Wi-Fi to UART data path
and a synthetic sender. Board confirmation, hardware validation, phone location
capture and STM32 map integration are still needed for the complete demo.

## Minimum scope and schedule

| Time | Work | Pass condition |
| --- | --- | --- |
| Day 1 morning | Confirm Heltec V2 or adjust overlay; build ESP; wire UART; check PING/PONG | Both boards exchange valid frames; AP gets an address and accepts a client |
| Day 1 afternoon | Run synthetic sender, invalid input and reconnect checks | STM32 displays each valid sample; malformed data is rejected; host loss stops forwarding |
| Day 2 morning | Integrate existing map into STM32 host; add LOC1 decoding and coordinate projection | Known coordinates place the marker at known map landmarks |
| Day 2 afternoon | Add phone GPS sender or use explicit synthetic replay; validate stale state; rehearse | Marker follows valid updates; five seconds without a valid fix shows STALE; ten minute run without resets |

Estimate: roughly 12–16 engineering hours if the ESP toolchain, board and display
are ready. A simulated route demonstrates the transport and display; it must be
labeled simulated. A live demo requires an actual phone location producer.

For Android, the smallest native companion needs location permission, foreground
location sampling, one TCP socket and a start/stop control. Keep it in the
foreground for the demo; defer background services and a polished UI. For iPhone,
choose the companion workflow after confirming the available development setup.
A plain page served from the ESP over HTTP generally cannot obtain browser GPS
because geolocation requires a secure context, so that is not the default plan.

## Google Maps decision

Google Maps imagery, route instructions and phone GPS are separate data sources.
The installed Google Maps app does not automatically stream its screen, tiles or
navigation to ESP32. Use a supported Maps Platform API or a companion integration.
The current ESP target has no Google API client and does not download tiles.

For the shortest demo, use phone GPS on the existing OpenStreetMap background.
Record the exact map bounds and projection first: the current cropped bitmap is
not enough to infer geographic coordinates. Map GPS to pixels consistently with
the image's projection and crop, update the LVGL marker on the UI thread, and show
out-of-map and stale states. Preserve attribution.

If **actual Google imagery is required**, reserve a separate integration step:
configure a restricted Maps Platform key and billing/quota limits, select a
permitted imagery API for this display use, keep required attribution, and
prepare a bounded image decoder/transfer path. Verify the current API usage and
caching terms before implementation. Do not assume Google-sourced route content
can be overlaid on a non-Google map. Free usage is API/SKU/account dependent;
it is not an unlimited token allowance and is not verified by this repository.

A complete 480 × 272 RGB565 image is 261,120 bytes. At 921600 baud with 8N1,
the theoretical payload rate is 92,160 bytes/s: at least **2.83 seconds per image**,
before framing and processing. That is why small position messages and a local
map are the first milestone. Live imagery needs compression/chunking and measured
throughput; the existing protocol's 4096-byte payload limit does not provide bulk
transfer by itself. The existing RGB888 image is larger still.

## Demo boundaries

This temporary ESP target reuses the current checked-in RC framing, with a
versioned LOC1 payload. It does not freeze or implement the newer production
wire-format proposal in [Document 04](./04_RIDECAST_WIRE_PROTOCOL.md).
Production host approval, cryptographic phone identity, persistent registrations,
last-active-only reconnect, BLE notifications, media, TI CC335x and OTA are outside
the two day demo. They remain product requirements, not completed features.

## Completion checklist

- Confirm the physical ESP model and UART connector pins before flashing/wiring.
- Build and flash each board from this workspace using the target switch.
- Demonstrate sample reception on the existing STM32 status screen first.
- Validate marker placement against known map coordinates before claiming live GPS.
- Show a visible stale state within five seconds of stopping location updates.
- Demonstrate sender reconnection and rejection of invalid/stale input.
- Label synthetic replay clearly and keep a known-good replay for the presentation.
- Record hardware test results separately from compiler and parser test results.
