# Jenix Smart Nurse Calling System: project plan

Started 2026-12-12. This folder is a copy of
`D:\IOT Device\IOT_Platform\jenix One\IOT_Device\Smart RF receiver`. The copy leaves out
`.pio` build output and the `_tmp_*` folders, which hold another product (the SOS device).

**Status:** the decisions in §9 are answered, and receiver firmware 0.2.0 is built (see §10).

> **RESUME HERE (handoff, updated 2026-12-29)**: **Jenix SmartCall**, repo github.com/manoj020218/RF_Receiver_NCS (branch master, in sync with origin)
> - **Firmware:** 0.5.0 (optional access PIN) is built but **not yet flashed or tested on the bench**. The bench receiver 04C8 last ran 0.4.10 and was factory-reset, so it needs setup and a new cloud link.
> - **App:** 0.3.2 (**vc9**) is built, signed and installed on the owner's Xiaomi phone (2026-12-29); files in `releases/app-0.3.2` (not in git). **Not uploaded to Play yet**: Closed testing Alpha still has 0.3.1 (vc7) as far as we know. The next build after this is vc10. Play only: never host the APK.
> - **App fix in 0.3.2 (commit 9f3c6a7):** a siren time above the limit was saved as its first digit (30 → 3 s, Short pulse allows 10 s at most). Now it is refused with the allowed range, and the siren card has its own Save button. Tested against the demo receiver only, **not yet on a real receiver and siren**. No firmware change was needed.
> - **Cloud:** live on the VPS (mosquitto 8883 TLS, pm2 `smartcall-bridge`); health check https://smartcall.jenix.in/cloud/v1/health. Deploy with `/d/gpdeploy/smartcall-cloud.sh`, and only with the owner's OK each time. The broker is shared with other products: no needless restarts.
> - **Receiver PCB:** rev 2.1 is final, pushed 2026-12-24 (gerbers, BOM and CPL in `PCB/receiver_rev21/fab`). Firmware for this board needs `kRelayActiveLow=false`.
> - **Not committed:** `PCB/receiver_rev21/Codex Audit.md` (written by another tool, not yet reviewed), a module photo, and a rev1 .kicad_pro touch.
> - **Next:** test the siren time on a real receiver (On for a time, 20 s, press a call button), then upload vc9 to Closed testing; flash and bench test fw 0.5.0; phase 3, the token display link (speech "Bed number N", scrolling calls); customer setup guide (Xiaomi Autostart / lock in Recents).


---

## 1. Objective

When a patient presses an RF button at their bed, the right people find out at once and
the call is closed only when a nurse is at the bed:

- someone at the nurse station sees or hears it;
- the nurse assigned to that bed or ward is notified on their phone;
- everyone else in the app also sees it.

Each call is recorded with its times: called, repeated, attended, and how long the
response took.

The same receiver works in two set-ups:

| Set-up | What the hospital has | What alerts the staff |
|---|---|---|
| **A. Standalone** | Receiver + RF bed buttons (+ optional strobe/siren) | Relay (NO/NC/COM) drives any strobe or siren; phone app notifications |
| **B. With a token display** | Receiver + RF bed buttons + Jenix token display (nurse-call firmware) | The display says the bed number ("Bed number 12"). The panel lists all open calls, scrolling bottom to top. Phone app too. The relay stays on the board, unused unless they want a siren as well |

Receiver to display link:
- **ESP-NOW** when there is no internet or router; this is the default and always works;
- **the hospital Wi-Fi** when both are on the same network.

## 2. What already exists, from the tested RF receiver

Firmware 0.1.0, product code `PD-RFNC-01`, platform PID `JNX-RFNC-C3-01`, tested on an ESP32-C3 SuperMini (HW-466A/B) with an SRX882S.

| Part | State |
|---|---|
| SRX882S on GPIO4 (DATA), GPIO3 (CS, active high); 3.3 V only | Tested |
| EV1527 decoding, learn-and-bind remotes with bed/room/ward/name and button type (SOS, nurse, water, toilet…) | Tested |
| Call state machine: created → repeated → attended; active calls kept over a reboot; last 10 attended kept | Tested |
| External "heard it" LED GPIO5, board LED GPIO8 | Tested |
| AP + station Wi-Fi, local web UI (LittleFS), REST API, mDNS `_jnx-rfnc._tcp`, BLE Wi-Fi onboarding, OTA | Tested |
| MQTT telemetry and events (Jenix One VPS); backend module and Jenix One UI package exist in the platform repo | Built, not live |
| ESP-NOW | Send only. It uses its own packet format, not the token display's protocol; no encryption, no acks |
| Times | Counted from power-up only; no real clock |
| PCB (`PCB/smart_rf`) | Empty KiCad project: nothing drawn yet |

Gaps against what this product needs:

| Gap | Fix |
|---|---|
| No relay output | New hardware and code |
| No "hold 10 s to attend" | A hold is currently just repeats, with a 1.2 s debounce |
| No real timestamps | Set the clock as in §4.5 |
| ESP-NOW not compatible with the token display | Join the display's protocol instead |
| No phone notifications while the app is closed | The new app (§6) |

## 3. System picture

```
 RF bed buttons (EV1527, 433 MHz)
        │
        ▼
 ┌──────────────────────────────┐        ESP-NOW (JQ protocol, encrypted, acked)
 │ Nurse-call RECEIVER (C3)     │ ─────────────────────────────────────────────┐
 │ SRX882S · relay NO/NC/COM    │                                              ▼
 │ call list + history (NVS)    │   or hospital Wi-Fi (HTTP)     ┌───────────────────────────┐
 │ web UI · REST · MQTT         │ ─────────────────────────────▶ │ Token display hardware     │
 └──────────────────────────────┘                                │ (nurse-call firmware)      │
        │  Wi-Fi (LAN)                                           │ "Bed number 12" voice      │
        ▼                                                        │ panel: list scrolls up     │
 Phones with the nurse-call app ◀── internet ── Jenix One VPS    └───────────────────────────┘
 (LAN: direct to the receiver;      (MQTT → push notification)
  internet: push via VPS)
```

**Source of truth:** the receiver owns the call list. The display and the phones only show
it and send actions (attend, cancel). The receiver tells everyone what changed.

## 4. Receiver firmware: changes

### 4.1 Relay output (set-up A)

Relay **on** while at least one call is open. Settings (web page or app):
- **Mode:** steady, pulsed (strobe-friendly: 1 s on / 1 s off), or one-shot (N seconds per new call).
- **Auto-off:** relay off after N minutes even if nobody attends (siren fatigue); the call stays open.
- **Quiet hours:** relay disabled, display and phones still notified.
- **Which buttons trigger it:** e.g. SOS and nurse yes, water no.

The relay goes on at once on a valid frame. It must never come on at power-up: hold the
pin LOW during boot, and pick a pin with no boot strapping role.

### 4.2 Attend by holding the same button for 10 s

- EV1527 remotes keep sending while the button is held. The receiver tracks a hold as frames
  from the same remote with no gap longer than about 400 ms (this needs a bench measurement
  per remote type).
- **Held 10 s or more:**
  - the call is marked **attended**, with a timestamp and the response time;
  - the relay goes off;
  - the display removes the bed;
  - phones get "Bed 12 attended 10:42 (response 3 min 20 s)".
  The "heard it" LED blinks fast for 2 s as confirmation; on the display, a short tone.
- A short press on an already open call is a **repeat** (patient pressing again). This raises
  the urgency on phones and the display ("2nd call") and does not attend the call.
- Alternatives, enabled by a setting: attend from the app (one tap, with the nurse's name) or
  from the receiver's web page. Each attend records *how* it was attended: hold, app or web.
- **Risk:** a patient holding the button 10 s would cancel their own call. If that matters,
  use the option in §9 Q1.

### 4.3 Calls and history

- Up to **64 remotes** per receiver, so up to 64 beds; to be decided.
- Up to 32 open calls.
- Attended history: the last 200 kept in LittleFS (more than today's 10). The app and VPS
  keep the long-term record.
- **Escalation:**
  - not attended in N minutes (default 3): call marked **overdue**, everyone notified again, relay to pulsed;
  - after 2N minutes: optional "all staff" notification.

### 4.4 Link to the token display

- **ESP-NOW:** the receiver becomes an **accessory** in the display's existing JQ protocol
  (`ESPNOW_LINK.md` in the token display repo). That gives encrypted X25519 pairing, 60 s
  pairing window, acks, retries, channel hunt and duplicate protection, all already
  bench-tested with the caller pad.
  - New device type `4 = nurse-call receiver`.
  - New message types:
    - `0x33 BED_CALL` {bed[12], ward[8], kind, repeat, callId};
    - `0x34 BED_DONE` {callId, how};
    - `0x35 BED_LIST` (full list on reconnect, so the display can't drift).
- **Wi-Fi (same network):** the receiver sends `POST /api/v1/nursecall` to the display
  (found by mDNS). If that fails, it falls back to ESP-NOW. Both can stay on; the display
  ignores duplicates by callId.
- **One receiver to several displays** (for example a nurse station and a corridor): pair it
  with each one, up to 4.

### 4.5 Real time for timestamps

In this order:
1. NTP when the receiver is on hospital Wi-Fi with internet.
2. Time from the phone app every time it connects.
3. Time from the token display's beacon (the display gets it from its own app).
4. If none of these is available, times count from power-up and the app marks them
   "approx".

Optional on the PCB: a small RTC such as a DS3231/PCF8563 with a coin cell, so a power cut
keeps the time. To be decided (§9).

### 4.6 Phones

- **Same Wi-Fi as the receiver:**
  - the app keeps a live link (WebSocket or long poll) to the receiver;
  - on Android, a foreground service keeps it alive with the screen off and raises a loud
    notification with its own sound;
  - no internet needed.
- **With internet:**
  - the receiver sends events over MQTT to the Jenix One VPS, which sends a push
    notification (FCM) to the phones of that ward or bed's nurses;
  - this works even when the phone is off the hospital Wi-Fi.
- **Assignment:** in the app the admin assigns nurses to wards or beds. Assigned nurses get
  an urgent alert; the others get a quiet one, or none (a setting).

## 5. Token display firmware: nurse-call build

This is the same hardware as the token display (C3 + CH32 panel board + audio). It needs a
new PlatformIO env `esp32-c3-ch32-nursecall` and its own app family, so the token app
never offers it as an update and the reverse.

- **Voice:**
  - "Bed number twelve" (English) / "बेड नंबर बारह" (Hindi); optional "ward 3", for example;
  - new phrases added with the existing `tools/voice/add_phrase.py`;
  - chime first;
  - repeats every N minutes while the call is open; louder or a second chime when overdue.
- **Panel:**
  - **One call:** `BED 12` large; blinks while unattended.
  - **Several calls:** the list **scrolls bottom to top**, one line per bed: `BED 12 · 2m`,
    `BED 7 · OVERDUE`. This needs a new vertical-scroll command in the CH32 panel firmware
    (0.8.0). The panel has 8 KB RAM, so the text list is sent, not pictures.
  - **No calls:** clock, or a standing message ("NURSE STATION").
- **Attend:** the bed leaves the list. Optional short "attended" tone.
- **Shares with the token build:** panel link, audio, voice pack, ESP-NOW hub, web page
  framework, OTA. The token queue logic is left out.

## 6. Phone app: "Jenix Nurse Call"

**Recommendation:** start it as its own Android app, like Jenix School Bell: a fast field
launch, with the foreground service and notifications that a PWA can't do well. Its screens
are later loaded inside Jenix One as that product's UI, in line with the Jenix One plan. The
Jenix One UI package `nurse-call-receiver-mobile` already exists in the platform repo and can
be the starting point.

**Screens:**
- **Live calls:** bed, ward, how long ago, repeat count, overdue in red. Tap to attend,
  recording which nurse.
- **History:** day view with response times; export CSV.
- **Beds and buttons:** learn a remote by pressing it; set bed, ward and type.
- **Staff:** nurses, and the wards or beds each is assigned to.
- **Settings:**
  - relay mode, escalation minutes, quiet hours;
  - display link (ESP-NOW pairing or Wi-Fi);
  - firmware update for the receiver and display, bundled as in the other apps.

## 7. Hardware: receiver board rev 1

The KiCad project here is empty. A new board, built with the same KiCad pipeline as the bell
and dispenser (make → route → finish → SMT export → 1:1 fit-check PDF):

- **C3:** ESP32-C3 SuperMini. Use the IPEX version if range matters; that needs the same
  8.5 dBm firmware lock as the token display.
- **RF:** SRX882S socket (3.3 V), with the antenna lead to the board edge.
- **Relay:**
  - 5 V coil, contacts at least 10 A 250 VAC;
  - driven by an AO3400A/NPN with a flyback diode;
  - 3-pin 5.08 mm screw terminal **NO / COM / NC**;
  - wide creepage slot between the mains contacts and the logic side.
- **Power:** 5 V input (USB-C or 2-pin terminal), PTC fuse, TVS. A siren uses its own supply,
  switched through the relay contacts.
- **Front panel:**
  - "heard it" LED;
  - power LED;
  - a "test / silence" push button: a short press silences the relay, holding it 10 s
    resets Wi-Fi.
- **Optional, depending on §9:**
  - an on-board buzzer;
  - an RTC with a coin cell;
  - a 2-pin output for a wired room-door lamp.
- **Pins left after GPIO3, 4, 5 and 8:**
  - relay on GPIO6 or 7, which have no strapping role;
  - button on GPIO9 (BOOT), shared;
  - buzzer on GPIO10.

## 8. Work order (phases)

| # | Phase | Result |
|---|---|---|
| 1 | Bench: measure EV1527 hold behaviour (gap between frames, does it stop after N s?) on the remotes you will sell | Decides if "hold 10 s" is reliable |
| 2 | Receiver firmware 0.2: relay + modes, hold-to-attend, time sync, history in LittleFS, escalation | Standalone product works with a siren (set-up A) |
| 3 | Receiver joins the JQ ESP-NOW protocol + Wi-Fi path; token display `nursecall` env: voice phrases, BED display, attend | Set-up B works offline |
| 4 | Panel firmware 0.8.0: vertical list scroll | Multiple calls scroll bottom to top |
| 5 | Jenix Nurse Call app (Android): live calls, attend, history, beds, staff, LAN foreground service | Phones notified without internet |
| 6 | VPS: MQTT events → push to assigned nurses; activate PID `JNX-RFNC-C3-01` | Notifications over internet |
| 7 | Receiver PCB rev 1 (relay, terminals, power) → fit check → fab package | Production hardware |

Phases 2 and 7 can run in parallel once Q1–Q4 are answered.

## 9. Decisions (answered 2026-12-12)

1. **Attend gesture:** hold the bed button for 10 s, for now.
   - Later, by firmware only (no hardware change), either:
     - a 2-button remote, with one button to call and one to cancel; or
     - a nurse "master remote": press the bed button, then the master button, to cancel.
2. **Relay:** set from the app.
   - The default is **one 0.2 s pulse** per new call.
   - The user can change it, for example to on for 1 minute and then off, or on until
     attended.
3. **Beds per receiver: 32.**
4. **App:** its own app and web page, like Jenix School Bell. It also loads inside Jenix One
   later.
5. **Clock:** no RTC chip.
   - Internet time when available; it wins over everything else.
   - Otherwise the time of the app or of a PC's browser on the same network, with the time
     zone set in the app.
   - After a power cut without internet, the first phone or PC that connects sets the time
     again.
6. **Display speech:** English only.
7. **Wards:** wards are a list set in the app.
   - When a bed button is set up, the app offers the list to pick from, so one receiver can
     serve several wards.
   - Nurses are assigned to one or more wards from the same list.

## 10. Progress

- **Receiver firmware 0.2.0 (phase 2), done 2026-12-12:**
  - 32 beds; hold-to-attend; the relay modes above; overdue reminder;
  - clock sync; ward list; real times and the attend method on every call;
  - web page updated.
  - Built (RAM 28.9 %, flash 74 %); native tests pass; **not yet run on a board**.
  - Release files: `releases/0.2.0/`.
- **Receiver 0.2.1 + phone app 0.1.0 (demo build), done 2026-12-12:**
  - firmware: CORS, edit/remove a bed, LAN IP in status. Files: `releases/0.2.1/`.
  - app `app/` (Capacitor 7 + React, id `one.jenix.nursecall`, School Bell scaffold):
    Calls (live, 2 s poll, alarm + vibration + notification, Attend with the nurse's name,
    wards this phone follows), Beds (learn by one press, ward chips, edit/remove),
    History (response times, who and how), Settings (relay mode and test, hold and
    late times, wards, hospital Wi-Fi). Sets the receiver clock from the phone.
  - App 0.1.1: background alarm. `NurseAlertService` (foreground service, type
    connectedDevice) polls the receiver every 3 s over Wi-Fi with the app closed or the phone
    locked; a new/late call plays the alarm at alarm volume, vibrates and posts a notification
    with Attend / Silence; repeat press = short reminder; "receiver not reachable" after 60 s.
    Starts again after reboot. On by default, switch in Settings > This phone. Holds a wake
    lock, so the nurse station phone should stay on charge.
  - Debug APK only. Still to do for a store release: own icon and signing key. Play Store
    needs the foreground-service declaration (connected device) and the battery exemption
    reason.
- **Bench test on a real board, 2026-12-20 (fw 0.2.1 → 0.2.2), all passed:**
  C3 SuperMini + SRX882 (`JNX-RFNC-04C8`, COM9), EV1527 remote `0x3657E8` paired as Bed 1, relay on GPIO7.
  - pair; press opens a call; press again = repeat (same call); overdue at 3 min; attend from the app (API);
    relay clicks (confirmed by owner); short tap after attending opens a new call.
  - Hold-to-attend: at 10 s it worked; at 3 s it failed twice because a "3 s" hold by feel is ~2.7–2.9 s
    on air → **default now 2 s** (owner chose a short hold over "5 presses": patients tap repeatedly).
  - 0.2.2 fixes: onboard LED (GPIO8) does the fast "attended" blink (it only went to GPIO5 before);
    call IDs continue after reboot (CALL-01-00000002 was reused).
  - Known: clock lost on reboot (no RTC; app/internet sets it, by design). A patient's press can be
    lost while a nurse holds another remote (same 433.92 MHz air) — hold kept short; app attend preferred.
  - Native unit tests (`pio test -e native`) do not build: `RelayService.h` includes `driver/gpio.h`
    (pre-existing, to fix).
- **SmartCall app 0.2.0 on a Xiaomi phone (23076RN4BI), 2026-12-20:** add receiver, add button, calls, history,
  late reminder all OK. Background alarm rings with the app closed **only after** Autostart ON, battery
  "No restrictions" and the app locked in Recents: MIUI "clear all" (OneKeyClean) kills the app and its
  foreground service otherwise. The app shows these steps on Xiaomi/Oppo/Vivo/Realme/Huawei phones;
  **put them in the customer installation guide.** Confirmed: with Autostart on but not locked, "clear all" delays alerts ~70 s (service restart); locked in Recents = rings immediately after "clear all". Reinstalling the app also stops the service (~1 min to restart).
- **Next:**
  - then phase 3, the token display link: speech "Bed number 12" and calls scrolling bottom to top;
  - the receiver PCB (phase 7) can start in parallel. It needs a pull-down on GPIO7 so the
    relay stays off while the board boots.
