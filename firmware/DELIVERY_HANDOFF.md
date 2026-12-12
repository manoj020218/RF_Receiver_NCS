# Delivery Handoff

Date: `2026-07-18`

This note is the handoff for the current deliverable firmware image for the Smart RF receiver based on `ESP32-C3 + SRX882S`.

Use this document first when handing the device to field install, hardware assembly, platform app, or VPS teams.

## Delivered firmware profile

- PlatformIO env: `esp32-c3-supermini-prod`
- Board target: `esp32-c3-devkitm-1`
- Filesystem: `LittleFS`
- Partition layout: [partitions.csv](./partitions.csv)
- Product ID: `PD-RFNC-01`
- Firmware version: `0.1.0`
- Build channel reported by API: `production`

## Final hardware mapping

Receiver module:

- `SRX882S DATA -> GPIO4`
- `SRX882S CS -> GPIO3`
- `SRX882S VCC -> 3.3V`
- `SRX882S GND -> GND`

Visible external indication LED:

- `GPIO5 -> 330 ohm resistor -> LED anode`
- `LED cathode -> GND`

Onboard LED:

- `GPIO8`

Notes:

- `SRX882S CS` is active-high in this firmware.
- Do not power `SRX882S` from `5V` unless proper level shifting is added.
- `GPIO5` is used for the external visible LED in the delivered firmware.

## External LED behavior

The external LED on `GPIO5` is intended for a closed black-box install where the end user cannot see the main PCB.

Behavior:

- LED stays `OFF` normally
- LED pulses `ON` briefly when a valid RF frame is received
- LED does not pulse for random RF noise or undecodable junk

This gives the user visible feedback that the receiver heard the remote press.

## Default provisioning behavior

### AP mode

If no local Wi-Fi is configured, or if local Wi-Fi is cleared, the device serves its local AP.

Example AP for device `JNX-RFNC-04C8`:

- SSID: `JNX-RFNC-04C8`
- Password: `1234567890`

### Local Wi-Fi mode

After Wi-Fi credentials are saved, the device joins the local `2.4 GHz` Wi-Fi network as a station.

The device can then be reached by:

- mDNS host: `jnx-rfnc-04c8.local`
- local REST root: `http://jnx-rfnc-04c8.local/`
- provisioning info: `http://jnx-rfnc-04c8.local/api/v1/provisioning/info`

If `.local` resolution is not available on the client, use the router-assigned IP address instead.

### AP fallback

If station Wi-Fi is configured but connection fails, the firmware brings the AP back after the retry window so local recovery remains possible.

## BLE provisioning rule

BLE is intentionally restricted in the delivered firmware.

BLE is used only for:

- local Wi-Fi onboarding
- AP recovery by clearing Wi-Fi credentials

BLE is not used for:

- tenant/site assignment
- VPS provisioning
- MQTT host/user/password provisioning
- broader device configuration

BLE service contract:

- service: `FF00`
- write characteristic: `FF01`
- status characteristic: `FF02`

Accepted BLE payloads are limited to Wi-Fi and AP recovery fields only.

Examples:

```json
{"wifiSsid":"OfficeWiFi","wifiPassword":"secret123"}
```

```json
{"apRecovery":true}
```

## Final provisioning flow

This is the intended provisioning flow for product delivery.

1. Power the receiver.
2. If needed, connect by AP or BLE.
3. Provide local Wi-Fi credentials only.
4. Once the receiver joins LAN, discover it by:
   - `_jnx-rfnc._tcp`
   - `.local` hostname
   - router DHCP list
5. From the platform app or LAN tool, call `PUT /api/v1/config` to set:
   - display name
   - tenant/site/ward/room
   - MQTT host and credentials
   - ESP-NOW settings if used
   - OTA settings if used

The local provisioning info endpoint is:

- `GET /api/v1/provisioning/info`

The main config endpoint is:

- `PUT /api/v1/config`

## MQTT telemetry

The firmware publishes retained JSON snapshots for VPS or platform consumption.

Topic pattern:

`jenixone/v1/{tenantId|default}/{siteId|unassigned}/PD-RFNC-01/{deviceId}/{suffix}`

Snapshot topic suffixes:

- `telemetry/device`
- `telemetry/status`
- `telemetry/rf/last`
- `telemetry/provisioning`
- `telemetry/remotes`
- `telemetry/calls/active`
- `telemetry/calls/history`

Existing command and event topics remain supported:

- `state`
- `event`
- `command`
- `command/ack`
- `ota`
- `ota/ack`

## Local web UI scope in delivered build

The delivered production build keeps:

- device status
- learn and bind remote flow
- active calls
- attended history
- receiver config
- OTA page

The delivered production build hides dev-only RF diagnostics:

- raw RF pulse dump UI
- raw RF profile self-provisioning UI

## RF remote behavior

Supported primary path:

- decoded EV1527-family remotes through learn-and-bind flow

Behavior:

- valid learned remote press creates or repeats a call
- call appears in Active Calls
- nurse attended action moves the entry to attended history
- external `GPIO5` LED pulses on valid RF frame receive

## ESP-NOW

ESP-NOW support remains present in the production build, but it is configuration-dependent.

To use it:

- enable `espNowEnabled`
- set broadcast or peer MAC as needed
- ensure the peer side is on a compatible channel

If disabled in config, status will show:

- `espNowEnabled=false`
- `espNowReady=false`
- `espNowStatus="disabled"`

## Flash and update commands

Production build:

```powershell
pio run -e esp32-c3-supermini-prod
```

Upload web UI:

```powershell
pio run -e esp32-c3-supermini-prod -t uploadfs --upload-port COM9
```

Upload firmware:

```powershell
pio run -e esp32-c3-supermini-prod -t upload --upload-port COM9
```

Replace `COM9` with the actual board port.

## Known good network identity from latest validation

Latest validated board in this session:

- Device ID: `JNX-RFNC-04C8`
- mDNS host: `jnx-rfnc-04c8.local`
- MAC: `10:00:3B:CC:04:C8`
- Local IP observed during validation: `192.168.1.209`

These values are board-specific and will change on other units.

## Critical bring-up fixes already included

The delivered build already includes the `HW-466A/B` bring-up fixes:

- corrected Arduino-compatible OTA partition layout
- correct filesystem partition label for `LittleFS`
- NVS recovery on first boot
- LittleFS recovery on first boot

Details are documented in [HW466AB_BRINGUP.md](./HW466AB_BRINGUP.md).

## Known limitations

These points should be understood by the receiving team.

- Web UI authentication is not implemented.
- MQTT transport is plain broker TCP as configured; TLS hardening is not implemented in this handoff.
- ESP-NOW is transmit-oriented; broader peer workflow validation is still deployment-dependent.
- Attended history uses boot-relative timing, not wall-clock timestamps, unless a real time source is added later.

## Quick acceptance checklist

For each new board before shipment:

1. Flash `uploadfs` and `upload` using `esp32-c3-supermini-prod`.
2. Verify AP appears on first boot.
3. Save Wi-Fi credentials and verify the device joins LAN.
4. Open `http://<device>.local/` or device IP.
5. Learn one EV1527 remote button.
6. Press the remote and verify:
   - active call appears
   - external `GPIO5` LED pulses
7. Attend the call and verify it appears in attended history.
8. If MQTT is part of shipment, verify retained telemetry topics on the broker.

## Main references

- [README.md](./README.md)
- [LOCAL_REST_API.md](./LOCAL_REST_API.md)
- [MQTT_API.md](./MQTT_API.md)
- [ESP_NOW_PROTOCOL.md](./ESP_NOW_PROTOCOL.md)
- [HW466AB_BRINGUP.md](./HW466AB_BRINGUP.md)
- [TROUBLESHOOTING.md](./TROUBLESHOOTING.md)
