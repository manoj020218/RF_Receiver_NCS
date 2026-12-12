# HW-466A/B ESP32-C3 Bring-Up Notes

Date: `2026-07-18`

This note records the bring-up findings for the `HW-466A/B` ESP32-C3 module used with this Smart RF receiver firmware.

Use this before flashing a fresh board. The main failure mode during bring-up was: simple AP test firmware worked, but the real receiver firmware did not show its AP because storage initialization failed during boot.

## Known-good hardware mapping

Board target:

- PlatformIO env: `esp32-c3-supermini`
- Board definition: `esp32-c3-devkitm-1`

SRX882S wiring used by this firmware:

- `DATA -> GPIO4`
- `CS -> GPIO3`
- `VCC -> 3.3V`
- `GND -> GND`

Notes:

- `CS` is an active-high enable line in this firmware.
- Do not power the `SRX882S` from `5V` unless proper level shifting is added for the ESP32-C3 GPIOs.

## Symptoms seen during bring-up

- A standalone AP probe showed SSID correctly.
- The real receiver firmware did not show AP SSID.
- The manual diagnostic build showed:
  - first boot attempt: `boot_nvs_init=ESP_FAIL`, `boot_nvs_retry=ESP_OK`, `boot_littlefs=fail`
  - second attempt: boot became `OK`

That pattern means the board can boot Wi-Fi, but the receiver app storage path is not healthy on the first startup pass.

## Root causes found

### 1. Wrong partition layout for this firmware path

The original custom `partitions.csv` was not aligned with the working Arduino ESP32-C3 OTA layout for this project.

The corrected layout in [partitions.csv](./partitions.csv) is:

- `nvs` at `0x9000`, size `0x5000`
- `otadata` at `0xE000`, size `0x2000`
- `ota_0` at `0x10000`, size `0x180000`
- `ota_1` at `0x190000`, size `0x180000`
- filesystem partition at `0x310000`, size `0xE0000`
- `coredump` at `0x3F0000`, size `0x10000`

### 2. The LittleFS partition label must be `spiffs`

On Arduino ESP32, `LittleFS.begin()` mounts the default partition label `spiffs` unless another label is passed explicitly.

This means the partition line in [partitions.csv](./partitions.csv) must be:

```csv
spiffs,     data, spiffs,  0x310000, 0xE0000,
```

Do not rename that partition to `littlefs` unless the code is also changed to mount a custom label.

### 3. Fresh or previously flashed boards can have stale NVS after partition changes

After changing partition layouts, `nvs_flash_init()` can fail on the first attempt.

The fix added in [BootManager.cpp](./src/app/BootManager.cpp) is:

- if `nvs_flash_init()` fails with no-free-pages or new-version conditions, erase NVS and retry
- if storage schema bootstrap still fails, erase NVS and retry schema setup once more

### 4. LittleFS needed first-boot recovery logic

Even after NVS recovery, the filesystem could still fail on the first boot pass and only succeed on a second try.

The fix added in [LittleFsStore.cpp](./src/storage/LittleFsStore.cpp) is:

- retry `LittleFS.begin(false)` before giving up
- if mounting still fails and formatting is allowed, run `LittleFS.format()`
- retry mount again in the same boot path

This is important because the real receiver firmware only gets one startup pass. It cannot depend on the user refreshing a diagnostic page.

## Known-good flash sequence

For a full flash on a fresh `HW-466A/B` board:

```powershell
pio run -e esp32-c3-supermini -t uploadfs --upload-port COM15
pio run -e esp32-c3-supermini -t upload --upload-port COM15
```

Replace `COM15` with the actual port for the board being flashed.

## Useful diagnostic builds

If the main firmware AP is missing, use these in order:

- `esp32-c3-wifi-ap-probe`
  - proves the board, USB flash path, and Wi-Fi AP radio are working
- `esp32-c3-receiver-manual-stage-diag`
  - starts AP first, then lets you trigger boot steps manually from the browser

If the AP probe works but the receiver build does not, the problem is in receiver startup, not in the radio hardware.

## Final known-good result

After the fixes above:

- the normal receiver firmware AP appeared correctly
- the AP web page opened normally
- the storage path recovered automatically on boot

## Do not repeat these mistakes

- Do not use an arbitrary custom partition layout for this board without verifying offsets and OTA sizing.
- Do not rename the filesystem partition label away from `spiffs` when using default Arduino `LittleFS.begin()`.
- Do not assume a successful AP probe means the full firmware storage path is healthy.
- Do not stop at a second-try success in diagnostics. The real firmware must recover on the first boot path.
