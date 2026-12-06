# RideCast shared ESP application

One Zephyr application for ESP32-S3 DevKitC, ESP32-WROOM DevKitC and Heltec WiFi LoRa 32 V2. See ../MIGRATION.md for installation. The modular implementation is from the previous ESP common package; this migration does not add LoRa or OLED features. Board-specific hardware stays in boards/*.overlay and optional boards/*.conf. The Heltec UART overlay must be migrated from the existing app; no pins were assumed.

Android TCP 4242 -> LOC1 validation -> OK ACK -> optional H7 UART and Windows UDP 4243. The H7 is not required. No wire-format changes. The UDP mirror uses nonblocking send; GPS replay adjusts cached age and discards expired fixes. TCP ACK transmission and UART TX remain synchronous, so this is not a hard real-time isolation guarantee.

The firmware has not been compiled against the full Zephyr workspace. See ../MIGRATION.md for verification limits.

## v1.1 map prototype

Dedicated map worker on TCP 4244 streams 112-byte chunks through the existing UART mutex; H7 grants credits and accepts only complete CRC-checked JPEGs. Existing LOC1 TCP 4242 and heartbeat stay independent. See [v1.1 quickstart](../RIDECAST_V1_1_QUICKSTART.md). Native protocol tests passed; build/flash and hardware validation are pending.

## Final shared-firmware integration

See [FINAL_INTEGRATION.md](docs/FINAL_INTEGRATION.md) for compatibility target, source fixes, native regression test, and remaining hardware checks. RCM1 and RCM2 are retained. No Android or H7 UI changes are included here.


## ESP stack stability

See [STACK_STABILITY.md](docs/STACK_STABILITY.md) for the thread analyzer crash fix, static application stack configuration and optional serial diagnostics.
