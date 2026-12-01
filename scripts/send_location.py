#!/usr/bin/env python3
"""RideCast real-time synthetic GPS/movement sender.

Sends the existing six-field LOC1 protocol to the ESP32 TCP server:
LOC1,lat_e7,lon_e7,speed_cm_s,heading_cdeg,accuracy_cm,age_ms

This is synthetic demo data, NOT real GPS or Google Maps data.

PRE-DEMO (Windows, while connected to the Ridcast Wi-Fi AP):
  1) Check the external USB Wi-Fi adapter:
       netsh wlan show interfaces
       ipconfig
  2) If Windows has a 169.254.x.x address because ESP32 DHCP is not working,
     open PowerShell as Administrator and use the actual adapter name:
       netsh interface ipv4 set address name="Wi-Fi 3" static 192.168.4.250 255.255.255.0 none
  3) Confirm ESP32 AP address 192.168.4.1 and TCP server port 4242.
  4) Run this script.

POST-DEMO (restore automatic IP and DNS for home/office Wi-Fi):
       netsh interface ipv4 set address name="Wi-Fi 3" source=dhcp
       netsh interface ipv4 set dnsservers name="Wi-Fi 3" source=dhcp

The script never changes Windows network settings automatically.

Examples:
  python send_location_realtime.py
  python send_location_realtime.py --profile urban --pattern circle --count 120
  python send_location_realtime.py --profile highway --pattern figure8 --count 180
  python send_location_realtime.py --pattern route --route "12.9716,77.5946;12.9720,77.5950;12.9725,77.5945"
  python send_location_realtime.py --count 0 --profile urban   # Ctrl+C to stop
"""

import argparse
import math
import socket
import sys
import time

EARTH_M = 6_371_000.0
DEFAULT_HOST = "192.168.4.1"
DEFAULT_PORT = 4242


def clamp(value, low, high):
    return max(low, min(high, value))


def location_line(lat, lon, speed_kmh, heading_deg, accuracy_m=5.0, age_ms=0):
    """Encode values in the exact integer units expected by the current LOC1 receiver."""
    values = (
        round(lat * 10_000_000),                 # latitude, degrees * 1e7
        round(lon * 10_000_000),                 # longitude, degrees * 1e7
        round(speed_kmh / 3.6 * 100.0),          # speed, cm/s
        round(heading_deg * 100.0) % 36000,      # heading, centidegrees
        round(accuracy_m * 100.0),               # accuracy, cm
        age_ms,                                  # age, milliseconds
    )
    bounds = (
        (-900_000_000, 900_000_000),
        (-1_800_000_000, 1_800_000_000),
        (0, 10_000),
        (0, 35_999),
        (0, 100_000),
        (0, 3_000),
    )
    for value, (low, high) in zip(values, bounds):
        if not low <= value <= high:
            raise ValueError(f"LOC1 value {value} outside [{low}, {high}]")
    return ("LOC1," + ",".join(str(v) for v in values) + "\n").encode("ascii")


def distance_m(a, b):
    lat1, lon1 = map(math.radians, a)
    lat2, lon2 = map(math.radians, b)
    dlat, dlon = lat2 - lat1, lon2 - lon1
    h = math.sin(dlat / 2) ** 2 + math.cos(lat1) * math.cos(lat2) * math.sin(dlon / 2) ** 2
    return 2 * EARTH_M * math.asin(math.sqrt(h))


def bearing_deg(a, b):
    lat1, lon1 = map(math.radians, a)
    lat2, lon2 = map(math.radians, b)
    dlon = lon2 - lon1
    y = math.sin(dlon) * math.cos(lat2)
    x = math.cos(lat1) * math.sin(lat2) - math.sin(lat1) * math.cos(lat2) * math.cos(dlon)
    return (math.degrees(math.atan2(y, x)) + 360.0) % 360.0


def destination(origin, bearing, distance):
    lat1, lon1 = map(math.radians, origin)
    brng, angular = math.radians(bearing), distance / EARTH_M
    lat2 = math.asin(math.sin(lat1) * math.cos(angular) +
                     math.cos(lat1) * math.sin(angular) * math.cos(brng))
    lon2 = lon1 + math.atan2(math.sin(brng) * math.sin(angular) * math.cos(lat1),
                             math.cos(angular) - math.sin(lat1) * math.sin(lat2))
    return math.degrees(lat2), (math.degrees(lon2) + 540) % 360 - 180


def parse_route(value):
    points = []
    try:
        for pair in value.split(";"):
            lat_s, lon_s = pair.strip().split(",", 1)
            point = (float(lat_s), float(lon_s))
            if not (-90 <= point[0] <= 90 and -180 <= point[1] <= 180):
                raise ValueError
            points.append(point)
    except ValueError:
        raise argparse.ArgumentTypeError(
            "Use --route 'lat,lon;lat,lon;lat,lon' with valid coordinates"
        )
    if len(points) < 2:
        raise argparse.ArgumentTypeError("A custom route needs at least two points")
    return points


class Simulator:
    def __init__(self, args):
        self.args = args
        self.origin = (args.lat, args.lon)
        self.distance = 0.0
        self.heading = args.heading
        self.route = parse_route(args.route) if args.route else None
        self.route_lengths = []
        self.route_total = 0.0
        if self.route:
            for a, b in zip(self.route, self.route[1:]):
                length = distance_m(a, b)
                self.route_lengths.append(length)
                self.route_total += length

    def target_speed(self, elapsed):
        maximum = self.args.speed_kmh
        if self.args.profile == "steady":
            return maximum
        if self.args.profile == "highway":
            phase = elapsed % 90.0
            if phase < 12:
                return maximum * phase / 12
            if phase < 72:
                return maximum
            return maximum * (90 - phase) / 18

        # Urban cycle: accelerate, cruise, brake, stop, then move again.
        phase = elapsed % 40.0
        if phase < 5:
            return maximum * 0.75 * phase / 5
        if phase < 17:
            return maximum * 0.75
        if phase < 23:
            return maximum * 0.75 * (23 - phase) / 6
        if phase < 27:
            return 0.0
        return maximum * 0.55 * (phase - 27) / 13

    def route_position(self):
        if not self.route:
            self.route = [
                self.origin,
                destination(self.origin, 45, 180),
                destination(self.origin, 135, 360),
                destination(self.origin, 225, 360),
                destination(self.origin, 315, 180),
                self.origin,
            ]
            self.route_lengths = [
                distance_m(a, b) for a, b in zip(self.route, self.route[1:])
            ]
            self.route_total = sum(self.route_lengths)

        if self.route_total <= 0.001:
            return self.route[0], self.heading

        remaining = self.distance % self.route_total
        for i, length in enumerate(self.route_lengths):
            if remaining <= length or i == len(self.route_lengths) - 1:
                a, b = self.route[i], self.route[i + 1]
                fraction = 0 if length <= 0.001 else clamp(remaining / length, 0, 1)
                point = (a[0] + (b[0] - a[0]) * fraction,
                         a[1] + (b[1] - a[1]) * fraction)
                return point, bearing_deg(a, b)
            remaining -= length
        return self.route[-1], self.heading

    def next(self, elapsed, previous_speed, dt):
        target = self.target_speed(elapsed)
        max_delta = self.args.accel_kmh_s * dt
        speed = previous_speed + clamp(target - previous_speed, -max_delta, max_delta)
        speed = clamp(speed, 0, self.args.speed_kmh)
        self.distance += speed / 3.6 * dt

        if self.args.pattern == "straight":
            heading = self.args.heading
            point = destination(self.origin, heading, self.distance)
        elif self.args.pattern == "route":
            point, heading = self.route_position()
        elif self.args.pattern == "figure8":
            theta = self.distance / self.args.radius_m
            east = self.args.radius_m * math.sin(theta)
            north = self.args.radius_m * math.sin(theta) * math.cos(theta)
            lat_scale = EARTH_M
            lon_scale = EARTH_M * max(math.cos(math.radians(self.origin[0])), 0.01)
            point = (self.origin[0] + math.degrees(north / lat_scale),
                     self.origin[1] + math.degrees(east / lon_scale))
            theta2 = theta + 0.001
            next_point = (
                self.origin[0] + math.degrees(
                    self.args.radius_m * math.sin(theta2) * math.cos(theta2) / lat_scale),
                self.origin[1] + math.degrees(
                    self.args.radius_m * math.sin(theta2) / lon_scale),
            )
            heading = bearing_deg(point, next_point)
        else:  # circle
            angle = math.degrees(self.distance / self.args.radius_m) % 360
            point = destination(self.origin, angle, self.args.radius_m)
            heading = (angle + 90) % 360

        if speed > 0.2:
            self.heading = heading
        return point, speed, self.heading


def send_and_check(sock, reader, payload):
    sock.sendall(payload)
    reply = reader.readline(64)
    if reply != b"OK\n":
        raise RuntimeError(f"ESP32 did not return OK; received {reply!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default=DEFAULT_HOST)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--lat", type=float, default=12.9716)
    parser.add_argument("--lon", type=float, default=77.5946)
    parser.add_argument("--heading", type=float, default=45.0)
    parser.add_argument("--count", type=int, default=120,
                        help="Moving samples; use 0 to run until Ctrl+C")
    parser.add_argument("--interval", type=float, default=1.0)
    parser.add_argument("--pattern", choices=("circle", "figure8", "straight", "route"),
                        default="circle")
    parser.add_argument("--route", default=None,
                        help="Custom route: 'lat,lon;lat,lon;lat,lon'")
    parser.add_argument("--radius-m", type=float, default=180.0)
    parser.add_argument("--profile", choices=("urban", "steady", "highway"),
                        default="urban")
    parser.add_argument("--speed-kmh", type=float, default=36.0)
    parser.add_argument("--accel-kmh-s", type=float, default=8.0)
    parser.add_argument("--accuracy-m", type=float, default=5.0)
    parser.add_argument("--age-ms", type=int, default=0)
    parser.add_argument("--timeout", type=float, default=4.0)
    parser.add_argument("--post-stop-samples", type=int, default=3,
                        help="Send stationary 0 km/h samples at end")
    args = parser.parse_args()

    if args.count < 0 or not 0.25 <= args.interval <= 4.0:
        parser.error("count must be >= 0 and interval must be 0.25..4 seconds")
    if not -90 <= args.lat <= 90 or not -180 <= args.lon <= 180:
        parser.error("Invalid starting latitude/longitude")
    if not 0 <= args.heading < 360:
        parser.error("heading must be in [0, 360)")
    if not 1 <= args.speed_kmh <= 360 or not 1 <= args.radius_m <= 10000:
        parser.error("speed-kmh must be 1..360 and radius-m 1..10000")
    if not 0.1 <= args.accel_kmh_s <= 100:
        parser.error("accel-kmh-s must be 0.1..100")
    if not 0 <= args.accuracy_m <= 1000 or not 0 <= args.age_ms <= 3000:
        parser.error("accuracy-m must be 0..1000 and age-ms 0..3000")
    if args.post_stop_samples < 0:
        parser.error("post-stop-samples cannot be negative")
    if args.route:
        try:
            parse_route(args.route)
        except argparse.ArgumentTypeError as exc:
            parser.error(str(exc))

    print("\n========== RIDECAST PRE-TEST ==========")
    print(f"ESP32 TCP       : {args.host}:{args.port}")
    print(f"Starting point  : {args.lat:.7f}, {args.lon:.7f}")
    print(f"Simulation      : {args.pattern} / {args.profile}")
    print(f"Speed target    : {args.speed_kmh:.1f} km/h")
    print(f"Sample interval : {args.interval:.2f} s")
    print("Data            : SYNTHETIC (not real GPS)")
    print("Windows Wi-Fi   : connect to Ridcast; use a static IP only if DHCP fails.")
    print("=======================================\n")

    simulator = Simulator(args)
    previous_speed = 0.0
    last_point = (args.lat, args.lon)
    last_heading = args.heading
    sent = 0
    moving_sent = 0
    bytes_sent = 0
    travelled = 0.0
    speed_total = 0.0
    max_speed = 0.0
    started = time.monotonic()
    last_tick = started

    try:
        print(f"[TCP] Connecting to {args.host}:{args.port} ...")
        with socket.create_connection((args.host, args.port), timeout=args.timeout) as sock:
            sock.settimeout(args.timeout)
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
            local_ip, local_port = sock.getsockname()
            print(f"[TCP] CONNECTED; Windows source IP = {local_ip}:{local_port}")
            print("[SIM] Sending movement. Press Ctrl+C to stop.\n")

            with sock.makefile("rb") as reader:
                index = 0
                while args.count == 0 or index < args.count:
                    tick = time.monotonic()
                    dt = args.interval if index == 0 else max(0.001, tick - last_tick)
                    elapsed = tick - started
                    point, speed, heading = simulator.next(
                        elapsed, previous_speed, dt
                    )

                    payload = location_line(
                        point[0], point[1], speed, heading,
                        args.accuracy_m, args.age_ms
                    )
                    send_and_check(sock, reader, payload)

                    sent += 1
                    moving_sent += 1
                    index += 1
                    bytes_sent += len(payload)
                    travelled += distance_m(last_point, point)
                    speed_total += speed
                    max_speed = max(max_speed, speed)
                    last_point = point
                    last_heading = heading
                    previous_speed = speed
                    last_tick = tick

                    print(
                        f"{index:04d}  lat={point[0]:.7f} lon={point[1]:.7f} "
                        f"speed={speed:5.1f} km/h heading={heading:6.1f} deg "
                        f"accuracy={args.accuracy_m:.1f} m -> OK"
                    )

                    if args.count == 0 or index < args.count:
                        wait = args.interval - (time.monotonic() - tick)
                        if wait > 0:
                            time.sleep(wait)

                if args.post_stop_samples:
                    print("\n[POST-TEST] Sending stationary 0 km/h samples...")
                    stop_payload = location_line(
                        last_point[0], last_point[1], 0, last_heading,
                        args.accuracy_m, args.age_ms
                    )
                    for n in range(args.post_stop_samples):
                        send_and_check(sock, reader, stop_payload)
                        sent += 1
                        bytes_sent += len(stop_payload)
                        print(
                            f"STOP {n + 1}/{args.post_stop_samples} "
                            f"at {last_point[0]:.7f},{last_point[1]:.7f} -> OK"
                        )
                        if n + 1 < args.post_stop_samples:
                            time.sleep(args.interval)

    except KeyboardInterrupt:
        print("\n[SIM] Stopped by user.")
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"\n[ERROR] {exc}", file=sys.stderr)
        print("[HINT] Check Windows IPv4, ESP32 AP address, TCP listener and STM32 PING.",
              file=sys.stderr)
        return 1

    duration = max(0.001, time.monotonic() - started)
    print("\n========== RIDECAST POST-TEST ==========")
    print(f"Accepted samples : {sent}")
    print(f"Moving samples   : {moving_sent}")
    print(f"Bytes sent       : {bytes_sent}")
    print(f"Elapsed          : {duration:.1f} s")
    print(f"Simulated travel : {travelled:.1f} m")
    print(f"Average speed    : {speed_total / max(1, moving_sent):.1f} km/h")
    print(f"Maximum speed    : {max_speed:.1f} km/h")
    print(f"Final position   : {last_point[0]:.7f}, {last_point[1]:.7f}")
    print("TCP session      : closed")
    print("========================================")
    print("\nAfter the demo, restore automatic IP/DNS (Admin PowerShell):")
    print('  netsh interface ipv4 set address name="Wi-Fi 3" source=dhcp')
    print('  netsh interface ipv4 set dnsservers name="Wi-Fi 3" source=dhcp')
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
