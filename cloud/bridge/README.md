# SmartCall cloud alerts bridge

Optional, free "home care" feature: SOS / bathroom buttons ring the local siren on the receiver
**and** caretaker phones anywhere, through the VPS MQTT broker and Firebase push.

```
Button --RF--> Receiver --relay--> local siren
                  | MQTT over TLS :8883 (own login per receiver)
                  v
            mosquitto (VPS) --> smartcall-bridge --FCM--> caretaker phones (alarm even if app closed)
                  ^                     |
                  +---- attend_call ----+  <-- HTTPS /cloud/v1/attend from a phone
```

## Linking (who may get a receiver's alerts)

1. A phone next to the receiver calls `POST /cloud/v1/link {deviceId, phoneId, fcmToken, receiverName}`.
   It gets a **device key** (kept on the phone) and a broker login for the receiver, which it writes to
   the receiver over the local network (`mqttEnabled/host/port/username/password`).
2. The link stays *pending* until the receiver itself connects with that login and says `online`,
   which proves the phone is next to the real receiver. Pending links expire after 15 minutes.
3. A linked receiver can't be taken over: linking again needs its device key.
4. More caretakers: a linked phone asks `POST /cloud/v1/invite` for an 8-character code (15 min,
   single use); the other phone calls `POST /cloud/v1/join {code, phoneId, fcmToken}`.

All other calls send `Authorization: Bearer <device key>` and `{deviceId}`:
`/v1/status`, `/v1/attend {callId}`, `/v1/test`, `/v1/phone`, `/v1/phone/remove`, `/v1/unlink`.

## Pushes (data-only, high priority)

| kind | when |
|---|---|
| `call` | new call, repeat press, call still waiting (`event` says which); `title` e.g. "SOS", `body` "Bathroom · Mom's home" |
| `cleared` | call attended (at the button, in the app, or from a phone) — dismiss the alarm |
| `offline` | receiver gone for 2 minutes (broker last-will) — no internet or no power |
| `online` | back after an `offline` alert |
| `linked`, `test` | set-up confirmations |

## Run

```
npm ci --omit=dev
ENV_FILE=/etc/smartcall-bridge/.env node src/server.js     # see deploy/env.example
npm test                                                     # unit + end-to-end over an in-process broker
```

Server setup files are in `deploy/` (TLS listener, ACL lines, certbot hook, nginx location).
