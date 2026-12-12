# Troubleshooting

## Build fails

Use:

```powershell
pio run -e esp32-c3-supermini
```

If PlatformIO reports cache or lock permission issues, rerun from a shell with access to the global `.platformio` directory.

## Native tests do not run

This machine currently lacks the host compiler required by PlatformIO `native`.

Symptoms:

- `pio test -e native` fails before compiling

Fix:

- install a host `gcc/g++` toolchain or Visual C++ build tools

## Board not detected

Check:

```powershell
pio device list
```

In the verified flash session the board appeared as:

- `COM9`
- VID:PID `303A:1001`

## Web UI looks outdated after a firmware flash

The UI is stored in LittleFS. Upload both:

- `uploadfs`
- `upload`

## AP probe works but the real firmware AP does not appear

This usually means Wi-Fi hardware is fine and the failure is in the receiver boot/storage path.

Check the full bring-up note:

- [HW466AB_BRINGUP.md](./HW466AB_BRINGUP.md)

The main mistakes already found on `HW-466A/B` ESP32-C3 boards were:

- incorrect custom partition layout
- wrong filesystem partition label for Arduino `LittleFS`
- stale `NVS` after partition changes
- filesystem recovery only succeeding on a second attempt instead of inside the first boot path

## MQTT does not connect

Check:

- station Wi-Fi is connected
- `mqttEnabled=1`
- broker host and port are correct
- username and password, if required, are valid

## ESP-NOW status stays disabled or not ready

Check:

- `espNowEnabled=1`
- peer MAC is valid if unicast is expected
- local Wi-Fi mode has initialized before send attempts
- peer is on a compatible channel if channel is fixed

## Cloud OTA fails

Check:

- Wi-Fi is connected
- target version is newer than the running version
- checksum format is supported
- URL is reachable from the device network
