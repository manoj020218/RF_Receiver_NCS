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
- `POST /api/v1/remotes/update` (0.2.1): `{"slot":3,"bedId":"12","wardId":"ICU","name":"Bed 12","type":2}`;
  fields left out keep their value. `404 not_found` for an unknown slot.
- `POST /api/v1/remotes/delete` (0.2.1): `{"slot":3}`.

Learning from an app: `learn/start`, then poll `GET /api/v1/status` until
`learningCandidateReady` is true (the window is 20 s), then `POST /api/v1/remotes`.
Errors (409): `learning_duplicate`, `capacity_full`, `no_learning_candidate`.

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

Attend request (0.2.0):

```json
{"callId":"CALL-03-00000001", "via":"app", "attendedBy":"Sister Mary"}
```

`via` is `app` or `web` (default `web`). A call can also be attended by holding its bed button
(`holdAttendSeconds`, default 10 s) or by the MQTT `attend_call` command (`attendedBy` optional).

`GET /api/v1/calls/active` entries carry `wardId`, `createdAt`, `lastPressedAt` (UTC epoch, 0 = clock
not set), `overdue`. `GET /api/v1/calls/history` (last 50) adds `attendedAt`, `attendMethod`
(`hold`/`app`/`web`/`remote`), `attendedBy`.

## Nurse call settings (0.2.0)

`GET /api/v1/nurse/settings`, `PUT /api/v1/nurse/settings` (any subset; the reply is the full set):

```json
{
  "relay": {"mode":"pulse", "pulseMs":200, "pulseCount":1, "pulseGapMs":300,
            "onSeconds":60, "onRepeat":true, "onOverdue":true},
  "holdAttendSeconds": 10,
  "overdueMinutes": 3,
  "tzOffsetMinutes": 330,
  "wards": ["General", "ICU"]
}
```

`relay.mode`:
- `pulse`: `pulseCount` pulses per alert;
- `timed`: on for `onSeconds`;
- `until_attended`: on while any call is open, at most `onSeconds`, 0 = no limit;
- `off`.

An alert is a new call, plus a repeat or an overdue call if `onRepeat` / `onOverdue`.
Errors return 422 `{"status":"invalid","error":"..."}`.

`POST /api/v1/relay/test`: one alert as configured. In timed or until-attended mode it is
3 s instead.

## Clock (0.2.0)

The board has no RTC.
- `GET /api/v1/time` returns `{"epoch":..., "source":"internet"|"phone_or_pc"|"not_set",
  "lastSyncAgeS":..., "tzOffsetMinutes":330}`.
- `POST /api/v1/time {"epoch":1765531200, "tzOffsetMinutes":330}` is sent by the app and
  web page on connect. It is ignored while internet time is fresh (6 h).
- `"changed"` in the reply says whether the clock was moved.
- `GET /api/v1/status` also carries `time`, `relayOn`, `relayAvailable` and `activeCalls`.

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

- CORS (0.2.1): every reply carries `Access-Control-Allow-Origin: *` and `OPTIONS`
  preflights get 204, so the phone app (WebView origin `http://localhost`) can call the API.
- `GET /api/v1/status` has `stationIp` (0.2.1) when the receiver is on the hospital Wi-Fi.

- responses are lightweight JSON or plain text
- there is no session auth layer yet
- config endpoints avoid echoing stored passwords back to the UI

## SmartCall additions (0.3.0)

- `GET/PUT /api/v1/nurse/settings` carry `mode`: `hospital`, `hotel`, `restaurant` or `office`.
- Button `type` 9 = cancel (closes its place's open calls), 10 bill, 11 room service, 12 laundry, 13 waiter, 14 tea / coffee.
- History `attendMethod` can be `button` (a Cancel button).
- `POST /api/v1/system/restart` -> `{"status":"restarting"}`.
- `POST /api/v1/system/factory-reset` with `{"confirm":"RESET"}` -> `{"status":"factory_reset"}`, then restarts.
