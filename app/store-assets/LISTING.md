# Google Play listing: Jenix SmartCall (one.jenix.smartcall)

**App name (30):** Jenix SmartCall
**Short description (80):** One touch for Nurse, Waiter, Peon. Wireless call buttons with alarm on your phone.

**Full description:**
Jenix SmartCall is the app for the Jenix Smart Service Call and Wireless Calling and Alert system.
Wireless call buttons on beds, tables, rooms or desks send a call to the Jenix SmartCall receiver.
Staff see every call on their phone at once, with a loud alarm, even when the app is closed.

Four modes, one system:
• Hospital: nurse call from each bed, toilet help and SOS
• Hotel: room service, laundry and housekeeping calls from each room
• Restaurant: call the waiter, ask for the bill or water from each table
• Office: call the peon for tea, water or cleaning from each desk or cabin

Features:
• Live list of open calls, newest and late calls first
• Loud alarm and notification for new, repeated and late calls, also with the app closed
• Mark calls attended from the phone, or by holding the button at the bed or table
• Cancel button on 4-button table bells closes the call
• Response-time history: who attended, how long it took
• Learn new call buttons in seconds from the app
• Set up the receiver over Bluetooth or its own Wi-Fi
• Update the receiver's firmware from the phone
• Works on the local Wi-Fi with no internet and no account

Needs a Jenix SmartCall receiver and Jenix wireless call buttons.

**Category:** Business (or Medical)  ·  **Contact:** Jenix India
**Graphics:** icon-512.png, feature-graphic-1024x500.png, phone screenshots (Calls, Buttons, History, Settings → Used for)

## Declarations Play will ask for
- **Foreground service (connected device):** the background alarm keeps polling the receiver on the local Wi-Fi so a
  call rings with the app closed. A short video is needed: turn on "Ring when the app is closed", close the app, press
  a call button, phone rings (same as the Guard Patrol FGS video).
- **Bluetooth:** only to set up the receiver's Wi-Fi; no location use (Android 12+: neverForLocation).
- **Data safety:** no data collected or shared; everything stays on the phone and the receiver (no account, no server).
- **Battery optimisation exemption** (REQUEST_IGNORE_BATTERY_OPTIMIZATIONS): alarm app for staff call alerts.
