"""Send one RideCast eRcMsgSendData frame to STM32 UART4 (3.3V USB-UART)."""
import argparse
import binascii

parser = argparse.ArgumentParser()
parser.add_argument("--port", help="Windows serial port, for example COM7")
parser.add_argument("--transport", choices=("wifi", "ble"), default="wifi")
parser.add_argument("--baud", type=int, default=921600)
parser.add_argument("--dry-run", action="store_true")
parser.add_argument("text", help="ASCII/UTF-8 message to show on STM32 screen")
args = parser.parse_args()

payload = args.text.encode("utf-8")
if not payload or len(payload) > 4096:
    parser.error("payload must be between 1 and 4096 bytes")
transport = 1 if args.transport == "wifi" else 2
frame = bytes((0x60, 0x40, transport)) + (1).to_bytes(2, "big")
frame += len(payload).to_bytes(2, "big") + payload
frame += binascii.crc_hqx(frame, 0xFFFF).to_bytes(2, "big")

if args.dry_run:
    print(frame.hex(" "))
else:
    if not args.port:
        parser.error("--port is required unless --dry-run is used")
    import serial
    with serial.Serial(args.port, args.baud, timeout=1) as port:
        port.write(frame)
        port.flush()
    print(f"Sent {len(frame)} bytes on {args.port}")
