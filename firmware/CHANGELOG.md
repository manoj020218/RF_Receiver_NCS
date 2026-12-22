# Changelog

## 0.5.0 - 2026-12-22

- Optional receiver access PIN. When set, every local API call except GET /api/v1/device needs
  `X-Access-Key: sha256hex("<deviceId>:<PIN>")` (401 `pin_required` otherwise), including the
  firmware upload and Wi-Fi changes over Bluetooth. Only the key is stored (NVS "access"), never
  the PIN. PUT /api/v1/access {"key": "..."} sets it, {"key": ""} removes it. Factory reset clears it.
- GET /api/v1/device reports `pinRequired`, so the app can find receivers on the Wi-Fi and ask for the PIN.

## 0.4.10 — 2026-12-22

- The external status LED (GPIO5) shows the same steady patterns as the onboard LED:
  not set up = continuous fast blink, Wi-Fi saved but not connected = slow blink.

## 0.4.9 — 2026-12-22

Status LED shows the state when nothing else is happening:
- not set up (factory default, no Wi-Fi saved): continuous fast blink — after a factory reset
  the user can see it worked;
- Wi-Fi saved but not connected: slow blink (1 per second);
- normal: off, with the usual flash for each button press.

## 0.4.8 — 2026-12-22

- Factory-reset button on GPIO0 (was GPIO1). Found with the wiring finder: the bench button
  pulls GPIO0 to GND; GPIO1 never changed. GPIO0 is not a strapping pin on the C3.

## 0.4.7 — 2026-12-22

- Relay output is open drain for low-trigger modules: on = pulled to GND, off = released.
  A 5 V low-trigger module pulls IN up to 5 V, and a 3.3 V "HIGH" still lit its opto, so the
  relay was on from power-up. Verified on the bench: off at rest, 3 s on with Test relay.
- Wiring finder: GET /api/v1/diag/pins (levels of free pads + reset pad, 1 open / 0 GND),
  POST /api/v1/diag/drive?gpio=N (a free pad LOW for 3 s).

## 0.4.6 — 2026-12-21

RAM again: with a phone left connected over Bluetooth (nRF Connect) Bluetooth never switched
off, and with the cloud TLS session the web server stopped accepting connections (phone and PC
lost the receiver; cloud alerts kept working).
- The cloud connection waits while Bluetooth is on (setup: first minute on Wi-Fi).
- Bluetooth switches off at the latest 5 min after joining Wi-Fi, even with a phone connected.
  The phone is disconnected first, then Bluetooth is shut down (no use of NimBLE after shutdown:
  a first 0.4.6 build crashed every 60 s there).
- /api/v1/status: `uptimeS`, `resetReason` (1 power-on, 3 software, 4 panic, 5-7 watchdog).

## 0.4.5 — 2026-12-21

Factory-reset button feedback: hold 3 s -> both LEDs blink slowly (keep holding, let go to
cancel); at 10 s -> very fast blink (done, let go); everything is erased when the button is
released (or 5 s later if still held), then the receiver restarts.

## 0.4.4 — 2026-12-21

- Test relay: always 3 s on, in every relay mode (a 200 ms pulse was too short to check wiring).
- /api/v1/status `pins`: reset button level (1 released / 0 pressed) and the level driven on the
  relay pin (0 = LOW = on for a low-trigger module), for wiring checks.

## 0.4.3 — 2026-12-21

RAM: with the cloud TLS session and Bluetooth both on, the web server could not accept connections
(app showed 0 buttons, then the receiver stopped answering). Measured free heap 24 KB -> now 87 KB.
- Button list, open calls and history are sent chunked, one entry at a time (were 12 / 16 / 32 KB blocks).
- Bluetooth (Wi-Fi setup only) switches off 60 s after joining Wi-Fi, never while a phone is connected,
  and its controller RAM is released; Wi-Fi lost for 2 min -> restart with Bluetooth on.
- NimBLE trimmed: peripheral only, 1 connection, 1 bond, 4 CCCDs.
- MQTT buffer 1.5 KB on the cloud broker (8 KB only for local brokers with telemetry).
- `heapFree` / `heapMaxBlock` in /api/v1/status.
- 0.4.2 (not released): first chunked-list attempt.

## 0.4.1 — 2026-12-21

- Home care mode (`"mode":"home"`, stored as 4) for elders at home: SOS, bathroom help, medicine.
- Button type 15 = medicine.

## 0.4.0 — 2026-12-21

- Cloud alerts (optional, for home care): MQTT over TLS when the port is 8883, checked against the
  Let's Encrypt roots (ISRG X1/X2); waits until the clock is set before connecting.
- Retained `status` topic: "online" on connect, "offline" as the broker last-will (keep-alive 30 s),
  "disabled" when MQTT is switched off.
- Reconnect back-off 10 s doubling to 60 s; reconnects at once when the broker login changes.
- Call events carry `buttonType` (1 = SOS, 6 = toilet/bathroom, ...).
- Relay on GPIO7 is now ACTIVE LOW (low-level-trigger relay modules): driven HIGH (off) before the
  pin becomes an output. PCB: 10 k pull-up to 3.3 V on GPIO7 (not a pull-down).
- Factory-reset button on GPIO1 to GND (internal pull-up): hold 10 s → everything erased, restart.
  From 5 s both LEDs blink fast; let go to cancel. A button held at power-up is ignored until released.
- `GET/PUT /api/v1/cloud`: cloud alerts broker login without touching Wi-Fi.
- On the cloud broker (port 8883) the 30 s telemetry (history, remotes) is not published.

## 0.3.2 — 2026-12-21

- Bluetooth Wi-Fi setup fixed: status messages (FF02) were sent as a 4-byte pointer instead of the JSON text
  (NimBLE 1.x `setValue(const T&)` with `c_str()`), so the phone never saw "connected" and reported a failure
  even when the receiver had joined. All `setValue` calls now pass `std::string`.

## 0.3.1 — 2026-12-21

- Bluetooth Wi-Fi setup can list networks: write `{"scan":true}` to FF01, wait for status `"networks"` on FF02,
  then read FF03 = `[[ssid, rssi, secured], …]` (up to 15, strongest first, each name once). The scan runs from
  `Tick()`, never inside the BLE callback.

## 0.3.0 - 2026-12-20 (Jenix SmartCall)

Product renamed: Jenix SmartCall, "Jenix Smart Service Call and Wireless Calling and Alert system".
- Service mode in the nurse settings: `"mode": "hospital" | "hotel" | "restaurant" | "office"` (own NVS key, so
  older settings are kept on upgrade). Only the app's words change; behaviour is the same.
- New button types: 9 cancel, 10 bill, 11 room service, 12 laundry, 13 waiter, 14 tea / coffee.
  A **Cancel** button opens no call: it closes the open calls of its place (same bedId + wardId) or of the
  other buttons of the same remote (attend method `button`). A 4-button table bell = 4 learned buttons.
- `POST /api/v1/system/restart`; `POST /api/v1/system/factory-reset` with `{"confirm":"RESET"}` (forgets
  buttons, calls, history, settings and Wi-Fi; device ID and web page stay).
- Bluetooth setup status (FF02) also says `{"status":"connected","ip":"…"}` once the receiver is on the Wi-Fi.
- `firmware/build-for-app.sh` puts the production build into the app for updates from the phone.
- Bench 2026-12-20: 0.2.2 -> 0.3.0 over Wi-Fi with POST /update (7.5 s), buttons and settings kept;
  mode survives restart; bad mode refused; factory reset refused without the confirm word.

## 0.2.2 - 2026-12-20

Bench test with a real EV1527 remote and SRX882.
- Hold-to-attend default 2 s (was 10 s). A held remote is first recognised ~0.2 s after the press,
  so a "3 second" hold by feel lands just under 3 s; 2 s passes reliably, a patient's tap (<1 s) cannot.
  A short hold also shrinks the time the nurse's remote blocks other beds' remotes on air.
- Attended by hold: the onboard status LED (GPIO8) blinks fast for 2 s as well, not only the external
  LED (GPIO5), so the "let go" signal works on boards without the external LED.
- Call IDs continue after a restart (from the highest number in open calls and history). Before,
  the counter restarted at 1 and a new call could reuse an ID still in the history.

## 0.2.1 - 2026-12-12

For the Jenix Nurse Call phone app.
- CORS on every reply, and `OPTIONS` preflights are answered, so the app can call the API.
- `POST /api/v1/remotes/update` and `/remotes/delete`: edit a bed's number, ward or type, or
  remove it, without learning the remote again.
- `stationIp` in the status, so the app finds the receiver on the hospital Wi-Fi.

## 0.2.0 - 2026-12-12 (Smart Nurse Calling System)

First nurse-call build of the receiver; see `../PROJECT_PLAN.md`.

**Calls and beds**
- 32 beds (remotes) and 32 open calls per receiver; the last 50 attended calls are kept.
- Each call carries its ward, its real times (UTC epoch) and how it was attended:
  `hold`, `app`, `web` or `remote`, plus who attended it.

**Hold to attend**
- If a bed already has an open call, holding its button 10 s attends the call.
  The hold time is a setting: 0 to 30 s, 0 = off.
- A shorter press counts as a repeat, so it never attends the call.
- A held button gives one press: the debounce window slides with the frames.
- Holding the button that just opened a call never cancels it.
- The external LED blinks fast for 2 s to confirm "attended".

**Relay output**
- The relay is on GPIO7 (NO/COM/NC on the board).
- The default is one 0.2 s pulse per new call.
- Other modes: n pulses, on for N seconds, or on until attended (with an optional limit).
- Settings choose whether a repeat or an overdue call fires the relay again.
- The relay stops when the last call is attended.

**Overdue**
- A call not attended in 3 minutes is reported once as `call_overdue`. The time is a
  setting, 0 = off.
- An overdue call can fire the relay again.

**Clock**
- The receiver uses internet time (SNTP) when it is on Wi-Fi with internet.
- Otherwise the app or web page sends its own time (`POST /api/v1/time`).
- Internet time always wins.
- The time zone is stored; records are kept in UTC.
- Calls opened before the clock was set are back-dated once the clock is set.

**Ward list**
- Up to 8 ward names. The web page and app offer them when a bed is bound.

**New endpoints**
- `GET/PUT /api/v1/nurse/settings`
- `GET/POST /api/v1/time`
- `POST /api/v1/relay/test`
- `/api/v1/calls/attend` takes `via` and `attendedBy`.

**Events**
- New event `call_overdue`.
- Call events carry `wardId`, `at`, `callAt`, `attendMethod`, `attendedBy` and
  `responseSeconds`.

**Web page**
- A nurse call settings card.
- A ward picker when binding a remote.
- Real times in the call lists.
- The page sets the clock automatically.

**Storage**
- New formats for remotes, calls and history. Data from 0.1.0 is not carried over; the
  receiver starts empty.

**Tests** (`test/test_call_state`, `test/test_relay`)
- They pass when built natively with g++.
- PlatformIO has no native env here.

## 2026-07-13

- switched the firmware baseline to PlatformIO plus Arduino for reliable ESP32-C3 builds on this machine
- added boot, identity, storage, RF decoding, remote learning, and active call persistence foundations
- added AP plus station Wi-Fi, mDNS, and local web UI
- added BLE provisioning
- added MQTT state, event, command, and OTA acknowledgement handling
- added ESP-NOW event transport with versioned CRC-protected packets
- added local upload OTA and queued cloud OTA
- flashed LittleFS and firmware successfully to the connected ESP32-C3 on `COM9`

Known remaining work:

- local auth and full hardening
- MQTT offline persistence
- signed OTA manifest validation
- richer diagnostics and automated tests
