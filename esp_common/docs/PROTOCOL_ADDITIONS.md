# Required shared protocol additions

The shared ESP code expects these message IDs to exist in
`common/rc_protocol.h`. Add them to the existing message-ID enum only if they
are not already present. Do not duplicate IDs or renumber existing messages.

```c
eRcMsgWifiApStarted          = 0x15,
eRcMsgWifiApStartFailed      = 0x16,
eRcMsgWifiClientAssociated   = 0x17,
eRcMsgWifiClientDisconnected = 0x18,
eRcMsgWifiDhcpAssigned       = 0x19,
eRcMsgWifiApStopped          = 0x1A,
```

The implementation deliberately reuses existing IDs for:
- `eRcMsgWifiStatus`
- `eRcMsgBleStatus`
- `eRcMsgConnected`
- `eRcMsgDisconnected`
- `eRcMsgSendData`
- `eRcMsgWifiGetConfig`
- `eRcMsgGetStatus`
- `eRcMsgPing` / `eRcMsgPong`

No new wire format is introduced. The H7 must decode the same frame format and
recognize the six Wi-Fi event IDs above.

The supplied `common/` contains header-only helpers. The existing map IDs
0x41–0x44 and RCM1/RCM2 formats are documented in [FINAL_INTEGRATION.md](FINAL_INTEGRATION.md).
