# OTA

## Partitioning

OTA uses the dual-app layout from [partitions.csv](./partitions.csv):

- `ota_0`
- `ota_1`
- `otadata`
- `littlefs`

## Local OTA

Local OTA is served through the web UI and `POST /update`.

Flow:

1. Browser uploads firmware binary.
2. `Update.begin()` opens the inactive OTA partition.
3. Chunks are written through the web upload handler.
4. `Update.end(true)` validates and finalizes.
5. Firmware requests reboot.
6. Boot path marks the new image valid after startup.

## Cloud OTA

Cloud OTA is queued through `POST /api/v1/ota/cloud` or MQTT `ota_update`.

Required fields:

- `url`
- `version`

Optional:

- `checksum`

Supported checksum forms:

- empty
- raw 32-character MD5
- `md5:<32hex>`
- `sha256:<64hex>`

Current guards:

- Wi-Fi must be connected
- requested version must be newer than the running version
- optional checksum must match

## Current limits

- no signed manifest policy yet
- no PID or hardware-revision manifest gate yet
- no resumable download
- no persisted failed-update counter yet

## Flashing from PlatformIO

Build:

```powershell
pio run -e esp32-c3-supermini
```

Upload filesystem:

```powershell
pio run -e esp32-c3-supermini -t uploadfs --upload-port COM9
```

Upload firmware:

```powershell
pio run -e esp32-c3-supermini -t upload --upload-port COM9
```

Replace `COM9` with the detected port on other machines.
