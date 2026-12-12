# Nurse call receiver 0.2.0: flashing

The board is an ESP32-C3 SuperMini with an SRX882S (DATA on GPIO4, CS on GPIO3). The relay
driver goes on GPIO7.

**Fresh board** (one file, which also wipes the remote list):

    esptool.py --chip esp32c3 --port COMx write_flash 0x0 JNX-NurseCall-Receiver-0.2.0-full.bin

**Update a board that already runs this firmware** (keeps settings and remotes):

    esptool.py --chip esp32c3 --port COMx write_flash 0x10000 JNX-NurseCall-Receiver-0.2.0-app.bin 0x310000 JNX-NurseCall-Receiver-0.2.0-webui-littlefs.bin

This can also be done from the web page: Local Firmware File, then the app .bin only.

| File | Offset | sha256 |
|---|---|---|
| JNX-NurseCall-Receiver-0.2.0-full.bin | 0x0 | ec160ca44b22f7475ba06f51a2510400e49e8d49b769dda85b570f3900480665 |
| JNX-NurseCall-Receiver-0.2.0-app.bin | 0x10000 | 1ed9e8a074ec6b16e3993a636cc2be472f4c9bd8dd6b049d7b95481c7b6f975b |
| JNX-NurseCall-Receiver-0.2.0-webui-littlefs.bin | 0x310000 | 6896d29b45aa440e28799a415e624a9e5408da2799e0261473fa1602fd94a58d |

Coming from 0.1.0, the saved remotes and calls are in the old format. They are dropped, so
learn the remotes again.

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
