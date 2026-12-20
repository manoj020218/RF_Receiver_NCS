#!/usr/bin/env bash
# Builds the production receiver firmware and puts it in the SmartCall app
# (app/public/firmware), so a receiver can be updated from the phone over its own
# Wi-Fi with no internet or USB. Run before building the app.
set -euo pipefail
cd "$(dirname "$0")"
pio run -e esp32-c3-supermini-prod
VER=$(grep -o '"[0-9]*\.[0-9]*\.[0-9]*"' src/identity/ProductIdentityConfig.h | head -1 | tr -d '"')
OUT=../app/public/firmware
rm -rf "$OUT" && mkdir -p "$OUT"
FILE="smartcall-receiver-$VER.bin"
cp .pio/build/esp32-c3-supermini-prod/firmware.bin "$OUT/$FILE"
SIZE=$(stat -c %s "$OUT/$FILE")
SHA=$(sha256sum "$OUT/$FILE" | cut -d' ' -f1)
cat > "$OUT/manifest.json" <<JSON
{ "family": "smartcall-receiver", "version": "$VER", "file": "$FILE", "size": $SIZE, "sha256": "$SHA" }
JSON
echo "Bundled $FILE ($SIZE bytes) for the app"
