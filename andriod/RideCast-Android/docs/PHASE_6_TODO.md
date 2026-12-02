# Phase 6 — Navigation and advanced connectivity (TODO)

Phase 6 is deliberately not implemented in Android v1.0. Finish device acceptance for Phases 1–5 before expanding firmware or navigation scope.

## 6A — Navigation contract and demo boundary
- [ ] Decide whether navigation originates in the phone app or Windows browser.
- [ ] Keep the existing LOC1 path operating; preserve v1 compatibility.
- [ ] Define a separate versioned navigation message (maneuver, distance, ETA, validity, sequence, expiry), with firmware/phone/Windows tests.
- [ ] Select mapping provider and review SDK cost, licensing, map display/redistribution constraints, offline capability and API key security.
- [ ] Document safety: no driver interaction while moving; prioritize glanceable information.

## 6B — Phone map and route planning
- [ ] Add optional Map tab / destination search and route preview once provider is selected.
- [ ] Implement route polyline, next turn, distance, ETA and off-route detection.
- [ ] Cache permitted route metadata and provide no-network fallback. Do not assume Google tiles can be redistributed or stored.
- [ ] Assess phone's simultaneous cellular internet + local ESP Wi-Fi behavior.

## 6C — STM32 embedded navigation
- [ ] Agree on navigation message schema with ESP/STM32 firmware owners.
- [ ] Initially send compact maneuver cues rather than full map tiles.
- [ ] Add ESP forwarding, STM32 decode and stale-data handling; validate UART bandwidth and LCD layout.
- [ ] Evaluate legal and technical feasibility of embedded full-screen map separately (storage, RAM, tile rendering, licensing).

## 6D — BLE and device discovery
- [ ] Define GATT service/characteristics, version negotiation, pairing and permissions.
- [ ] Use BLE for discovery/status or fallback only after profiling; do not replace working TCP prematurely.
- [ ] Evaluate device identity, authentication, encrypted transport and secure provisioning.

## 6E — Optional ride features
- [ ] Ride session summary/history with opt-in retention and deletion/export.
- [ ] Diagnostics export enhancements, firmware capability discovery, version compatibility matrix.
- [ ] OTA only after signed image, rollback and recovery design on firmware side.

## Release gate
- [ ] Phase 1–5 acceptance complete.
- [ ] Navigation schema reviewed across Android / ESP / STM32 / Windows.
- [ ] Real-device ride testing performed safely, offline and recovery scenarios covered.
- [ ] Privacy and mapping licenses reviewed; no hardcoded API secrets.
