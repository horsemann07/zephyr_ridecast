# RideCast shared firmware — final integration fixes

Compatibility target: Android v1.2.4 snapshot sender and STM32H7 v1.2.5 light-map receiver, as documented in the previous project handoff/discussion. The latest peer archives were listed in the project library but raw-byte retrieval was unavailable. This patch is based on the uploaded `esp_common.zip`; exact peer-source/build validation is still required.

## Wire contract (unchanged)

- GPS: TCP 4242, `LOC1,lat_e7,lon_e7,speed_cm_s,heading_cdeg,accuracy_cm,age_ms\n`. Valid line gets `OK\n`; invalid line gets `ERR invalid\n`. The ACK does not depend on UART or optional Windows UDP 4243.
- Map: TCP 4244, one JPEG per connection. RCM1 header: 4-byte magic, width/height (u16), byte length/CRC32 (u32), big-endian; 16 bytes total. RCM2 adds 16 bytes of geographical metadata. 480x272, maximum 49152 bytes. JPEG format/decoding remain the H7's responsibility; use imagery authorized for the intended display.
- UART: 921600 baud, existing protocol v1, CRC16. ESP32-S3 UART1 GPIO17 TX, GPIO18 RX, UART0 debug console (existing overlay retained). BEGIN 0x41, CHUNK 0x42, END 0x43, ACK 0x44. Chunk 112 bytes + 7-byte header, credit every 16 chunks and on final chunk. BEGIN, credit-request CHUNK and END ACK must echo the frame sequence. No new message IDs or payload fields.
- The ESP answers map TCP `OK\n` only after matching final H7 ACK. It cannot independently prove the LCD displayed pixels. No JPEG framebuffer is added to ESP RAM. GPS/heartbeat remain separate from map credit waits.

## Changes

1. GPS ACK: nonblocking socket sends with a 500 ms retry deadline per reply; partial writes and transient errors handled. This bounds the send retry loop, not every possible Zephyr/UART scheduling delay.
2. GPS TCP: retry listener after hard poll errors; process readable bytes before a simultaneous peer HUP; handle EINTR on receive. Existing single-client policy and idle timeout retained.
3. LOC1: reject embedded leading control whitespace that `strtoll` would otherwise accept. Existing units and numeric ranges preserved. Define one 3000 ms wire freshness limit. Replayed age includes cache time and obeys both wire and configured limits; Kconfig/fallback default now 3000 ms.
4. Map: verify JPEG payload CRC32 incrementally while forwarding; on mismatch do not send END, return existing error response. H7 still validates complete frames independently. An incomplete transfer is expected to be discarded on next BEGIN or receiver timeout. Stop waiting for H7 credit when AP drops; fail immediately when local UART peripheral is unavailable. Compile-time assertions protect the existing UART payload limit and prevent GPS/map port conflicts.
5. Shared map helpers: null guards where practical; add streaming CRC32 update without altering existing one-shot API or CRC result. Shared `rc_protocol.h` and `rc_err_sts.h` unchanged.
6. No changes to board overlays, Wi-Fi/DHCP setup, UDP mirror, UART frame IDs, ESP memory/stack settings, Android or H7 sources. Preserve board-specific overrides and local credentials.

## Apply from the repository root

Commit or back up first. Extract the two folders into the existing root, merging/overwriting matching files; do not delete unrelated local files. Review `prj.conf` before overwriting your local credentials. Rebuild both targets because the common headers changed. Commands from the documented build helper (verify switches against your checkout):

```powershell
python build.py --build --pristine
python build.py --esp-common --build --pristine
python build.py --flash
python build.py --esp-common --flash --flash-port COM7
```

COM7 is an example; verify the actual ESP flash port. Close serial monitors before flashing. No Android rebuild is required solely because of these shared transport fixes if the installed app is already the compatible version.

## Tests

Host C11 protocol regression test, from root (GCC or equivalent):

```sh
gcc -std=c11 -Wall -Wextra -Werror -pedantic -Icommon esp_common/tests/protocol_test.c -o protocol_test
./protocol_test
```

Passed with GCC + AddressSanitizer/UndefinedBehaviorSanitizer in packaging environment. Tests cover LOC1 ranges and malformed strings, RCM1/RCM2 headers and projection, CRC16, IEEE CRC32 including split updates, UART map ACK encoding/CRC rejection, and payload limit. The tests do not execute Zephyr socket/driver code or decode JPEG pixels.

Hardware acceptance still required:
- Build/flash both firmwares with the exact local Zephyr version.
- Connect Android, verify GPS ACKs and H7 fresh telemetry, and receive several map snapshots while PING/PONG continues.
- Send a corrupt CRC frame, then a valid frame; verify the previous good image survives and new transfer recovers.
- Disconnect H7 or Wi-Fi during transfer, reconnect and verify recovery. Confirm GPS service operates without H7 and TCP listeners recover.
- Check final H7 light UI and rendering manually; do not infer LCD success from ESP TCP ACK alone.
