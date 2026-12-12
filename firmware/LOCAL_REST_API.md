# Local REST API

Base host:

- AP mode: use the receiver AP IP, typically `192.168.4.1`
- LAN mode: use the configured IP or `http://{mdnsHost}.local`

## Identity and status

- `GET /api/v1/device`
- `GET /api/v1/status`
- `GET /api/v1/config`
- `GET /api/v1/provisioning/info`
- `GET /api/v1/ota/status`

## Remote management

- `GET /api/v1/remotes`
- `POST /api/v1/remotes/learn/start`
- `POST /api/v1/remotes`

Example save request:

```json
{
  "name":"Bed 12 Call",
  "type":2,
  "siteId":"SITE-A",
  "wardId":"WARD-1",
  "roomId":"ROOM-03",
  "bedId":"BED-12"
}
```

## Call management

- `GET /api/v1/calls/active`
- `POST /api/v1/calls/attend`

Attend request:

```json
{"callId":"CALL-000001"}
```

## Network and transport config

- `PUT /api/v1/network`
- `PUT /api/v1/config`

Config fields currently supported:

- `deviceDisplayName`
- `tenantId`
- `siteId`
- `wardId`
- `roomId`
- `wifiSsid`
- `wifiPassword`
- `mqttEnabled`
- `mqttHost`
- `mqttPort`
- `mqttUsername`
- `mqttPassword`
- `espNowEnabled`
- `espNowBroadcast`
- `espNowChannel`
- `espNowPeerMac`
- `otaUrl`
- `otaChannel`
- `bleProvisioningEnabled`

## OTA

- `POST /api/v1/ota/cloud`
- `POST /update`

Cloud OTA request:

```json
{
  "url":"https://example.com/fw.bin",
  "version":"JNX-RFNC v0.2.0",
  "checksum":"sha256:..."
}
```

Local OTA:

- send multipart form-data to `/update`
- file field name can be `firmware`

## Notes

- responses are lightweight JSON or plain text
- there is no session auth layer yet
- config endpoints avoid echoing stored passwords back to the UI
