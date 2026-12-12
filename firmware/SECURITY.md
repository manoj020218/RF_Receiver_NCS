# Security

## Current posture

The current firmware keeps local nurse-call handling independent from cloud dependencies, but it is not yet at the full hardening level described in the product brief.

Current protections:

- Wi-Fi and MQTT passwords are stored in NVS and not echoed back in config responses
- OTA uses inactive partitions with boot validation
- cloud OTA can enforce optional MD5 or SHA-256 checksum matching

## Current gaps

- no local login or session authentication
- no CSRF protection
- no rate limiting
- no MQTT TLS configuration
- no ESP-NOW encryption keys
- no signed OTA manifest verification

## Deployment guidance

Until hardening is completed:

- use the web UI only on trusted LANs or temporary setup AP sessions
- avoid exposing the device web UI directly to the internet
- use broker ACLs and isolated VLANs where possible
- treat ESP-NOW as local trusted-fabric transport only
