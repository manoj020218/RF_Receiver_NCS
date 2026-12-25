"""BOM + pick-and-place for the SMT fabricator, from the KiCad netlist (owner 2026-12-25: the BOM we send must say which
parts are specific to this product, so the assembler does not swap them for a "similar" part).

    BOARD_DIR=receiver_rev21 python PCB/make_bom.py        -> <board>/fab/<NAME>_BOM.csv + <NAME>_CPL.csv

Columns: Item, Designators, Qty, Value, Package, Mount (SMT / THT), Part rule, Spec / note for the assembler,
Example part, Fit. Part rule:
    EXACT PART       - only this part number (or the listed equivalents); no substitution without asking Jenix
    SPEC MUST MATCH  - any brand, but every value in the note must be met
    GENERIC          - any brand, standard part
"""
import csv
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BOARD = os.environ.get("BOARD_DIR", "receiver_rev21")
NAME = {"receiver_rev2": "JNX-RFNC_rev2", "receiver_rev21": "JNX-RFNC_rev2.1"}.get(BOARD, BOARD)
CLI = r"C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
EX, SP, GN = "EXACT PART", "SPEC MUST MATCH", "GENERIC"
RS485 = "RS485 variant only (else DNP)"

# key: reference (checked first) or value -> (rule, note, example part, fit)
NOTES = {
    "U1": (EX, "ESP32-C3-WROOM-02 with PCB antenna, 4 MB flash. Not the -02U (IPEX) version. Supplied blank: Jenix flashes "
               "the firmware after assembly. Keep the antenna end free of metal.", "Espressif ESP32-C3-WROOM-02-N4", "Fit"),
    "U2": (SP, "3.3 V FIXED LDO, SOT-223, 1 A.", "AMS1117-3.3", "Fit"),
    "U3": (EX, "3.3 V RS485 transceiver, SOIC-8. Do NOT fit MAX485 / SP485 (5 V parts): they do not work at 3.3 V.",
           "SP3485EN-L/TR or MAX3485ESA+", RS485),
    "D5": (EX, "SM712 asymmetric RS485 TVS (-7 / +12 V), SOT-23, pin 3 = common. Not a generic SOT-23 TVS / ESD diode.",
           "Semtech SM712.TCT", RS485),
    "D6": (SP, "LED GREEN 1206, 565-575 nm (yellow-green), Vf about 2.0-2.2 V. NOT 520-525 nm bright green "
               "(Vf about 3 V, too dim at 3.3 V). Cathode mark as on silkscreen.", "", RS485),
    "D7": (SP, "LED RED 1206, 620-630 nm, Vf about 2.0 V. Cathode mark as on silkscreen.", "", RS485),
    "F3": (SP, "Resettable PTC fuse 1206, hold 0.05 A, Vmax at least 30 V (the bus +V may be wired to A/B by mistake). "
               "Confirm Vmax with the supplier before buying.", "", RS485),
    "D2": (EX, "TVS unidirectional 6.0 V standoff, SMB, cathode band as on silkscreen.", "SMBJ6.0A", "Fit"),
    "D4": (SP, "Switching diode, SOD-123 package (not SOD-323 1N4148WS). Cathode band as on silkscreen.", "1N4148W", "Fit"),
    "Q1": (SP, "NPN 0.5 A, TO-92 with pinout E-B-C (flat face towards you, left to right). Check the pinout of the lot: "
               "C-B-E versions must not be used.", "S8050 (E-B-C)", "Fit"),
    "K1": (EX, "Relay 5 V coil, SPDT, Songle footprint.", "SONGLE SRD-05VDC-SL-C", "Fit"),
    "F1": (SP, "PTC resettable fuse, radial 5.08 mm, hold 1.5 A, Vmax at least 16 V.", "", "Fit"),
    "F2": (SP, "PTC resettable fuse, radial 5.08 mm, hold 0.5 A, Vmax at least 16 V.", "", "Fit"),
    "D3": (GN, "LED 3 mm THT, red diffused (status).", "", "Fit"),
    "C1": (SP, "Aluminium electrolytic 220 uF 16 V or higher, 105 C, D6.3 mm, pitch 2.5 mm.", "", "Fit"),
    "C5": (SP, "Aluminium electrolytic 10 uF 16 V or higher, 105 C, D5 mm, pitch 2.0 mm.", "", "Fit"),
    "C6": (SP, "Aluminium electrolytic 22 uF 16 V or higher, 105 C, D5 mm, pitch 2.0 mm.", "", "Fit"),
    "C4": (SP, "MLCC 10 uF 1206, X5R or X7R, 16 V or higher.", "", "Fit"),
    "100nF": (GN, "MLCC 100 nF 1206 X7R 50 V.", "", "Fit"),
    "1uF": (GN, "MLCC 1 uF 1206 X7R 25 V or higher.", "", "Fit"),
    "R12": (GN, "Bias resistor 680 R 1206. Fit ONLY on the board at the bus master end (order note); default DNP.", "", "DNP"),
    "R14": (GN, "Resistor 120 R 1206 1% (terminator, used with jumper JP2).", "", RS485),
    "J3": (SP, "Screw terminal 2 pin, 5.08 mm pitch, 300 V / 10 A class (KF128 / MKDS 1.5 equivalent), wire entry to the "
               "board edge.", "", "Fit"),
    "J6": (SP, "Screw terminal 3 pin, 5.08 mm pitch (KF128 / MKDS 1.5 equivalent), wire entry to the board edge.", "", RS485),
    "J2": (GN, "2.54 mm header 1x4 for the 433 MHz receiver module (IPS300 / RXB6, supplied by Jenix).", "", "Fit"),
    "JP2": (GN, "2.54 mm header 1x2 + one jumper shunt supplied loose (fit the shunt only on the last board of the bus).",
            "", RS485),
    "J7": (GN, "2.54 mm male header 1x8, straight (spare IO).", "", "Fit"),
    "SW1": (GN, "Tactile switch 6 x 6 mm THT, 4 pin.", "", "Fit"),
    "J1": (GN, "2.54 mm male pin header 1x2, straight: 5 V power input.", "", "Fit"),
}
NOTES["F4"] = NOTES["F3"]
NOTES["R13"] = NOTES["R12"]
RS485_REFS = {"U3", "R11", "C9", "F3", "F4", "D5", "R12", "R13", "R14", "R15", "R16", "D6", "D7", "JP2", "J6"}
SKIP = ("H",)                                   # mounting holes: not parts

SMD_HINT = ("_1206_", "SOT-", "SOIC", "SOD-", "D_SMA", "D_SMB", "TO-263", "L_12x12", "WROOM")


def parts(net):
    t = net.read_text(encoding="utf-8")
    return re.findall(r'\(comp\s*\(ref "([^"]+)"\)\s*\(value "([^"]*)"\)\s*\(footprint "([^"]*)"\)', t)


def natkey(r):
    m = re.match(r"([A-Z]+)(\d+)", r)
    return (m.group(1), int(m.group(2))) if m else (r, 0)


def main():
    d = HERE / BOARD
    fab = d / "fab"
    fab.mkdir(exist_ok=True)
    groups = {}
    for ref, val, fp in parts(d / f"{BOARD}.net"):
        if ref.startswith(SKIP) and not ref.startswith("HDR"):
            continue
        note = NOTES.get(ref) or NOTES.get(val)
        if note is None:
            if ref[0] == "R":
                note = (GN, f"Resistor {val} 1206, 1%, 1/4 W.", "", "Fit")
            elif ref[0] == "J":
                note = (GN, "2.54 mm male pin header, straight (programming / service).", "", "Fit")
            else:
                note = (GN, "", "", "Fit")
        rule, text, example, fit = note
        if ref in RS485_REFS and fit == "Fit":
            fit = RS485
        package = fp.split(":")[-1]
        mount = "SMT" if any(h in package for h in SMD_HINT) else "THT"
        key = (val, package, rule, text, example, fit, mount)
        groups.setdefault(key, []).append(ref)
    rows = sorted(groups.items(), key=lambda kv: (kv[0][6] != "SMT", natkey(sorted(kv[1], key=natkey)[0])))
    out = fab / f"{NAME}_BOM.csv"
    with open(out, "w", newline="", encoding="utf-8-sig") as f:      # utf-8-sig: opens cleanly in Excel
        w = csv.writer(f)
        w.writerow([f"Jenix {NAME} - BOM for assembly (per board). Part rule: EXACT PART = no substitution without asking "
                    "Jenix; SPEC MUST MATCH = any brand meeting every value in the note; GENERIC = any brand."])
        w.writerow(["General: resistors 1206 1% 1/4 W, MLCC X7R unless noted. DNP = do not place. Polarity (diodes, "
                    "LEDs, electrolytics, ICs) as on the silkscreen. RS485 parts only for the RS485 variant."])
        w.writerow([])
        w.writerow(["Item", "Designators", "Qty", "Value", "Package", "Mount", "Part rule", "Spec / note for the assembler",
                    "Example part", "Fit"])
        for i, ((val, package, rule, text, example, fit, mount), refs) in enumerate(rows, 1):
            refs = sorted(refs, key=natkey)
            w.writerow([i, ", ".join(refs), len(refs), val, package, mount, rule, text, example, fit])
    print("BOM:", out, len(rows), "lines")
    cpl = fab / f"{NAME}_CPL.csv"
    r = subprocess.run([CLI, "pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both",
                        "--exclude-dnp", "-o", str(cpl), str(d / f"{BOARD}.kicad_pcb")], capture_output=True, text=True)
    print("CPL:", cpl if r.returncode == 0 else r.stderr.strip())


if __name__ == "__main__":
    sys.exit(main())
