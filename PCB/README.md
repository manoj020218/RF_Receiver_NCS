# SmartCall RF receiver PCB (JNX-RFNC rev 1)

Made the same way as the Token Display rev 2.1 board: Python scripts generate the KiCad files, Freerouting
routes them, and kicad-cli makes the fab files. **Edit the scripts, not the KiCad files**, then run them again:

```
python PCB/make_schematic.py                                  # schematic (+ ERC: kicad-cli sch erc)
kicad-cli sch export netlist -o PCB/receiver_rev1/receiver_rev1.net PCB/receiver_rev1/receiver_rev1.kicad_sch
"C:/Program Files/KiCad/10.0/bin/python.exe" PCB/make_pcb.py   # placement, outline, antenna keep-out
ROUTE_LAYERS=2 ".../python.exe" PCB/route_pcb.py              # Freerouting, best of N runs
".../python.exe" PCB/pour_gnd.py                              # GND pour (bottom) + DRC
".../python.exe" PCB/export_fab.py                            # Gerbers + drill zip, previews
```

Fab files: `receiver_rev1/fab/` (JNX-RFNC_rev1_gerber.zip, BOM, schematic PDF, previews).
Board 74 x 48 mm, 2 layers, 0.8 mm tracks, 0.4 mm gaps, 0.6 mm vias, 4 x M3 holes. All tracks are routed;
DRC has 0 copper errors (only silkscreen notes).

## What is on it

| Part | Job | Pin |
|---|---|---|
| U1 ESP32-C3 SuperMini | Wi-Fi, BLE, web page | antenna at the left board edge, copper keep-out under it |
| J2 4 holes, 2.54 mm | ready-made 433 MHz receiver (IPS300 / RXB6: GND DATA DATA VDD) | J2-1 VDD (square, 3V3), 2-3 DATA -> IO4, 4 GND |
| SW1 6x6 button + R1 10k | factory reset (hold 10 s) | IO0 to GND |
| D3 3 mm LED + R2 330 | status | IO5, HIGH = on |
| Q1 S8050 + R3 1k + R4 10k, D4 1N4148 | drives K1 (R4 keeps it off while booting) | IO7, **HIGH = on** |
| K1 SRD-05VDC-SL-C 5 V relay, F2 PTC 0.5 A | COM <- +5 V, NO -> jack Tip | |
| J3 3.5 mm TRRS jack, SMD (PJ-320D) | 5 V strobe / buzzer plugs straight in | Tip = +5 V on a call, Ring 1 / Ring 2 / Sleeve = GND |
| J1 2 pins, 2.54 mm | DC 5 V in (adaptor, 1 A) | 1 = +5V, 2 = GND |
| F1 PTC 1.5 A, D1 SS34, D2 SMBJ6.0A, C1 470 uF, C2 100 nF | input protection, bulk | |

## Check before ordering

1. **Firmware:** this board drives the relay HIGH = on (through Q1). The bench firmware has
   `kRelayActiveLow = true` (`firmware/src/board/BoardConfig.h`) for the low-trigger relay module: build this board
   with `false`. GPIO3 (the old SRX882 CS) is not connected here.
2. **Jack:** footprint is KiCad's `Jack_3.5mm_PJ320D_Horizontal`. Put the jack you bought on the 1:1 print
   (`fab/bottom_copper_check.pdf` / top copper) and check the 4 pads and 2 pegs line up.
3. **Relay:** KiCad's SRD Form C pair (pin 1 COM, 2/5 coil, 3 NO, 4 NC). With the coil off, COM-NC should
   beep on a meter and COM-NO not.
4. **RF module:** pin 1 (square) = VDD. Hold the module over J2: its VDD pin must sit on the square pad.
