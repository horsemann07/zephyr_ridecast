# RideCast ESP stack stability fix

## Reported failure

The fatal log identifies `thread_analyzer` as the current thread, with Zephyr fatal error 2 (stack overflow). The preceding `btController` stack report is not itself evidence of a BLE controller overflow. Without the matching ELF and hardware reproduction, earlier memory corruption cannot be ruled out.

## Changes

- Disable automatic thread analyzer in the default configuration; preserve stack sentinel, assertions, initialized stacks, thread names, monitoring and stack info.
- Keep all three application worker stacks and control blocks statically allocated. Expose existing sizes through Kconfig: UART 4096, map 4096, BLE application worker 3072 bytes. Main uses its existing 6144-byte Zephyr stack; GPS and DHCP are serviced in main. Application message queues and synchronization objects remain statically defined.
- Keep the existing 65536-byte heap and networking/Bluetooth stack settings. Zephyr and Espressif drivers may require runtime allocation; do not set heap size to zero.
- Optional `stack-diagnostics.conf` re-enables the automatic analyzer with an explicit 8192-byte stack. This is a conservative starting size, not a proven minimum or guarantee.
- No changes to Wi-Fi, BLE pairing/security, GPS, UART framing, map transfer, port numbers or protocol formats.

## Verify

1. Back up the old `esp_common` directory and replace it with this version. Keep the sibling `common` directory unchanged.
2. Rebuild the existing ESP32-S3 build directory, then flash. Inspect `build/esp_common/esp32s3_devkitc_esp32s3_procpu/zephyr/.config` for `# CONFIG_THREAD_ANALYZER_AUTO is not set` and the configured application stack sizes.
3. Test boot, UART PING/PONG, Wi-Fi DHCP, Android GPS ACK, BLE pairing and notifications, and map transfers concurrently. Run for at least 30 minutes; inspect thread stack watermarks using the debugger.
4. If serial stack statistics are needed, rebuild with `-DEXTRA_CONF_FILE=stack-diagnostics.conf` (use an absolute path if necessary, and append to any existing extra config list). Confirm the effective analyzer stack is 8192 bytes and compare DRAM use. Remove the overlay and reconfigure when done.
5. If another crash occurs, retain the matching `zephyr.elf`, `.config`, and full fault log. Symbolize backtrace addresses before increasing any other stack. Use high-water marks under load to size the individual worker stacks.

Validation scope: source/configuration review only. The uploaded archive omits the Zephyr workspace, sibling shared protocol headers, and matching ELF. No target compilation, flash or runtime tests were possible here.
