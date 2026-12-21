#!/bin/sh
# /etc/letsencrypt/renewal-hooks/deploy/mosquitto-smartcall.sh
# Copies the renewed smartcall.jenix.in certificate where mosquitto can read it, then restarts
# mosquitto (1.6 only reloads TLS files on restart; clients reconnect within seconds).
set -e
# Run by certbot (RENEWED_LINEAGE set) or by hand for the first copy.
[ -z "$RENEWED_LINEAGE" ] || [ "${RENEWED_LINEAGE##*/}" = "smartcall.jenix.in" ] || exit 0
src=/etc/letsencrypt/live/smartcall.jenix.in
dst=/etc/mosquitto/certs
install -m 644 -o mosquitto -g mosquitto "$src/cert.pem" "$dst/smartcall-cert.pem"
install -m 644 -o mosquitto -g mosquitto "$src/chain.pem" "$dst/smartcall-chain.pem"
install -m 600 -o mosquitto -g mosquitto "$src/privkey.pem" "$dst/smartcall-key.pem"
systemctl restart mosquitto
