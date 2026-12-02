# RideCast shared ESP application

One Zephyr application for ESP32-S3 DevKitC, ESP32-WROOM DevKitC and Heltec WiFi LoRa 32 V2. See ../MIGRATION.md for installation. The modular implementation is from the previous ESP common package; this migration does not add LoRa or OLED features. Board-specific hardware stays in boards/*.overlay and optional boards/*.conf. The Heltec UART overlay must be migrated from the existing app; no pins were assumed.

Android TCP 4242 -> LOC1 validation -> OK ACK -> optional H7 UART and Windows UDP 4243. The H7 is not required. No wire-format changes. The UDP mirror uses nonblocking send; GPS replay adjusts cached age and discards expired fixes. TCP ACK transmission and UART TX remain synchronous, so this is not a hard real-time isolation guarantee.

The firmware has not been compiled against the full Zephyr workspace. See ../MIGRATION.md for verification limits.
