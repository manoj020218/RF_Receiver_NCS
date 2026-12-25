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

## Rev 2.1 (JNX-RFNC rev 2.1) - 58 x 65.6 mm - for production (owner 2026-12-24)

Same generators as rev 2, output in `receiver_rev21/` (fab: `receiver_rev21/fab/JNX-RFNC_rev2.1_gerber.zip`).
BOM + pick-and-place for the SMT assembler: `receiver_rev21/fab/JNX-RFNC_rev2.1_BOM.csv` / `_CPL.csv`
(`BOARD_DIR=receiver_rev21 python make_bom.py`). Column "Part rule": EXACT PART = no substitution, SPEC MUST MATCH =
any brand meeting the note, GENERIC = any brand. Edit the notes in `make_bom.py` (NOTES), not in the CSV.
Changes from rev 2 (everything else, incl. pins and firmware, is the same):
- **SIREN OUT terminal** (J3, 2-pin 5.08 mm screw, right edge, "+" / "-") replaces the 3.5 mm jack:
  + = 5 V through the relay and F2 (0.5 A PTC), - = GND. A 5 V strobe / buzzer screws straight in.
- **RS485 = 3.3 V SMD strip** along the bottom edge, laid out like the sold TTL-RS485 modules: R11, U3
  SP3485/MAX3485 (SOIC-8, 3.3 V), C9, F3/F4 PTC 1206 50 mA in A/B, D5 SM712, R12/R13 bias (optional), R14 +
  JP2 TERM, J6 screw terminal (GND B A) at the right end. RO goes straight to IO10 (no divider), DI = IO1,
  DE+/RE = IO6 (R11 pull-down = receive). **No jumper block**: with U3 not fitted IO1/IO10/IO6 are free on J7.
  Cheaper than the DIP MAX485 + 2 x SMAJ, and the PTCs survive 24 V wired to A or B by mistake.
- **RS485 link LEDs** in the strip (no GPIO used), fit together with U3:
  D6 **RX green** (3V3 - R15 1k - LED - RO): lights while bus data arrives.
  D7 **TX red** (DE - R16 1k - LED - GND): lights while this board answers.

  | RX green | TX red | Meaning at site |
  |---|---|---|
  | off | off | no bus / master off / A-B open |
  | blinking | blinking | **link OK** (polled and answering) |
  | blinking | off | data arrives but this board never answers: address, baud, firmware |
  | mostly solid | any | **A and B swapped** (idle bus reads inverted; bias is at the master) |

  Use green parts with Vf about 2 V (570 nm, not 525 nm InGaN, which is dim at 3.3 V).
- Board 1 mm shorter than rev 2 (J7 and H3 moved up, RS485 strip 14.4 mm with the LED row).
- Reusable block: `lib/Jenix_Blocks.kicad_blocks/RS485_3V3_STRIP.kicad_block` (`jenix_blocks.rs485_3v3_schematic`,
  `rs485_strip_layout`, `rs485_strip_silk`; rebuild with `make_rs485_block.py` / `make_rs485_block.py pcb`).

## Rev 2 (JNX-RFNC rev 2) - ESP32-C3-WROOM-02 + AMS1117, 58 x 66.6 mm - superseded by rev 2.1 (files kept in receiver_rev2/, git 7a71a60)

Generated by `make_schematic_rev2.py` -> `make_pcb_rev2.py` -> `route_pcb.py` (+ `finish_nets.py` for the last
connections Freerouting leaves open) -> `pour_gnd.py` -> `export_fab.py` (all with `BOARD_DIR=receiver_rev2`).
Fab files: `receiver_rev2/fab/JNX-RFNC_rev2_gerber.zip` (2 layers). DRC: 0 unconnected, 0 clearance, 0 parity;
only notes = J3 jack and U1 antenna past the board edge (intended).

- U1 ESP32-C3-WROOM-02 (no thermal vias): **antenna hangs ~6 mm past the left edge** (Espressif layout, no
  copper under it). Keep metal > 10 mm from the antenna; the enclosure must not press on the overhang.
- RF module J2 at the top right, far from the antenna. U2 AMS1117-3.3, C5 10 uF in, C6 22 uF out.
- **5 V input J1 (right side, "GND +5V") -> F1 PTC 1.5 A -> +5V. No series diode** (an SS34 drops 0.3-0.45 V):
  reverse polarity makes D2 (SMBJ6.0A TVS) conduct and F1 trips; it resets when the polarity is corrected.
- F2 PTC 0.5 A feeds the relay COM -> jack Tip (+5 V out): protects the board when the plug shorts Tip to sleeve
  while being inserted, or the strobe/buzzer is faulty.
- Tracks: 0.8 mm (power, relay), 0.4 mm / 0.25 mm gap (vias 1.1/0.6) for the "Signal" class (MCU lines).
- **Flashing:** J4 PROG = GND TX RX 5V (USB-TTL, cross TX/RX). Top-left: **J5 = EN + GND**, **J8 = IO9 + GND**
  (each pair has its own GND, usable with the USB-TTL plugged in). Jumper cap on J8, short J5 once, flash,
  remove the J8 cap, short J5 once more. Do not power from DC IN and the adapter's 5 V together.
- **J7 SPARE IO** (3.3 V only, no protection): 3V3, IO1, IO3, IO19, IO18, IO10, IO6, GND (module pin order).
- **RS485 section** (fit only when used, "RS485" box on the top silkscreen): MAX485 DIP-8 on 5 V, JP1 2x3 jumpers
  TX=IO1 -> DI, RX=IO10 <- RO (via 1k/2k divider), DE=IO6 -> DE+/RE (10k pull-down = receive). Jumpers off =
  IO1/IO10/IO6 free as DI/DO. JP2 TERM = 120R terminator (fit only at the two ends of the bus). R12/R13 680R bias
  and D5/D6 SMAJ6.5CA TVS optional. J6 screw terminal: GND B A (labels also on the back). No RS485 firmware yet.
- Mounting: 4 x M3 (top middle, top right, left middle, bottom right).
- Firmware: `kRelayActiveLow = false` (S8050 driver, HIGH = relay on), as on rev 1.

## Reusable block: RS485_MAX485

`lib/Jenix_Blocks.kicad_blocks/RS485_MAX485.kicad_block/` (schematic + layout + description). Add once in KiCad:
Preferences > Manage Design Block Libraries > add `PCB/lib/Jenix_Blocks.kicad_blocks`, then place it from the Design Blocks panel.
Interface nets: RS485_TX, RS485_RX, RS485_DE (MCU side of JP1), +5V, GND. In generator scripts use `jenix_blocks.py`
(`rs485_schematic`, `rs485_layout`, `rs485_silk`). Rebuild the block: `python make_rs485_block.py` (schematic) and
KiCad python `make_rs485_block.py pcb` (layout, cut from the routed rev 2 board).
