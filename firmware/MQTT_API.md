# MQTT API

## Topic namespace

Topic base:

```text
jenixone/v1/{tenantId}/{siteId}/{pid}/{deviceId}/...
```

Fallback values:

- `tenantId` -> `default`
- `siteId` -> `unassigned`

## Published topics

- `.../state`
- `.../event`
- `.../command/ack`
- `.../ota/ack`

## Subscribed topics

- `.../command`
- `.../ota`

## State message

Published every 30 seconds while connected.

Fields:

- `deviceId`
- `online`
- `pairedRemotes`
- `activeCalls`
- `mode` `ap|sta`

## Event message

Published on call lifecycle, remote add, device online, and periodic health.

Fields:

- `deviceId`
- `eventType`
- `uptimeMs`
- `payload`

Payload may contain:

- `callId`
- `remoteName`
- `bedId`
- `message`
- `remoteSlot`
- `repeatCount`
- `pairedRemotes`
- `activeCalls`
- `wifiConnected`
- `mqttConnected`

## Commands

Supported command names:

- `refresh`
- `restart`
- `start_learning`
- `attend_call`
- `ota_update`
- `factory_reset`

`attend_call` expects:

```json
{"command":"attend_call","callId":"CALL-000001"}
```

`ota_update` expects:

```json
{
  "command":"ota_update",
  "url":"https://example.com/fw.bin",
  "targetVersion":"JNX-RFNC v0.2.0",
  "checksum":"sha256:..."
}
```

## Acknowledgements

Command ack:

- `commandId`
- `deviceId`
- `accepted`
- `status`
- optional `message`

OTA ack:

- `requestId`
- `deviceId`
- `status`
- optional `appliedVersion`
- optional `message`

## Current limitations

- no offline persistent queue yet
- no TLS socket configuration yet
- no retained config topic publisher yet
