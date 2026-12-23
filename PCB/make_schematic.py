"""Schematic of the Jenix SmartCall RF receiver board (JNX-RFNC rev 1), same method as the Token Display.

    python PCB/make_schematic.py   -> PCB/receiver_rev1/receiver_rev1.kicad_sch (+ project, lib tables)

Parts (owner 2026-12-22): ESP32-C3 SuperMini, ready-made 433 MHz receiver module on 4 holes 2.54 mm
(IPS300 / RXB6 type: GND DATA DATA VDD), 6x6 reset button, 3 mm status LED, 5 V in on a 2.54 mm header,
on-board 5 V relay that puts +5 V on the Tip of an SMD 3.5 mm TRRS jack (Ring 1, Ring 2, Sleeve = GND),
so a 5 V strobe / buzzer plugs straight in. Pins follow the bench firmware (fw 0.5.x board table):
RF DATA IO4, status LED IO5 (active HIGH), reset button IO0 (to GND), relay IO7.
Connections are made with net labels and power symbols on short wire stubs, so ERC checks every pin.
"""
import json
import re
import uuid
from datetime import date
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "receiver_rev1"
PROJECT = OUT.name
STOCK = Path(r"C:/Program Files/KiCad/10.0/share/kicad/symbols")
ROOT_UUID = "4d2f8a61-3b7c-4e0a-9a15-7c2e5b9d1f30"
G = 2.54
REV = "1"


def uid(): return str(uuid.uuid4())
def f(v): return f"{v:.4f}".rstrip("0").rstrip(".")


def block(text, name):
    i = text.find(f'(symbol "{name}"')
    if i < 0:
        raise KeyError(name)
    d = 0
    for j in range(i, len(text)):
        if text[j] == "(":
            d += 1
        elif text[j] == ")":
            d -= 1
            if d == 0:
                return text[i:j + 1]


def pins_of(blk):
    out = {}
    for m in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) (\d+)\).*?\(name "([^"]*)".*?\(number "([^"]*)"', blk, re.S):
        x, y, a, name, num = m.groups()
        out[num] = (name, float(x), float(y), int(a))
    return out


LIBS = {"Jenix_Modules:ESP32-C3_SuperMini": block((HERE / "lib" / "Jenix_Modules.kicad_sym").read_text(encoding="utf-8"), "ESP32-C3_SuperMini")}
for lib, n in [("Device", "R"), ("Device", "C"), ("Device", "C_Polarized"), ("Device", "D_Zener"), ("Device", "D_Schottky"),
               ("Device", "D"), ("Device", "LED"), ("Device", "Polyfuse"), ("Transistor_BJT", "Q_NPN_EBC"),
               ("Switch", "SW_Push"), ("Relay", "SANYOU_SRD_Form_C"), ("Connector_Audio", "AudioJack4"),
               ("Connector_Generic", "Conn_01x02"), ("Connector_Generic", "Conn_01x04"), ("Mechanical", "MountingHole"),
               ("power", "+5V"), ("power", "+3V3"), ("power", "GND"), ("power", "PWR_FLAG")]:
    LIBS[f"{lib}:{n}"] = block((STOCK / f"{lib}.kicad_sym").read_text(encoding="utf-8"), n)
PINS = {k: pins_of(v) for k, v in LIBS.items()}

items = []
pwr_count = [0]


def place(lib_id, ref, value, x, y, footprint="", fields_dy=None, fx=0.0):
    pins = PINS[lib_id]
    ys = [p[2] for p in pins.values()] or [0]
    top, bot = y - max(ys) - 3.81, y - min(ys) + 3.81
    if fields_dy:
        top, bot = y + fields_dy[0], y + fields_dy[1]
    hide_ref = ref.startswith("#")
    s = (f'  (symbol (lib_id "{lib_id}") (at {f(x)} {f(y)} 0) (unit 1)\n'
         f'    (exclude_from_sim no) (in_bom {"no" if hide_ref or ref.startswith("H") else "yes"}) (on_board {"no" if hide_ref else "yes"}) (dnp no)\n'
         f'    (uuid "{uid()}")\n'
         f'    (property "Reference" "{ref}" (at {f(x + fx)} {f(top)} 0) (effects (font (size 1.27 1.27)){" hide" if hide_ref else ""}))\n'
         f'    (property "Value" "{value}" (at {f(x + fx)} {f(bot)} 0) (effects (font (size 1.27 1.27))))\n'
         f'    (property "Footprint" "{footprint}" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))\n'
         f'    (property "Datasheet" "" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))\n')
    for num in pins:
        s += f'    (pin "{num}" (uuid "{uid()}"))\n'
    s += f'    (instances (project "{PROJECT}" (path "/{ROOT_UUID}" (reference "{ref}") (unit 1))))\n  )\n'
    items.append(s)
    return {num: (x + px, y - py, a) for num, (name, px, py, a) in pins.items()}


def wire(x1, y1, x2, y2):
    items.append(f'  (wire (pts (xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y2)})) (stroke (width 0) (type default)) (uuid "{uid()}"))\n')


def stub_end(pt, length=5.08):
    x, y, a = pt
    dx, dy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[a]
    ex, ey = x + dx * length, y + dy * length
    wire(x, y, ex, ey)
    return ex, ey, (dx, dy)


def label(pt, net):
    ex, ey, (dx, dy) = stub_end(pt)
    angle = {(-1, 0): 180, (1, 0): 0, (0, -1): 90, (0, 1): 270}[(dx, dy)]
    just = "right" if angle in (180, 270) else "left"
    items.append(f'  (label "{net}" (at {f(ex)} {f(ey)} {angle}) (fields_autoplaced yes)\n'
                 f'    (effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid "{uid()}"))\n')


def power(pt, net):
    ex, ey, (dx, dy) = stub_end(pt, 2.54)
    pwr_count[0] += 1
    lib = {"GND": "power:GND", "+5V": "power:+5V", "+3V3": "power:+3V3"}[net]
    down = net == "GND"
    place(lib, f"#PWR0{pwr_count[0]:02d}", net, ex, ey, fields_dy=(5.08, 6.35) if down else (-3.81, 3.81))


def flag(pt):
    pwr_count[0] += 1
    place("power:PWR_FLAG", f"#FLG0{pwr_count[0]:02d}", "PWR_FLAG", pt[0], pt[1], fields_dy=(-5.08, -3.81))


def nc(pt):
    items.append(f'  (no_connect (at {f(pt[0])} {f(pt[1])}) (uuid "{uid()}"))\n')


def text(s, x, y, size=1.27):
    s = s.replace('"', "'")
    items.append(f'  (text "{s}" (exclude_from_sim no) (at {f(x)} {f(y)} 0)\n'
                 f'    (effects (font (size {f(size)} {f(size)})) (justify left bottom)) (uuid "{uid()}"))\n')


def connect(pins, mapping):
    for num, pt in pins.items():
        net = mapping.get(num)
        if net is None:
            nc(pt)
        elif net in ("GND", "+5V", "+3V3"):
            power(pt, net)
        else:
            label(pt, net)


FP = "Jenix_Modules:"
R0207 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"
CDISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P2.50mm"

# ---------------- ESP32-C3 SuperMini ----------------
u1 = place("Jenix_Modules:ESP32-C3_SuperMini", "U1", "ESP32-C3 SuperMini", 30 * G, 30 * G, FP + "ESP32-C3_SuperMini")
connect(u1, {"5": None, "6": "RELAY_DRV", "8": "LED_STATUS", "9": "RESET_BTN", "13": "RF_DATA",
             "14": "+3V3", "15": "GND", "16": "+5V"})
flag(u1["14"])
text("ESP32-C3 SuperMini: Wi-Fi, BLE, web page (USB-C for the first flash). Antenna end: no copper under it.", 18 * G, 17 * G, 1.5)
text("Board pins (fw 0.5.x): RF DATA IO4, status LED IO5, reset IO0, relay IO7. Firmware: kRelayActiveLow = false on this board", 18 * G, 19 * G)

# ---------------- 433 MHz receiver module ----------------
j2 = place("Connector_Generic:Conn_01x04", "J2", "RF RX 433MHz (IPS300/RXB6)", 70 * G, 28 * G,
           "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical")
connect(j2, {"1": "+3V3", "2": "RF_DATA", "3": "RF_DATA", "4": "GND"})
c3 = place("Device:C", "C3", "100nF", 80 * G, 28 * G, CDISC, fx=3.81)
power(c3["1"], "+3V3")
power(c3["2"], "GND")
c4 = place("Device:C_Polarized", "C4", "10uF 16V", 86 * G, 28 * G, "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm", fx=3.81)
power(c4["1"], "+3V3")
power(c4["2"], "GND")
text("J2: ready-made 433 MHz receiver, 4 holes 2.54 mm. Module back: GND DATA DATA VDD -> J2 1 VDD (square), 2-3 DATA, 4 GND.", 62 * G, 19 * G)
text("Powered from the C3 3V3 pin (DATA stays 3.3 V for IO4). C3/C4 at the module: quiet supply = range.", 62 * G, 21 * G)

# ---------------- reset button + status LED ----------------
sw1 = place("Switch:SW_Push", "SW1", "RESET 6x6", 30 * G, 56 * G, "Button_Switch_THT:SW_PUSH_6mm", fields_dy=(-3.81, 3.81))
label(sw1["1"], "RESET_BTN")
power(sw1["2"], "GND")
r1 = place("Device:R", "R1", "10k", 40 * G, 56 * G, R0207, fx=3.81)
power(r1["1"], "+3V3")
label(r1["2"], "RESET_BTN")
text("SW1 to GND, R1 10k pull-up. Hold 10 s = factory reset (LEDs blink faster, release = erase).", 22 * G, 62 * G)
r2 = place("Device:R", "R2", "330", 52 * G, 54 * G, R0207, fx=3.81)
label(r2["1"], "LED_STATUS")
label(r2["2"], "LED_A")
d3 = place("Device:LED", "D3", "LED 3mm", 52 * G, 62 * G, "LED_THT:LED_D3.0mm", fields_dy=(-3.81, 3.81))
label(d3["2"], "LED_A")      # LED pin 2 = anode
power(d3["1"], "GND")       # pin 1 = cathode
text("D3 3 mm status LED on IO5 (HIGH = on), about 4 mA", 46 * G, 68 * G)

# ---------------- relay output -> 3.5 mm jack ----------------
k1 = place("Relay:SANYOU_SRD_Form_C", "K1", "SRD-05VDC-SL-C", 80 * G, 58 * G, "Relay_THT:Relay_SPDT_SANYOU_SRD_Series_Form_C",
           fields_dy=(-11.43, 11.43))
connect(k1, {"5": "+5V", "2": "RELAY_COIL", "1": "OUT_COM", "3": "JACK_TIP", "4": None})
q1 = place("Transistor_BJT:Q_NPN_EBC", "Q1", "S8050", 70 * G, 66 * G, "Package_TO_SOT_THT:TO-92_Inline_Wide", fx=5.08)
connect(q1, {"2": "Q1_B", "1": "GND", "3": "RELAY_COIL"})   # EBC: 1 E, 2 B, 3 C
r3 = place("Device:R", "R3", "1k", 62 * G, 60 * G, R0207, fx=3.81)
label(r3["1"], "RELAY_DRV")
label(r3["2"], "Q1_B")
r4 = place("Device:R", "R4", "10k", 62 * G, 70 * G, R0207, fx=3.81)
label(r4["1"], "Q1_B")
power(r4["2"], "GND")
d4 = place("Device:D", "D4", "1N4148", 90 * G, 66 * G, "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal", fields_dy=(-3.81, 3.81))
power(d4["1"], "+5V")       # cathode
label(d4["2"], "RELAY_COIL")
f2 = place("Device:Polyfuse", "F2", "PTC 0.5A", 96 * G, 52 * G, FP + "PTC_Radial_P5.08mm", fx=3.81)
power(f2["1"], "+5V")
label(f2["2"], "OUT_COM")
j3 = place("Connector_Audio:AudioJack4", "J3", "3.5mm TRRS (PJ-320D)", 104 * G, 62 * G,
           "Connector_Audio:Jack_3.5mm_PJ320D_Horizontal", fields_dy=(-8.89, 8.89))
connect(j3, {"T": "JACK_TIP", "R1": "GND", "R2": "GND", "S": "GND"})
text("Call alarm: IO7 HIGH -> R3 1k -> Q1 S8050 (TO-92) -> K1 5 V relay (D4 flyback). R4 10k keeps it OFF while the C3 boots.", 58 * G, 46 * G)
text("K1 COM <- F2 PTC 0.5 A <- +5V, NO -> jack Tip. Jack: Tip = +5 V on a call, Ring 1 / Ring 2 / Sleeve = GND.", 58 * G, 48 * G)
text("A 5 V strobe / buzzer on a 3.5 mm plug works directly. Tip is dead when idle, so plugging in cannot short +5 V.", 58 * G, 50 * G)

# ---------------- 5 V in ----------------
j1 = place("Connector_Generic:Conn_01x02", "J1", "DC 5V IN", 18 * G, 80 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j1["1"], "VIN_RAW")
power(j1["2"], "GND")
wire(j1["2"][0] - 2.54, j1["2"][1], j1["2"][0] - 2.54, j1["2"][1] + 2 * G)
pwr_count[0] += 1
place("power:PWR_FLAG", f"#FLG0{pwr_count[0]:02d}", "PWR_FLAG", j1["2"][0] - 2.54, j1["2"][1] + 2 * G, fields_dy=(1.27, 2.54))
f1 = place("Device:Polyfuse", "F1", "PTC 1.5A", 28 * G, 76 * G, FP + "PTC_Radial_P5.08mm", fx=3.81)
label(f1["1"], "VIN_RAW")
label(f1["2"], "VIN_F")
d1 = place("Device:D_Schottky", "D1", "SS34", 36 * G, 76 * G, "Diode_SMD:D_SMA_Handsoldering")
label(d1["2"], "VIN_F")
power(d1["1"], "+5V")
flag(d1["1"])
d2 = place("Device:D_Zener", "D2", "SMBJ6.0A", 46 * G, 78 * G, "Diode_SMD:D_SMB_Handsoldering", fields_dy=(-3.81, 3.81))
power(d2["1"], "+5V")
power(d2["2"], "GND")
c1 = place("Device:C_Polarized", "C1", "470uF 16V", 54 * G, 78 * G, "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", fx=3.81)
power(c1["1"], "+5V")
power(c1["2"], "GND")
c2 = place("Device:C", "C2", "100nF", 60 * G, 78 * G, CDISC, fx=3.81)
power(c2["1"], "+5V")
power(c2["2"], "GND")
text("DC 5 V (adaptor, 1 A) -> F1 PTC -> D1 SS34 (reverse) -> +5V. D2 TVS, C1 470uF bulk (relay + strobe), C2 100nF at the C3 5V pin.", 12 * G, 90 * G)

for i in range(4):
    place("Mechanical:MountingHole", f"H{i + 1}", "M3", (80 + 6 * i) * G, 82 * G, "MountingHole:MountingHole_3.2mm_M3", fields_dy=(-3.81, 3.81))

# ---------------- write ----------------
lib_symbols = ""
for name, blk in LIBS.items():
    short = name.split(":", 1)[1]
    lib_symbols += "    " + blk.replace(f'(symbol "{short}"', f'(symbol "{name}"', 1) + "\n"

sch = (f'(kicad_sch (version 20231120) (generator "eeschema") (generator_version "8.0")\n'
       f'  (uuid "{ROOT_UUID}")\n  (paper "A3")\n'
       f'  (title_block (title "Jenix SmartCall RF Receiver (JNX-RFNC)") (date "{date.today()}") (rev "{REV}")\n'
       f'    (company "Jenix") (comment 1 "ESP32-C3 SuperMini + 433 MHz receiver module + 5 V relay to 3.5 mm jack")\n'
       f'    (comment 2 "Generated by PCB/make_schematic.py - edit the script, not this file"))\n'
       f'  (lib_symbols\n{lib_symbols}  )\n' + "".join(items) +
       '  (sheet_instances (path "/" (page "1")))\n)\n')

OUT.mkdir(exist_ok=True)
(OUT / f"{PROJECT}.kicad_sch").write_text(sch, encoding="utf-8")
pro = OUT / f"{PROJECT}.kicad_pro"
pj = json.loads(pro.read_text(encoding="utf-8")) if pro.exists() else {"meta": {"filename": f"{PROJECT}.kicad_pro", "version": 1}}
classes = pj.setdefault("net_settings", {}).setdefault("classes", [])
default = next((c for c in classes if c.get("name") == "Default"), None)
if default is None:
    default = {"name": "Default", "priority": 2147483647}
    classes.append(default)
default.update({"clearance": 0.4, "track_width": 0.8, "via_diameter": 1.2, "via_drill": 0.6})   # Token Display rules
pj.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {}).update(
    {"min_clearance": 0.4, "min_track_width": 0.5})
pro.write_text(json.dumps(pj, indent=2) + "\n", encoding="utf-8")
(OUT / "sym-lib-table").write_text('(sym_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../lib/Jenix_Modules.kicad_sym")(options "")(descr "Jenix modules"))\n)\n', encoding="utf-8")
(OUT / "fp-lib-table").write_text('(fp_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../lib/Jenix_Modules.pretty")(options "")(descr "Jenix modules"))\n)\n', encoding="utf-8")
print(f"wrote {OUT / (PROJECT + '.kicad_sch')}")
