# Field Installation

## First boot

1. Power the receiver.
2. If no station Wi-Fi is configured, connect to the device AP.
3. Open the local web UI.
4. Set Wi-Fi, tenant, site, room, MQTT, and optional ESP-NOW settings.
5. Save config.

## Provisioning methods

- AP web UI
- BLE provisioning

BLE name and AP SSID are derived from the stable device identity.

## Learning a remote

1. Open the web UI.
2. Start the 10-second learning window.
3. Press the RF remote button repeatedly.
4. Save metadata for the learned code.
5. Confirm the remote appears in the paired remote list.

## ESP-NOW setup

If using ESP-NOW:

1. Enable `ESP-NOW`.
2. Choose whether broadcast should remain enabled.
3. Set peer MAC if a specific nearby receiver or bridge should receive unicast.
4. Save config.

## Firmware deployment

When the web UI changes, upload both:

1. LittleFS image
2. firmware image

Verified session commands:

```powershell
pio device list
pio run -e esp32-c3-supermini -t uploadfs --upload-port COM9
pio run -e esp32-c3-supermini -t upload --upload-port COM9
```

## Post-install checks

- AP or LAN web UI opens
- learned remotes persist after reboot
- call press creates an active call
- call attendance clears the active call
- MQTT state connects when broker settings are valid
- ESP-NOW status shows enabled and ready when configured
