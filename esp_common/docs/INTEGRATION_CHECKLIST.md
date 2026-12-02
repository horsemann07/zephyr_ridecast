# Integration checklist

- Back up/commit old applications and build helper.
- Copy the new esp_common application and build.py into project root.
- Keep existing common protocol headers and confirm the six Wi-Fi IDs.
- Preserve actual SSID/PSK and board-specific configuration.
- Migrate verified Heltec UART overlay and board-specific settings.
- Build each target with --pristine; verify UART, DHCP, TCP ACK and UDP.
- Update VS Code launch paths, scripts and docs referencing old apps.
- Remove legacy app directories only after all required tests pass.
