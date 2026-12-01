# RideCast Windows Live Map Dashboard

A lightweight Windows receiver and browser dashboard for RideCast GPS telemetry.

The dashboard can receive location data from the ESP32-S3 over UDP, read RideCast binary frames directly from a UART adapter, or generate a synthetic route for a demo.

## Features

- Live latitude and longitude
- Speed in km/h
- Heading in degrees
- GPS accuracy and location age
- Moving map marker and route history
- Live/stale GPS indication
- UDP receiver for the ESP32-S3 Windows mirror
- Optional direct UART receiver
- Synthetic moving-location mode for testing the dashboard without hardware
- Offline schematic display when online map tiles are unavailable

> **Map provider:** The current dashboard uses Leaflet with OpenStreetMap tiles. It is not Google Maps. Real street tiles require Windows to have internet access. If tiles cannot be loaded, the dashboard switches to a schematic map; the GPS marker and telemetry can still be tested.

---

## 1. System architecture

### Recommended demo path: UDP

```text
Android phone (real GPS)
        |
        | Wi-Fi / TCP 4242
        | LOC1 messages
        v
ESP32-S3
        |
        +---- UART1, 921600 baud ----> STM32H7
        |
        +---- UDP broadcast, port 4243 ----> Windows Python receiver
                                                   |
                                                   +--> Browser dashboard
                                                        http://127.0.0.1:8080
```

The Windows dashboard does not need the STM32H7 when using UDP. The ESP32-S3 firmware must independently mirror each accepted location sample to UDP port `4243`.

The ESP32-S3 should also continue accepting Android TCP location connections and returning `OK` acknowledgements when the STM32H7 is disconnected. That behaviour is implemented in ESP32 firmware, not by this Windows script.

### Optional direct UART path

```text
ESP32-S3 UART1 TX (GPIO17)
        |
        v
3.3 V USB-to-UART adapter RX
        |
        v
Windows COM port
        |
        v
Python UART receiver --> Browser dashboard
```

Use direct UART mode only if you have a suitable 3.3 V USB-to-UART adapter and the UART stream contains RideCast binary `DATA / SendData` frames with an ASCII `LOC1` payload.

---

## 2. Requirements

### Required for UDP and simulation modes

- Windows 10 or Windows 11
- Python 3.10 or newer
- The `ridecast_windows_map.py` script

No third-party Python packages are required for UDP or simulation mode.

### Additional requirement for direct UART mode

Install PySerial:

```powershell
python -m pip install pyserial
```

---

## 3. Project placement

Place the script in the RideCast project root, for example:

```text
C:\Users\ragha\workspace\navyantra\zephyr_ridecast\
    ridecast_windows_map.py
    esp32s3\
    stm32h7\
```

Open PowerShell in that folder:

```powershell
cd C:\Users\ragha\workspace\navyantra\zephyr_ridecast
```

---

## 4. First run: simulate a moving GPS position

Start the dashboard without connecting the ESP32:

```powershell
python .\ridecast_windows_map.py --transport simulate
```

The script will:

1. Generate a synthetic moving location approximately once per second.
2. Start the local HTTP dashboard.
3. Open the browser at `http://127.0.0.1:8080`.
4. Update the marker, route, speed, heading and telemetry.

The simulated coordinates are test data, **not your phone's GPS location**.

Stop the program with `Ctrl+C`.

If the browser does not open automatically, open this address manually:

```text
http://127.0.0.1:8080
```

---

## 5. Recommended run: receive real ESP32 UDP packets

### 5.1 Prepare the ESP32-S3

Flash ESP32-S3 firmware that:

- Starts its Wi-Fi access point at `192.168.4.1`.
- Runs the DHCP server for Wi-Fi clients.
- Receives Android location data on TCP port `4242`.
- Parses the existing `LOC1` message.
- Sends `OK\n` to the Android client for accepted location samples.
- Mirrors each accepted location as a UDP broadcast to port `4243`.
- Does not require an STM32H7 heartbeat before accepting phone GPS data.

The Windows script cannot create the ESP32 UDP mirror by itself. If the ESP32 does not transmit UDP packets, the dashboard will remain at **WAITING FOR GPS**.

### 5.2 Connect Windows to the ESP32 access point

Connect the Windows external Wi-Fi adapter to the ESP32 access point, for example `Ridcast`.

Set the Windows Wi-Fi adapter to DHCP:

```powershell
netsh interface ipv4 set address name="Wi-Fi 3" source=dhcp
netsh interface ipv4 set dnsservers name="Wi-Fi 3" source=dhcp
```

Replace `Wi-Fi 3` if your adapter has a different interface name.

Check the assigned address:

```powershell
ipconfig
```

The Windows Wi-Fi adapter should receive an address in the ESP32 AP subnet, normally `192.168.4.x`, with gateway `192.168.4.1`.

An address beginning with `169.254` means Windows did not receive a DHCP lease. Resolve DHCP/connectivity before expecting UDP broadcast packets.

### 5.3 Connect the Android phone

- Connect the phone to the same `Ridcast` Wi-Fi access point.
- Set the phone's Wi-Fi IP assignment to **DHCP**.
- Start RideCast GPS Sender.
- Grant precise location permission.
- Start GPS sending.

The phone and Windows PC must be connected to the same ESP32 access point/subnet.

### 5.4 Start the Windows receiver

```powershell
python .\ridecast_windows_map.py --transport udp
```

Expected startup output:

```text
RideCast Windows Live Map
Dashboard: http://127.0.0.1:8080
Transport: udp

[UDP] Listening on 0.0.0.0:4243
[UDP] Waiting for ESP32 broadcast packets...
```

When valid packets arrive, the terminal should print lines similar to:

```text
[ESP32 UDP] lat=17.4373728 lon=78.3665296 speed=0.0km/h heading=0.0deg accuracy=3.0m
```

The example coordinates above are illustrative. Actual values will come from the phone.

Open the dashboard:

```text
http://127.0.0.1:8080
```

The browser polls the local Python dashboard once per second.

### 5.5 Windows Firewall

If packets do not arrive:

1. Allow Python through Windows Defender Firewall on the network profile being used.
2. Make sure the network is configured as Private if appropriate for your trusted demo network.
3. Check that UDP port `4243` is not blocked.
4. Confirm that ESP32 is actually broadcasting to the Wi-Fi subnet broadcast address.
5. Confirm that the ESP32 and Windows are on the same AP/subnet.

Do not disable Windows Firewall globally as a troubleshooting shortcut.

---

## 6. Direct UART mode (optional)

Use this mode only when Windows has a physical serial connection to the ESP32 UART output.

### Wiring

For receive-only monitoring:

| ESP32-S3 | USB-to-UART adapter |
|---|---|
| GPIO17 / UART1 TX | RX |
| GND | GND |

Use a **3.3 V logic-level** USB-to-UART adapter. Do not connect the adapter's 5 V output to an ESP32 GPIO. The adapter TX pin is not required for receive-only monitoring.

If UART1 is already connected to the STM32H7, do not connect another transmitter to the same line. A receive-only adapter may monitor the TX line if the electrical wiring and grounding are appropriate. Otherwise disconnect the H7 or use a separate ESP32 output intended for monitoring.

### Find the COM port

Open Windows Device Manager and expand **Ports (COM & LPT)**.

For example, if the adapter appears as `COM5`, run:

```powershell
python -m pip install pyserial
python .\ridecast_windows_map.py --transport serial --serial-port COM5 --baud 921600
```

Replace `COM5` with the actual port.

The current serial parser expects:

- RideCast protocol version `1`
- Flags `0`
- Message type `DATA` (`2`)
- Message ID `0x40` (`SendData`)
- ASCII `LOC1` text in the payload
- CRC-16/CCITT with polynomial `0x1021` and initial value `0xFFFF`

If your firmware uses a different message ID, payload format, header layout or CRC, the serial parser must be updated to match the actual protocol.

---

## 7. LOC1 message format

The receiver expects one ASCII line or UDP datagram in this format:

```text
LOC1,lat_e7,lon_e7,speed_cm_s,heading_cdeg,accuracy_cm,age_ms
```

Example:

```text
LOC1,174373728,783665296,0,0,300,51
```

| Field | Meaning | Unit / scale |
|---|---|---|
| `lat_e7` | Latitude | Degrees × 10,000,000 |
| `lon_e7` | Longitude | Degrees × 10,000,000 |
| `speed_cm_s` | Speed | Centimetres per second |
| `heading_cdeg` | Heading | Degrees × 100 |
| `accuracy_cm` | Horizontal accuracy | Centimetres |
| `age_ms` | Age of location fix | Milliseconds |

The dashboard converts:
- Latitude and longitude to decimal degrees.
- Speed from cm/s to km/h.
- Heading from centidegrees to degrees.
- Accuracy from centimetres to metres.

The parser validates field count, integer encoding and field ranges before accepting a sample.

---

## 8. Command-line options

Show all options:

```powershell
python .\ridecast_windows_map.py --help
```

| Option | Default | Description |
|---|---:|---|
| `--transport` | `udp` | `udp`, `serial` or `simulate` |
| `--udp-port` | `4243` | UDP receive port |
| `--serial-port` | `COM5` | Serial COM port |
| `--baud` | `921600` | Serial baud rate |
| `--http-port` | `8080` | Local dashboard HTTP port |
| `--no-browser` | Off | Do not open browser automatically |

Examples:

```powershell
# ESP32 UDP receiver
python .\ridecast_windows_map.py --transport udp

# UDP on another port
python .\ridecast_windows_map.py --transport udp --udp-port 4243

# Synthetic route
python .\ridecast_windows_map.py --transport simulate

# Direct UART
python .\ridecast_windows_map.py --transport serial --serial-port COM5 --baud 921600

# Use a different local dashboard port
python .\ridecast_windows_map.py --transport udp --http-port 8090

# Start without opening a browser
python .\ridecast_windows_map.py --transport udp --no-browser
```

---

## 9. Map and internet behaviour

The dashboard uses:

- Leaflet JavaScript from the unpkg CDN.
- OpenStreetMap standard tile servers for street-map imagery.

A working internet connection is required to download the Leaflet library and map tiles.

If those resources cannot be loaded, the dashboard switches to a locally drawn schematic map. The schematic is only a visual test surface; its lines are **not real roads and are not geographically accurate**.

The ESP32 `Ridcast` access point is a local network and does not automatically provide internet access. If Windows is connected only to `Ridcast`, online map tiles may not load.

Possible demo arrangements:

- Use a second internet connection, such as Ethernet or another Wi-Fi adapter, while the external Wi-Fi adapter remains connected to `Ridcast`.
- Use the offline schematic mode to validate GPS reception and marker movement.
- Integrate a separately configured Google Maps JavaScript API later if Google Maps is specifically required.

Do not download or transfer map tiles to the ESP32 or STM32H7 for this Windows demo.

---

## 10. Troubleshooting

### Dashboard says `WAITING FOR GPS`

- Confirm the Python terminal says it is listening on UDP port `4243`.
- Confirm Android is sending GPS to ESP32 TCP port `4242`.
- Confirm ESP32 sends a UDP broadcast for each accepted LOC1 sample.
- Confirm Windows and Android are connected to the same ESP32 AP.
- Check Windows Firewall.
- Confirm the UDP datagram contains the expected ASCII LOC1 format.

### Windows has a `169.254.x.x` address

Windows did not receive a DHCP lease.

- Confirm ESP32 DHCP server is running.
- Reconnect Wi-Fi.
- Set the Windows adapter to DHCP.
- Check the ESP32 AP address and DHCP pool.
- Do not use the `169.254.x.x` address as the ESP32 destination.

### Android connects to TCP but Windows receives no UDP

TCP and UDP are separate links. A successful Android TCP connection does not prove that the ESP32 UDP mirror is working.

Check the ESP32 UDP send code and its return value. Confirm it uses the correct destination/broadcast address and port `4243`.

### UDP port is already in use

Start the script with another port only if the ESP32 firmware is configured to send to the same port:

```powershell
python .\ridecast_windows_map.py --transport udp --udp-port 4244
```

The ESP32 destination port must also be changed to `4244`.

### Map is schematic instead of street map

The map tile or Leaflet CDN request could not complete. Check internet access from Windows. GPS reception can still work independently of street-map availability.

### UART mode receives no location

- Check the COM port.
- Check 921600 baud.
- Check common ground and 3.3 V logic.
- Check GPIO17 is connected to adapter RX.
- Confirm the ESP32 is transmitting the expected RideCast `SendData` frame.
- Confirm the payload is an ASCII LOC1 line and CRC/header format matches this parser.

### Dashboard port is already in use

Use another HTTP port:

```powershell
python .\ridecast_windows_map.py --transport udp --http-port 8090
```

Then open:

```text
http://127.0.0.1:8090
```

---

## 11. Current scope and limitations

This is the first Windows live-map receiver/demo.

Included:
- UDP LOC1 receiver
- Optional RideCast UART frame receiver
- Synthetic location generator
- Local browser dashboard
- Live telemetry and route history
- Basic stale-packet indication
- Offline schematic fallback

Not included:
- Google Maps API integration
- Turn-by-turn navigation or route matching
- Road-snapped GPS traces
- Offline geographic map database
- Map tile downloading/transferring to embedded boards
- Windows-to-STM32 UART emulation

The UDP demo depends on the ESP32 firmware actually sending the UDP mirror. The script does not configure or flash the ESP32.

---

## 12. Stop the dashboard

Return to the PowerShell window running the script and press:

```text
Ctrl+C
```

This stops the receiver and local web server.
