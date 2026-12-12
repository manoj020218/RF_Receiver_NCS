# Jenix Smart RF Nurse Call Receiver

ESP32-C3 firmware for a local-first EV1527/SRX882 nurse-call receiver with:

- persistent remote learning and active call recovery
- AP plus station Wi-Fi with local web UI
- BLE provisioning
- MQTT event and command transport
- ESP-NOW event transport
- local and cloud-triggered OTA

## Current build

- Board target: `esp32-c3-devkitm-1`
- Framework: `Arduino`
- Filesystem: `LittleFS`
- Partitions: dual OTA plus LittleFS from [partitions.csv](./partitions.csv)
- Firmware version: `0.1.0`

## Verified on this machine

- `pio run -e esp32-c3-supermini`
- `pio run -e esp32-c3-supermini -t uploadfs --upload-port COM9`
- `pio run -e esp32-c3-supermini -t upload --upload-port COM9`

Build size from the verified flash:

- RAM: `16.6%`
- Flash: `71.5%`

## Main runtime behavior

- RF button press from a learned remote creates or repeats an active call.
- Active calls are persisted and restored after reboot.
- Local web UI is served from LittleFS in AP mode or LAN mode.
- MQTT and ESP-NOW both publish shared system events for calls, remote additions, device online, and device health.
- OTA supports browser upload and queued HTTP download.

## Key docs

- [DELIVERY_HANDOFF.md](./DELIVERY_HANDOFF.md)
- [LOCAL_REST_API.md](./LOCAL_REST_API.md)
- [MQTT_API.md](./MQTT_API.md)
- [ESP_NOW_PROTOCOL.md](./ESP_NOW_PROTOCOL.md)
- [OTA.md](./OTA.md)
- [FIELD_INSTALLATION.md](./FIELD_INSTALLATION.md)
- [HW466AB_BRINGUP.md](./HW466AB_BRINGUP.md)
- [SECURITY.md](./SECURITY.md)
- [TROUBLESHOOTING.md](./TROUBLESHOOTING.md)
- [CHANGELOG.md](./CHANGELOG.md)

## Current gaps vs full product spec

- native unit tests are not running on this machine because PlatformIO `native` lacks a host `gcc/g++` toolchain
- local web authentication and CSRF protection are not implemented yet
- MQTT offline queueing is not implemented yet
- ESP-NOW currently transmits events only; receive-side workflows and acknowledgements are not implemented
- cloud OTA currently validates version and optional checksum, but not signed manifest policy
