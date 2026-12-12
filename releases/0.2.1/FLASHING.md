# Nurse call receiver 0.2.1: flashing

The board is an ESP32-C3 SuperMini with an SRX882S (DATA on GPIO4, CS on GPIO3). The relay
driver goes on GPIO7.

**Fresh board** (one file, which also wipes the remote list):

    esptool.py --chip esp32c3 --port COMx write_flash 0x0 JNX-NurseCall-Receiver-0.2.1-full.bin

**Update a board that already runs this firmware** (keeps settings and remotes):

    esptool.py --chip esp32c3 --port COMx write_flash 0x10000 JNX-NurseCall-Receiver-0.2.1-app.bin 0x310000 JNX-NurseCall-Receiver-0.2.1-webui-littlefs.bin

This can also be done from the web page: Local Firmware File, then the app .bin only.

| File | Offset | sha256 |
|---|---|---|
| JNX-NurseCall-Receiver-0.2.1-full.bin | 0x0 | 7e7c461345febccc7747edad495077d8398269465ad600204b2385651b4acdd3 |
| JNX-NurseCall-Receiver-0.2.1-app.bin | 0x10000 | 2865c92af866c6fd8abd71dcfc9e8b045161ecdb44b0e65012768fecc1824f9c |
| JNX-NurseCall-Receiver-0.2.1-webui-littlefs.bin | 0x310000 | a5db262879adc7b97a1b2ce7e6db3f25fe8bfea5f1041c1cd7b60712598ea367 |

From 0.2.0 the update keeps remotes and settings. From 0.1.0 the saved remotes are dropped:
learn them again.

## Demo with the phone app

1. Install `JenixNurseCall-0.1.1-debug.apk` on the phone (allow notifications when asked).
2. Join the receiver's Wi-Fi `JNX-RFNC-xxxx`, open the app, tap **Connect to receiver**.
3. Beds > **Add a bed button**: type the bed number, tap Next, press the remote once.
4. Settings: the relay is "Short pulse", 0.2 s, 1 pulse. Tap **Test relay now**: the
   strobe/siren switches.
5. Press the remote: the phone rings and vibrates, the call shows in red, the relay pulses.
6. Attend from the phone, or hold the remote 10 s. History shows the response time.

## Bench test

1. Power up and join the AP `JNX-RFNC-xxxx` (password 1234567890). Open http://192.168.4.1.
2. The Clock line in "Nurse Call Settings" changes to "set from a phone / PC" within a few
   seconds.
3. Add wards (for example `General, ICU`) and save. Learn a remote and pick a ward and bed
   number.
4. Press the remote once:
   - the call appears with bed, ward and time;
   - GPIO7 goes high for 0.2 s; check with an LED + 1k resistor, or the relay board.
5. Press it again briefly. "Presses" goes to 2 after you let go.
6. Hold it for 10 s or more:
   - the external LED (GPIO5) blinks fast;
   - the call moves to Attended with "holding the bed button" and the response time.
7. Leave a call open for 3 min. It shows OVERDUE and the relay pulses again.

**Measure on the bench (plan phase 1):**
- How long each remote keeps sending while held.
- Whether any remote model pauses longer than 0.7 s between frames during a hold. If one
  does, the hold breaks into separate presses; raise `kEv1527PressGapMs` in
  `src/app/AppControllerEvents.cpp`.
7. Close the app (swipe it away) and lock the phone. Press the remote: the phone rings at
   alarm volume (also on silent) and shows "Bed N is calling" with **Attend**. Settings >
   This phone: if it says battery saving may stop the alarm, tap "Allow background running".
