#!/usr/bin/env python3
"""
RideCast Windows Live Map Receiver

Recommended:
    python ridecast_windows_map.py --transport udp

Receives the ESP32-S3 UDP mirror:
    UDP broadcast port 4243
    Payload: LOC1,lat_e7,lon_e7,speed_cm_s,heading_cdeg,accuracy_cm,age_ms

Optional direct UART mode:
    python -m pip install pyserial
    python ridecast_windows_map.py --transport serial --serial-port COM5 --baud 921600

UART mode parses RideCast binary frames:
    version=1, type=DATA (2), message ID=0x40 (SendData),
    payload=ASCII LOC1 line, CRC-16/CCITT.

Simulation:
    python ridecast_windows_map.py --transport simulate

Open the dashboard at http://127.0.0.1:8080
"""

import argparse
import json
import math
import socket
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

STATE_LOCK = threading.Lock()
STATE = {
    "connected": False,
    "location": None,
    "track": [],
    "last_packet_time": None,
    "source": None,
}

MAX_TRACK_POINTS = 1500
RC_VERSION = 1
RC_TYPE_DATA = 2
RC_MSG_SEND_DATA = 0x40
RC_FIXED_LEN = 7
RC_CRC_LEN = 2
RC_MAX_PAYLOAD = 4096


def parse_loc1(payload):
    """Parse one LOC1 line into human-readable location fields."""
    if isinstance(payload, bytes):
        try:
            payload = payload.decode("ascii", errors="strict")
        except UnicodeDecodeError:
            return None

    text = payload.strip().replace("\x00", "")
    fields = text.split(",")

    if len(fields) != 7 or fields[0] != "LOC1":
        return None

    try:
        lat_e7, lon_e7, speed_cm_s, heading_cdeg, accuracy_cm, age_ms = (
            int(value, 10) for value in fields[1:]
        )
    except ValueError:
        return None

    if not (-900000000 <= lat_e7 <= 900000000):
        return None
    if not (-1800000000 <= lon_e7 <= 1800000000):
        return None
    if not (0 <= speed_cm_s <= 10000):
        return None
    if not (0 <= heading_cdeg <= 35999):
        return None
    if not (0 <= accuracy_cm <= 100000):
        return None
    if not (0 <= age_ms <= 3000):
        return None

    return {
        "lat": lat_e7 / 10_000_000.0,
        "lon": lon_e7 / 10_000_000.0,
        "speed_cm_s": speed_cm_s,
        "speed_kmh": speed_cm_s * 0.036,
        "heading_deg": heading_cdeg / 100.0,
        "accuracy_m": accuracy_cm / 100.0,
        "age_ms": age_ms,
        "raw": text,
    }


def publish_location(location, source):
    """Publish latest fix and retain a bounded route history."""
    if location is None:
        return

    now = time.time()
    point = {
        "lat": location["lat"],
        "lon": location["lon"],
        "time": now,
    }

    with STATE_LOCK:
        STATE["connected"] = True
        STATE["location"] = location
        STATE["last_packet_time"] = now
        STATE["source"] = source
        STATE["track"].append(point)

        if len(STATE["track"]) > MAX_TRACK_POINTS:
            del STATE["track"][:-MAX_TRACK_POINTS]

    print(
        f"[{source}] lat={location['lat']:.7f} "
        f"lon={location['lon']:.7f} "
        f"speed={location['speed_kmh']:.1f}km/h "
        f"heading={location['heading_deg']:.1f}deg "
        f"accuracy={location['accuracy_m']:.1f}m"
    )


def udp_receiver(udp_port):
    """Receive raw LOC1 datagrams broadcast by the ESP32."""
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)

    try:
        sock.bind(("", udp_port))
    except OSError as exc:
        print(f"[UDP] Cannot bind port {udp_port}: {exc}")
        print("[UDP] Check whether another program is already using this port.")
        return

    sock.settimeout(1.0)
    print(f"[UDP] Listening on 0.0.0.0:{udp_port}")
    print("[UDP] Waiting for ESP32 broadcast packets...")

    while True:
        try:
            data, address = sock.recvfrom(2048)
        except socket.timeout:
            continue
        except OSError as exc:
            print(f"[UDP] Receive error: {exc}")
            time.sleep(1)
            continue

        location = parse_loc1(data)
        if location is None:
            print(f"[UDP] Ignored invalid packet from {address[0]}: {data[:100]!r}")
            continue

        publish_location(location, "ESP32 UDP")


def crc16_ccitt(data):
    """RideCast CRC-16/CCITT: polynomial 0x1021, initial value 0xFFFF."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def extract_ridecast_frames(buffer):
    """
    Extract complete valid RideCast frames from a mutable bytearray.
    Yields (message_type, message_id, payload).
    """
    while len(buffer) >= RC_FIXED_LEN + RC_CRC_LEN:
        header = buffer[0]
        version = (header >> 6) & 0x03
        message_type = (header >> 4) & 0x03
        flags = header & 0x0F

        if version != RC_VERSION or flags != 0:
            del buffer[0]
            continue

        payload_len = int.from_bytes(buffer[5:7], "big")
        if payload_len > RC_MAX_PAYLOAD:
            del buffer[0]
            continue

        frame_len = RC_FIXED_LEN + payload_len + RC_CRC_LEN
        if len(buffer) < frame_len:
            return

        frame = bytes(buffer[:frame_len])
        received_crc = int.from_bytes(frame[-2:], "big")
        calculated_crc = crc16_ccitt(frame[:-2])

        if received_crc != calculated_crc:
            del buffer[0]
            continue

        message_id = frame[1]
        payload = frame[RC_FIXED_LEN:-RC_CRC_LEN]
        del buffer[:frame_len]

        yield message_type, message_id, payload


def serial_receiver(port, baud):
    """Receive RideCast binary frames from ESP32 UART1 through a 3.3V USB-UART adapter."""
    try:
        import serial
    except ImportError:
        print("[SERIAL] pyserial is missing.")
        print("[SERIAL] Install it with: python -m pip install pyserial")
        return

    print(f"[SERIAL] Opening {port} at {baud} baud...")
    try:
        ser = serial.Serial(port=port, baudrate=baud, timeout=0.2)
    except Exception as exc:
        print(f"[SERIAL] Cannot open {port}: {exc}")
        return

    print("[SERIAL] Listening for RideCast DATA / SendData frames...")
    buffer = bytearray()

    try:
        while True:
            chunk = ser.read(512)
            if not chunk:
                continue

            buffer.extend(chunk)

            # Bound memory if the stream is noisy or the baud/port is wrong.
            if len(buffer) > 16384:
                del buffer[:-RC_FIXED_LEN]

            for message_type, message_id, payload in extract_ridecast_frames(buffer):
                if message_type != RC_TYPE_DATA or message_id != RC_MSG_SEND_DATA:
                    continue

                location = parse_loc1(payload)
                if location is not None:
                    publish_location(location, f"UART {port}")
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()


def simulation_receiver():
    """Generate a clearly labelled moving synthetic track for UI testing."""
    print("[SIM] Synthetic location mode. This is NOT real GPS.")
    base_lat = 17.4373728
    base_lon = 78.3665296
    tick = 0

    while True:
        angle = tick * 0.10
        lat = base_lat + math.sin(angle) * 0.00045
        lon = base_lon + math.cos(angle) * 0.00045
        heading = (math.degrees(angle) + 90.0) % 360.0

        loc = {
            "lat": lat,
            "lon": lon,
            "speed_cm_s": 350,
            "speed_kmh": 350 * 0.036,
            "heading_deg": heading,
            "accuracy_m": 3.0,
            "age_ms": 40,
            "raw": "SIMULATED",
        }
        publish_location(loc, "SIMULATION")
        tick += 1
        time.sleep(1.0)


HTML_PAGE = r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RideCast Live Map</title>
<link rel="stylesheet"
 href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css"
 onerror="document.documentElement.dataset.leafletCss='failed'">
<style>
:root { color-scheme: dark; font-family: Segoe UI, Arial, sans-serif; }
* { box-sizing: border-box; }
body { margin: 0; background: #101820; color: #edf3f7; }
header { display:flex; align-items:center; justify-content:space-between;
         gap:16px; padding:14px 20px; background:#17232d; border-bottom:1px solid #30404d; }
.brand { font-size:20px; font-weight:700; letter-spacing:.3px; }
.sub { color:#9fb0bd; font-size:12px; margin-top:3px; }
.pill { padding:7px 12px; border-radius:20px; font-size:12px; font-weight:700;
        background:#5a3b16; color:#ffd28a; white-space:nowrap; }
.pill.live { background:#123f31; color:#8af0c2; }
.pill.stale { background:#49351b; color:#ffd28a; }
main { display:grid; grid-template-columns:minmax(0,1fr) 300px; gap:14px;
       padding:14px; height:calc(100vh - 66px); min-height:480px; }
.map-wrap { position:relative; min-height:420px; border:1px solid #344653;
            border-radius:12px; overflow:hidden; background:#dce5df; }
#map, #offline { position:absolute; inset:0; width:100%; height:100%; }
#offline { display:none; background:#e7ece7; }
.map-label { position:absolute; z-index:800; left:12px; top:12px; padding:7px 10px;
             background:#17232ddd; color:white; border-radius:8px; font-size:12px; }
.panel { display:flex; flex-direction:column; gap:10px; overflow:auto; }
.card { background:#17232d; border:1px solid #30404d; border-radius:10px; padding:13px; }
.card .label { color:#9fb0bd; font-size:11px; text-transform:uppercase; letter-spacing:.7px; }
.card .value { font-size:21px; font-weight:650; margin-top:6px; overflow-wrap:anywhere; }
.card .unit { color:#9fb0bd; font-size:12px; margin-left:4px; }
.two { display:grid; grid-template-columns:1fr 1fr; gap:10px; }
.note { color:#9fb0bd; font-size:12px; line-height:1.5; }
#raw { font-family:Consolas,monospace; font-size:11px; color:#a8bbc8; overflow-wrap:anywhere; }
@media(max-width:850px) {
  main { grid-template-columns:1fr; height:auto; }
  .map-wrap { height:58vh; }
  .panel { display:grid; grid-template-columns:1fr 1fr; }
  .note-card { grid-column:1/-1; }
}
</style>
</head>
<body>
<header>
  <div>
    <div class="brand">RideCast <span style="color:#71d7b0">LIVE MAP</span></div>
    <div class="sub">Android GPS → ESP32-S3 → Windows</div>
  </div>
  <div id="status" class="pill">WAITING FOR GPS</div>
</header>

<main>
  <section class="map-wrap">
    <div id="map"></div>
    <canvas id="offline"></canvas>
    <div id="mapmode" class="map-label">Loading street map…</div>
  </section>

  <aside class="panel">
    <div class="two">
      <div class="card">
        <div class="label">Speed</div>
        <div class="value"><span id="speed">--</span><span class="unit">km/h</span></div>
      </div>
      <div class="card">
        <div class="label">Heading</div>
        <div class="value"><span id="heading">--</span><span class="unit">°</span></div>
      </div>
    </div>
    <div class="card">
      <div class="label">Latitude</div>
      <div class="value" id="lat">--</div>
    </div>
    <div class="card">
      <div class="label">Longitude</div>
      <div class="value" id="lon">--</div>
    </div>
    <div class="two">
      <div class="card">
        <div class="label">GPS accuracy</div>
        <div class="value"><span id="accuracy">--</span><span class="unit">m</span></div>
      </div>
      <div class="card">
        <div class="label">GPS age</div>
        <div class="value"><span id="gpsage">--</span><span class="unit">ms</span></div>
      </div>
    </div>
    <div class="card">
      <div class="label">Transport</div>
      <div class="value" style="font-size:16px" id="source">Waiting</div>
      <div class="note" id="packetage">No packets received yet</div>
    </div>
    <div class="card note-card">
      <div class="label">Receiver</div>
      <div class="note">Python local dashboard · UDP 4243 or UART1 · Refreshes automatically</div>
      <div id="raw" style="margin-top:10px">Waiting for LOC1…</div>
    </div>
  </aside>
</main>

<script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"
 onerror="document.documentElement.dataset.leafletJs='failed'"></script>
<script>
let map = null, marker = null, accuracyCircle = null, routeLine = null;
let tileLoaded = false, tileErrors = 0, offlineMode = false;
let track = [];
const mapDiv = document.getElementById('map');
const canvas = document.getElementById('offline');
const ctx = canvas.getContext('2d');

function useOfflineMap(reason) {
  if (offlineMode) return;
  offlineMode = true;
  mapDiv.style.display = 'none';
  canvas.style.display = 'block';
  document.getElementById('mapmode').textContent =
    'OFFLINE SCHEMATIC · ' + (reason || 'map tiles unavailable');
  drawOffline();
}

function initMap() {
  if (typeof L === 'undefined') {
    useOfflineMap('no internet / Leaflet unavailable');
    return;
  }

  map = L.map('map', { zoomControl: true }).setView([17.43737, 78.36653], 15);
  const tiles = L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19,
    attribution: '&copy; OpenStreetMap contributors'
  });
  tiles.on('tileload', () => { tileLoaded = true; });
  tiles.on('tileerror', () => {
    tileErrors++;
    if (tileErrors >= 5 && !tileLoaded) useOfflineMap('street tiles blocked');
  });
  tiles.addTo(map);

  marker = L.circleMarker([17.43737, 78.36653], {
    radius: 9, color: '#ffffff', weight: 3, fillColor: '#087fce', fillOpacity: 1
  }).addTo(map);
  marker.bindPopup('RideCast live GPS');
  accuracyCircle = L.circle([17.43737, 78.36653], {
    radius: 3, color: '#087fce', weight: 1, fillOpacity: 0.10
  }).addTo(map);
  routeLine = L.polyline([], { color: '#087fce', weight: 5, opacity: 0.85 }).addTo(map);

  setTimeout(() => {
    if (!tileLoaded) useOfflineMap('street tiles unavailable / no internet');
  }, 8000);
}

function drawOffline() {
  if (!offlineMode) return;
  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  canvas.width = Math.max(1, Math.floor(rect.width * dpr));
  canvas.height = Math.max(1, Math.floor(rect.height * dpr));
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  const w = rect.width, h = rect.height;

  ctx.fillStyle = '#e7ece7'; ctx.fillRect(0, 0, w, h);
  ctx.strokeStyle = '#d0d9d2'; ctx.lineWidth = 1;
  for (let x = 0; x < w; x += 42) {
    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke();
  }
  for (let y = 0; y < h; y += 42) {
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke();
  }

  // Schematic streets (not geographic road data).
  ctx.strokeStyle = '#ffffff'; ctx.lineWidth = 12;
  for (let y = 65; y < h; y += 145) {
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y - 35); ctx.stroke();
  }
  for (let x = 70; x < w; x += 180) {
    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x + 35, h); ctx.stroke();
  }
  ctx.strokeStyle = '#c4cec7'; ctx.lineWidth = 1;
  ctx.strokeRect(0, 0, w, h);

  if (!track.length) {
    ctx.fillStyle = '#243746'; ctx.font = '16px Segoe UI';
    ctx.fillText('Waiting for GPS packets…', 24, 38);
    return;
  }

  const lats = track.map(p => p.lat), lons = track.map(p => p.lon);
  let minLat = Math.min(...lats), maxLat = Math.max(...lats);
  let minLon = Math.min(...lons), maxLon = Math.max(...lons);
  if (maxLat - minLat < 0.00015) { minLat -= 0.00015; maxLat += 0.00015; }
  if (maxLon - minLon < 0.00015) { minLon -= 0.00015; maxLon += 0.00015; }
  const pad = 55;
  const xy = p => ({
    x: pad + ((p.lon - minLon) / (maxLon - minLon)) * (w - 2 * pad),
    y: h - pad - ((p.lat - minLat) / (maxLat - minLat)) * (h - 2 * pad)
  });

  if (track.length > 1) {
    ctx.beginPath();
    track.forEach((p, i) => {
      const q = xy(p);
      if (i === 0) ctx.moveTo(q.x, q.y); else ctx.lineTo(q.x, q.y);
    });
    ctx.strokeStyle = '#087fce'; ctx.lineWidth = 5;
    ctx.lineJoin = 'round'; ctx.lineCap = 'round'; ctx.stroke();
  }

  const last = xy(track[track.length - 1]);
  ctx.beginPath(); ctx.arc(last.x, last.y, 11, 0, Math.PI * 2);
  ctx.fillStyle = '#087fce'; ctx.fill();
  ctx.lineWidth = 4; ctx.strokeStyle = '#ffffff'; ctx.stroke();
  ctx.fillStyle = '#243746'; ctx.font = 'bold 13px Segoe UI';
  ctx.fillText('Current location', Math.min(last.x + 16, w - 125), Math.max(22, last.y - 15));
}

function setText(id, value) {
  document.getElementById(id).textContent = value;
}

async function refresh() {
  try {
    const response = await fetch('/api/location', { cache: 'no-store' });
    const data = await response.json();

    if (!data.location) {
      setText('status', 'WAITING FOR GPS');
      return;
    }

    const p = data.location;
    const age = data.packet_age_s == null ? 999 : data.packet_age_s;
    const isLive = age < 3.0;

    const status = document.getElementById('status');
    status.textContent = isLive ? 'LIVE GPS' : 'GPS STALE';
    status.className = 'pill ' + (isLive ? 'live' : 'stale');

    setText('speed', p.speed_kmh.toFixed(1));
    setText('heading', p.heading_deg.toFixed(1));
    setText('lat', p.lat.toFixed(7));
    setText('lon', p.lon.toFixed(7));
    setText('accuracy', p.accuracy_m.toFixed(1));
    setText('gpsage', p.age_ms);
    setText('source', data.source || 'Unknown');
    setText('packetage', 'Last Windows packet: ' + age.toFixed(1) + ' seconds ago');
    setText('raw', p.raw || '');

    track = data.track || [];

    if (!offlineMode && map && marker) {
      const position = [p.lat, p.lon];
      marker.setLatLng(position);
      accuracyCircle.setLatLng(position);
      accuracyCircle.setRadius(Math.max(3, p.accuracy_m));
      routeLine.setLatLngs(track.map(q => [q.lat, q.lon]));
      if (track.length === 1) map.setView(position, 17);
      else map.panTo(position, { animate: true, duration: 0.4 });
    } else {
      drawOffline();
    }
  } catch (error) {
    setText('status', 'DASHBOARD ERROR');
    setText('packetage', String(error));
  }
}

initMap();
setInterval(refresh, 1000);
refresh();
window.addEventListener('resize', drawOffline);
</script>
</body>
</html>
"""


class DashboardHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/" or self.path.startswith("/index.html"):
            body = HTML_PAGE.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
            return

        if self.path.startswith("/api/location"):
            with STATE_LOCK:
                location = STATE["location"]
                last_packet_time = STATE["last_packet_time"]
                source = STATE["source"]
                track = list(STATE["track"])

            packet_age = None
            if last_packet_time is not None:
                packet_age = max(0.0, time.time() - last_packet_time)

            response = {
                "location": location,
                "packet_age_s": packet_age,
                "source": source,
                "track": track,
            }
            body = json.dumps(response).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
            return

        self.send_error(404)

    def log_message(self, fmt, *args):
        # Keep the terminal focused on GPS receiver messages.
        return


def main():
    parser = argparse.ArgumentParser(description="RideCast Windows Live Map Receiver")
    parser.add_argument(
        "--transport",
        choices=("udp", "serial", "simulate"),
        default="udp",
        help="udp is recommended; serial requires a 3.3V USB-UART adapter",
    )
    parser.add_argument("--udp-port", type=int, default=4243)
    parser.add_argument("--serial-port", default="COM5")
    parser.add_argument("--baud", type=int, default=921600)
    parser.add_argument("--http-port", type=int, default=8080)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()

    if args.transport == "udp":
        receiver = threading.Thread(
            target=udp_receiver, args=(args.udp_port,), daemon=True
        )
    elif args.transport == "serial":
        receiver = threading.Thread(
            target=serial_receiver, args=(args.serial_port, args.baud), daemon=True
        )
    else:
        receiver = threading.Thread(target=simulation_receiver, daemon=True)

    receiver.start()

    server = ThreadingHTTPServer(("127.0.0.1", args.http_port), DashboardHandler)
    url = f"http://127.0.0.1:{args.http_port}"

    print()
    print("RideCast Windows Live Map")
    print(f"Dashboard: {url}")
    print(f"Transport: {args.transport}")
    if args.transport == "udp":
        print(f"UDP listen port: {args.udp_port}")
    elif args.transport == "serial":
        print(f"Serial: {args.serial_port} @ {args.baud}")
    print("Press Ctrl+C to stop.")
    print()

    if not args.no_browser:
        threading.Timer(1.0, lambda: webbrowser.open(url)).start()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[HTTP] Shutting down...")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
