# Architecture

```mermaid
flowchart TD
  UI[Compose: Home / Connect / Activity / Settings] --> VM[RideCastViewModel]
  VM --> DS[DataStore settings]
  VM --> FGS[GpsTcpService]
  FGS --> GPS[Fused GPS manager]
  FGS --> WIFI[Wi-Fi route manager]
  GPS --> LOC[LOC1 encoder]
  LOC --> TCP[Wi-Fi-bound TCP client]
  WIFI --> TCP
  TCP <-->|LOC1 / OK| ESP[ESP32 / ESP32-S3]
  ESP --> STM[STM32 telemetry / Windows map path]
  FGS --> STATE[StateFlow repository]
  STATE --> UI
  FGS --> NOTIF[Foreground notification]
```

The Activity asks for permissions and launches service. Service owns one session and one TCP connection, and it uses a coroutine on the main dispatcher for coordination and Dispatchers.IO for blocking sockets. GPS uses elapsed realtime, not wall time, to determine freshness. StateFlow is process-local; UI does not own the connection. DataStore persists user settings. Stop closes socket, unregisters location updates and cancels the session. No automatic restart after kill.

## State transitions

Idle → Waiting for Wi-Fi → TCP connecting → Connected (waiting for GPS) → streaming after fresh fix and OK. On missing ACK, close TCP → retry (or stop if retry disabled). On Wi-Fi loss, close TCP → wait for local route. On stale GPS, keep TCP but suppress location sends and mark the fix stale. New session resets counters. Current connection ACK is cleared when socket is lost. Phone-to-ESP ACK is not a downstream delivery receipt.

## Legacy protocol contract

See README. Keep LOC1 framing stable until firmware and Windows consumers explicitly negotiate a new version. No timestamp, sequence number, validity bitmap, encryption, BLE transport or map data added in v1.0.
