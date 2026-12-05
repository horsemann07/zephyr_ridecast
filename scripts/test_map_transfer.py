#!/usr/bin/env python3
"""RideCast H7 map transport bench test; Python standard library only.
Run from a Windows PC connected to Ridcast. Default image is original schematic.
Use only images authorized for transfer/embedded display."""
import argparse
from pathlib import Path
import socket
import struct
import time
import zlib

MAX_BYTES = 48 * 1024
DEFAULT_IMAGE = Path(__file__).with_name('map_tests') / 'demo_map.jpg'

def header(data):
    if not 0 < len(data) <= MAX_BYTES or not data.startswith(b'\xff\xd8') or not data.endswith(b'\xff\xd9'):
        raise ValueError('Expected baseline 480x272 JPEG <= 48 KiB')
    return struct.pack('>4sHHII', b'RCM1', 480, 272, len(data), zlib.crc32(data))

def send(host, port, data, bad_crc=False):
    h = bytearray(header(data))
    if bad_crc:
        h[-1] ^= 1
    begin = time.monotonic()
    with socket.create_connection((host, port), timeout=3) as sock:
        sock.settimeout(18)
        sock.sendall(h + data)
        with sock.makefile('rb') as response:
            reply = response.readline(128).strip()
    print(f'{len(data)} bytes, {(time.monotonic()-begin)*1000:.0f} ms, reply={reply!r}')
    if bad_crc:
        if reply == b'OK':
            raise RuntimeError('Unexpected ACK for damaged frame')
        print('Corruption rejected (or link unavailable); verify a good transfer first.')
    elif reply != b'OK':
        raise RuntimeError('Map not accepted; check ESP/H7 logs')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--host', default='192.168.4.1')
    p.add_argument('--port', type=int, default=4244)
    p.add_argument('--image', type=Path, default=DEFAULT_IMAGE)
    p.add_argument('--count', type=int, default=1)
    p.add_argument('--interval', type=float, default=2)
    p.add_argument('--bad-crc', action='store_true')
    a = p.parse_args()
    if a.count < 1 or a.interval < 0:
        p.error('count must be positive and interval nonnegative')
    data = a.image.read_bytes()
    try:
        for i in range(a.count):
            start = time.monotonic()
            send(a.host, a.port, data, a.bad_crc)
            if i + 1 < a.count:
                time.sleep(max(0, a.interval - (time.monotonic() - start)))
    except (OSError, ValueError, RuntimeError) as exc:
        p.exit(1, f'ERROR: {exc}\n')
if __name__ == '__main__':
    main()
