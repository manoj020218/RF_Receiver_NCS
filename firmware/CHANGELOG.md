# Changelog

## 2026-07-13

- switched the firmware baseline to PlatformIO plus Arduino for reliable ESP32-C3 builds on this machine
- added boot, identity, storage, RF decoding, remote learning, and active call persistence foundations
- added AP plus station Wi-Fi, mDNS, and local web UI
- added BLE provisioning
- added MQTT state, event, command, and OTA acknowledgement handling
- added ESP-NOW event transport with versioned CRC-protected packets
- added local upload OTA and queued cloud OTA
- flashed LittleFS and firmware successfully to the connected ESP32-C3 on `COM9`

Known remaining work:

- local auth and full hardening
- MQTT offline persistence
- signed OTA manifest validation
- richer diagnostics and automated tests
