# Phase 1–5 verification checklist

The package is source-complete for the described implementation, not device-validated. Mark items after testing.

- [ ] Gradle sync / `:app:assembleDebug` succeeds with SDK 35 and JDK 17.
- [ ] `:app:testDebugUnitTest` passes.
- [ ] All four screens render on phone, small-screen scrolling works, rotation preserves session.
- [ ] Deny location; app does not start GPS. Grant precise location; start works.
- [ ] Disable location; no stale packet transmitted. Restore location, verify fresh fix.
- [ ] Join RideCast AP with mobile internet active; phone IP belongs to AP subnet; TCP uses Wi-Fi.
- [ ] Verify wire packet against firmware, exact OK ACK, real coordinates, speed/course/accuracy.
- [ ] ESP reboot, Wi-Fi off/on, server absent, EOF, invalid ACK, ACK timeout; reconnect and no old fix replay.
- [ ] Auto reconnect disabled: failure stops session instead of retrying TCP.
- [ ] Stop via app and notification; no more packets, location listener removed.
- [ ] Lock screen for at least 20 minutes and observe ESP logs; verify continuity and battery behavior.
- [ ] Switch app / reopen; UI shows same session while service is running.
- [ ] Background streaming disabled; leaving app stops service.
- [ ] App force stop / OS kill / reboot; verify it does not secretly restart tracking.
- [ ] Persist IP, port, interval and toggles across restart; invalid settings rejected.
- [ ] Share logs only intentionally; inspect raw text and verify no fabricated ACK counters.
- [ ] Windows map receives telemetry through existing ESP path; STM32 status works (separate firmware test).

## Known packaging validation

Pure Kotlin model and LOC1 codec compiled with the available standalone Kotlin compiler. Eight smoke checks cover sample vector, units, wrap, age limits, overspeed, ACK and settings. Android SDK, Android emulator, Gradle wrapper download and physical hardware were unavailable here; full app build, UI rendering and on-device tests remain unverified.
