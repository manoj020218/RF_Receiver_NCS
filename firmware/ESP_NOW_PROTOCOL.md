# ESP-NOW Protocol

## Purpose

ESP-NOW is used as a local transport adapter for nearby Jenix ONE devices when cloud or router dependencies are undesirable.

The current firmware transmits these event families:

- `call_activated`
- `call_repeated`
- `call_attended`
- `remote_added`
- `device_online`
- `device_health`

## Packet format

Packets are versioned and CRC-protected.

Header fields:

- `protocolVersion` `uint8`
- `eventType` `uint8`
- `payloadLength` `uint16`
- `sequenceNumber` `uint32`
- `uptimeMs` `uint32`
- `deviceId` `char[24]`
- `payload` `char[176]` JSON body, truncated by `payloadLength`
- `crc16` `uint16`

CRC:

- CRC-16/CCITT
- computed over the packet bytes before `crc16`

## Event type map

- `1` `call_activated`
- `2` `call_repeated`
- `3` `call_attended`
- `4` `call_cleared`
- `5` `remote_added`
- `6` `remote_deleted`
- `7` `device_online`
- `8` `device_health`

## JSON payload fields

Payload JSON is sparse. Only relevant fields are included.

Common optional fields:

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

## Configuration

Stored in receiver settings:

- `espNowEnabled`
- `espNowBroadcast`
- `espNowChannel`
- `espNowPeerMac`

Behavior:

- if `espNowEnabled=0`, the transport is disabled
- if `espNowBroadcast=1`, packets are sent to `FF:FF:FF:FF:FF:FF`
- if `espNowPeerMac` is valid, packets are also sent unicast to that peer
- `espNowChannel=0` means follow the current Wi-Fi channel

## Current limitations

- transmit only
- no delivery acknowledgement persistence
- no receive-side command handling
- no encryption or LMK pairing yet
