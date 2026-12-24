"""Schematic of the Jenix SmartCall RF receiver board rev 2.1 (JNX-RFNC): ESP32-C3-WROOM-02 on the board.

    python PCB/make_schematic_rev2.py   -> PCB/receiver_rev21/receiver_rev21.kicad_sch (+ project, lib tables)

rev 2.1 (owner 2026-12-24): RS485 = 3.3 V SOIC-8 transceiver + SM712 + PTCs, no jumper block; 3.5 mm jack replaced
by a 2-pin screw terminal "SIREN OUT" (+ = 5 V through the relay, - = GND). rev 2 stays in receiver_rev2/ (git 7a71a60).

Parts (owner 2026-12-22): ESP32-C3 SuperMini, ready-made 433 MHz receiver module on 4 holes 2.54 mm
(IPS300 / RXB6 type: GND DATA DATA VDD), 6x6 reset button, 3 mm status LED, 5 V in on a 2.54 mm header,
on-board 5 V relay that puts +5 V on the SIREN OUT terminal (rev 2: on the Tip of a 3.5 mm jack),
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
OUT = HERE / "receiver_rev21"
PROJECT = OUT.name
STOCK = Path(r"C:/Program Files/KiCad/10.0/share/kicad/symbols")
ROOT_UUID = "8b1e6c27-5a4d-4f93-b2c8-1d7e9a3f6c52"
G = 2.54
REV = "2.1"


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


LIBS = {"RF_Module:ESP32-C3-WROOM-02": block((STOCK / "RF_Module.kicad_sym").read_text(encoding="utf-8"), "ESP32-C3-WROOM-02"),
        # AMS1117-3.3 extends AP1117-15 in the stock library: same SOT-223 pins (1 GND, 2 VO, 3 VI)
        "Regulator_Linear:AP1117-15": block((STOCK / "Regulator_Linear.kicad_sym").read_text(encoding="utf-8"), "AP1117-15")}
for lib, n in [("Device", "R"), ("Device", "C"), ("Device", "C_Polarized"), ("Device", "D_Zener"), ("Device", "D_Schottky"),
               ("Device", "D"), ("Device", "LED"), ("Device", "Polyfuse"), ("Transistor_BJT", "Q_NPN_EBC"),
               ("Switch", "SW_Push"), ("Relay", "SANYOU_SRD_Form_C"), 
               ("Connector_Generic", "Conn_01x02"), ("Connector_Generic", "Conn_01x04"), ("Connector_Generic", "Conn_01x06"), ("Connector_Generic", "Conn_01x08"), ("Connector_Generic", "Conn_01x03"),
               ("Connector_Generic", "Conn_02x03_Odd_Even"), ("Interface_UART", "LTC2850xS8"), ("Device", "D_TVS"), ("Device", "D_TVS_Dual_AAC"), ("Mechanical", "MountingHole"),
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

FP = "Jenix_Modules:"
R1206 = "Resistor_SMD:R_1206_3216Metric_Pad1.30x1.75mm_HandSolder"
C1206 = "Capacitor_SMD:C_1206_3216Metric_Pad1.33x1.80mm_HandSolder"

# ---------------- ESP32-C3-WROOM-02 ----------------
u1 = place("RF_Module:ESP32-C3-WROOM-02", "U1", "ESP32-C3-WROOM-02 (4MB)", 30 * G, 34 * G, "Jenix_Modules:ESP32-C3-WROOM-02_NoVias")
connect(u1, {"1": "+3V3", "2": "EN", "3": "RF_DATA", "4": "LED_STATUS", "6": "RELAY_DRV", "7": "IO8_STRAP", "8": "IO9_BOOT",
             "9": "GND", "11": "U0RXD", "12": "U0TXD", "16": "IO2_STRAP", "18": "RESET_BTN", "19": "GND",
             "17": "IO1", "15": "IO3", "5": "IO6", "10": "IO10", "13": "IO18", "14": "IO19"})   # spare IO -> J7 (+ RS485 via JP1)
text("ESP32-C3-WROOM-02: Wi-Fi + BLE, PCB antenna at the board edge (no copper under or near it).", 18 * G, 17 * G, 1.5)
text("Same pins as rev 1 / fw 0.5.x: RF DATA IO4, status LED IO5, reset IO0, relay IO7 (kRelayActiveLow = false).", 18 * G, 19 * G)
r5 = place("Device:R", "R5", "10k", 12 * G, 50 * G, R1206, fx=3.81)
power(r5["1"], "+3V3")
label(r5["2"], "EN")
c8 = place("Device:C", "C8", "1uF", 18 * G, 50 * G, C1206, fx=3.81)
label(c8["1"], "EN")
power(c8["2"], "GND")
for i, (ref, net) in enumerate([("R6", "IO9_BOOT"), ("R7", "IO8_STRAP"), ("R8", "IO2_STRAP")]):
    r = place("Device:R", ref, "10k", (24 + 6 * i) * G, 50 * G, R1206, fx=3.81)
    power(r["1"], "+3V3")
    label(r["2"], net)
c7 = place("Device:C", "C7", "100nF", 44 * G, 50 * G, C1206, fx=3.81)
power(c7["1"], "+3V3")
power(c7["2"], "GND")
text("EN: R5 10k + C8 1uF = clean start (Espressif). IO9 / IO8 / IO2 strapping pins held HIGH by R6-R8 = normal boot.", 10 * G, 56 * G)

# ---------------- TTL flashing header ----------------
j5 = place("Connector_Generic:Conn_01x02", "J5", "RESET (EN / GND)", 12 * G, 62 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
connect(j5, {"1": "EN", "2": "GND"})
j8 = place("Connector_Generic:Conn_01x02", "J8", "BOOT (IO9 / GND)", 24 * G, 62 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
connect(j8, {"1": "IO9_BOOT", "2": "GND"})
j4 = place("Connector_Generic:Conn_01x04", "J4", "PROG (USB-TTL)", 12 * G, 70 * G, "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical")
connect(j4, {"1": "GND", "2": "U0TXD", "3": "U0RXD", "4": "+5V"})
text("J4 USB-TTL: 1 GND, 2 TX (to adapter RX), 3 RX (to adapter TX), 4 5V (adapter 5V; leave DC IN off). J5: EN + GND. J8: IO9 + GND.", 4 * G, 78 * G)
text("Flash: jumper cap on J8 (IO9-GND), short J5 (EN-GND) once, flash, remove the J8 cap, short J5 once more. Each pair has its own GND.", 4 * G, 80 * G)

# ---------------- 3.3 V regulator ----------------
u2 = place("Regulator_Linear:AP1117-15", "U2", "AMS1117-3.3", 34 * G, 66 * G, "Package_TO_SOT_SMD:SOT-223-3_TabPin2", fields_dy=(-5.08, 5.08))
connect(u2, {"3": "+5V", "2": "+3V3", "1": "GND"})
c5 = place("Device:C_Polarized", "C5", "10uF 16V", 26 * G, 66 * G, "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm", fx=3.81)
power(c5["1"], "+5V")
power(c5["2"], "GND")
c6 = place("Device:C_Polarized", "C6", "22uF 16V", 42 * G, 66 * G, "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm", fx=3.81)
power(c6["1"], "+3V3")
power(c6["2"], "GND")
text("U2 AMS1117-3.3 (SOT-223, tab = 3V3): C5 10uF in, C6 22uF electrolytic out (keeps the 1117 stable), C7 100nF at the module.", 24 * G, 74 * G)

# ---------------- 433 MHz receiver module ----------------
j2 = place("Connector_Generic:Conn_01x04", "J2", "RF RX 433MHz (IPS300/RXB6)", 70 * G, 28 * G,
           "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical")
connect(j2, {"1": "+3V3", "2": "RF_DATA", "3": "RF_DATA", "4": "GND"})
c3 = place("Device:C", "C3", "100nF", 80 * G, 28 * G, C1206, fx=3.81)
power(c3["1"], "+3V3")
power(c3["2"], "GND")
c4 = place("Device:C", "C4", "10uF", 86 * G, 28 * G, C1206, fx=3.81)
power(c4["1"], "+3V3")
power(c4["2"], "GND")
text("J2: ready-made 433 MHz receiver at the far end from the Wi-Fi antenna. 1 VDD (square) 3V3, 2-3 DATA, 4 GND.", 62 * G, 19 * G)

# ---------------- reset button + status LED ----------------
sw1 = place("Switch:SW_Push", "SW1", "RESET 6x6", 62 * G, 56 * G, "Button_Switch_THT:SW_PUSH_6mm", fields_dy=(-3.81, 3.81))
label(sw1["1"], "RESET_BTN")
power(sw1["2"], "GND")
r1 = place("Device:R", "R1", "10k", 72 * G, 56 * G, R1206, fx=3.81)
power(r1["1"], "+3V3")
label(r1["2"], "RESET_BTN")
r2 = place("Device:R", "R2", "330", 80 * G, 54 * G, R1206, fx=3.81)
label(r2["1"], "LED_STATUS")
label(r2["2"], "LED_A")
d3 = place("Device:LED", "D3", "LED 3mm", 80 * G, 62 * G, "LED_THT:LED_D3.0mm", fields_dy=(-3.81, 3.81))
label(d3["2"], "LED_A")
power(d3["1"], "GND")
text("SW1 IO0 to GND: hold 10 s = factory reset. D3 status LED on IO5.", 60 * G, 66 * G)

# ---------------- relay output -> SIREN OUT terminal ----------------
k1 = place("Relay:SANYOU_SRD_Form_C", "K1", "SRD-05VDC-SL-C", 104 * G, 34 * G, "Relay_THT:Relay_SPDT_SANYOU_SRD_Series_Form_C",
           fields_dy=(-11.43, 11.43))
connect(k1, {"5": "+5V", "2": "RELAY_COIL", "1": "OUT_COM", "3": "SIREN_P", "4": None})
q1 = place("Transistor_BJT:Q_NPN_EBC", "Q1", "S8050", 96 * G, 44 * G, "Package_TO_SOT_THT:TO-92_Inline_Wide", fx=5.08)
connect(q1, {"2": "Q1_B", "1": "GND", "3": "RELAY_COIL"})
r3 = place("Device:R", "R3", "1k", 88 * G, 40 * G, R1206, fx=3.81)
label(r3["1"], "RELAY_DRV")
label(r3["2"], "Q1_B")
r4 = place("Device:R", "R4", "10k", 88 * G, 48 * G, R1206, fx=3.81)
label(r4["1"], "Q1_B")
power(r4["2"], "GND")
d4 = place("Device:D", "D4", "1N4148W", 114 * G, 44 * G, "Diode_SMD:D_SOD-123", fields_dy=(-3.81, 3.81))
power(d4["1"], "+5V")
label(d4["2"], "RELAY_COIL")
f2 = place("Device:Polyfuse", "F2", "PTC 0.5A", 118 * G, 26 * G, FP + "PTC_Radial_P5.08mm", fx=3.81)
power(f2["1"], "+5V")
label(f2["2"], "OUT_COM")
j3 = place("Connector_Generic:Conn_01x02", "J3", "SIREN OUT (+ / -)", 126 * G, 36 * G,
           "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal")
connect(j3, {"1": "SIREN_P", "2": "GND"})
text("IO7 HIGH -> R3 1k -> Q1 S8050 -> K1 5 V relay (D4 flyback, R4 keeps it off at boot). COM <- F2 <- +5V, NO -> SIREN OUT +.", 86 * G, 22 * G)
text("J3 SIREN OUT: + = 5 V on a call (F2 0.5 A PTC), - = GND. A 5 V strobe / buzzer screws straight in.", 86 * G, 24 * G)

# ---------------- 5 V in ----------------
j1 = place("Connector_Generic:Conn_01x02", "J1", "DC 5V IN", 62 * G, 80 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j1["1"], "VIN_RAW")
power(j1["2"], "GND")
wire(j1["2"][0] - 2.54, j1["2"][1], j1["2"][0] - 2.54, j1["2"][1] + 2 * G)
pwr_count[0] += 1
place("power:PWR_FLAG", f"#FLG0{pwr_count[0]:02d}", "PWR_FLAG", j1["2"][0] - 2.54, j1["2"][1] + 2 * G, fields_dy=(1.27, 2.54))
f1 = place("Device:Polyfuse", "F1", "PTC 1.5A", 72 * G, 76 * G, FP + "PTC_Radial_P5.08mm", fx=3.81)
label(f1["1"], "VIN_RAW")
power(f1["2"], "+5V")
flag(f1["2"])
# no series diode (an SS34 drops 0.3-0.45 V): reverse polarity -> D2 TVS conducts forward -> F1 PTC trips, resets itself
d2 = place("Device:D_Zener", "D2", "SMBJ6.0A", 90 * G, 78 * G, "Diode_SMD:D_SMB_Handsoldering", fields_dy=(-3.81, 3.81))
power(d2["1"], "+5V")
power(d2["2"], "GND")
c1 = place("Device:C_Polarized", "C1", "220uF 16V", 98 * G, 78 * G, "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm", fx=3.81)
power(c1["1"], "+5V")
power(c1["2"], "GND")
text("DC 5 V (adaptor, 1 A) -> F1 PTC -> +5V (no diode drop). D2 TVS: surge clamp + reverse polarity (conducts, F1 trips). C1 220uF bulk.", 60 * G, 90 * G)

# ---------------- spare IO + RS485 (owner 2026-12-23) ----------------
j7 = place("Connector_Generic:Conn_01x08", "J7", "SPARE IO", 140 * G, 62 * G, "Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical")
connect(j7, {"1": "+3V3", "2": "IO1", "3": "IO3", "4": "IO19", "5": "IO18", "6": "IO10", "7": "IO6", "8": "GND"})   # module pin order: no crossings
text("J7 spare IO of the WROOM-02 (3.3 V only, no protection): IO1 IO3 IO6 IO10 IO18 IO19. IO18/19 = USB D-/D+ (free: flashing is by UART).", 128 * G, 76 * G)
import jenix_blocks
jenix_blocks.rs485_3v3_schematic(dict(place=place, label=label, power=power, text=text), 104 * G, 104 * G, tx="IO1", rx="IO10", de="IO6")

for i in range(4):
    place("Mechanical:MountingHole", f"H{i + 1}", "M3", (110 + 6 * i) * G, 82 * G, "MountingHole:MountingHole_3.2mm_M3", fields_dy=(-3.81, 3.81))

# ---------------- write ----------------
lib_symbols = ""
for name, blk in LIBS.items():
    short = name.split(":", 1)[1]
    lib_symbols += "    " + blk.replace(f'(symbol "{short}"', f'(symbol "{name}"', 1) + "\n"

sch = (f'(kicad_sch (version 20231120) (generator "eeschema") (generator_version "8.0")\n'
       f'  (uuid "{ROOT_UUID}")\n  (paper "A2")\n'
       f'  (title_block (title "Jenix SmartCall RF Receiver (JNX-RFNC) rev 2.1") (date "{date.today()}") (rev "{REV}")\n'
       f'    (company "Jenix") (comment 1 "ESP32-C3-WROOM-02 + AMS1117 + 433 MHz receiver module + 5 V relay to SIREN OUT terminal")\n'
       f'    (comment 2 "Generated by PCB/make_schematic_rev2.py - edit the script, not this file"))\n'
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
sig = next((c for c in classes if c.get("name") == "Signal"), None)
if sig is None:
    sig = {"name": "Signal", "priority": 0}
    classes.append(sig)
sig.update({"clearance": 0.25, "track_width": 0.4, "via_diameter": 1.1, "via_drill": 0.6})       # thin MCU lines only (module pads 1.5 mm pitch)
pj["net_settings"]["netclass_patterns"] = [{"netclass": "Signal", "pattern": p} for p in
    ("/IO*", "/EN", "/U0RXD", "/U0TXD", "/RF_DATA", "/LED_STATUS", "/RELAY_DRV", "/RESET_BTN", "/RS_DI", "/RS_DE", "/RS_RO", "/RS_RO3V3")]
pj.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {}).update(
    {"min_clearance": 0.25, "min_track_width": 0.4})
pro.write_text(json.dumps(pj, indent=2) + "\n", encoding="utf-8")
(OUT / "sym-lib-table").write_text('(sym_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../lib/Jenix_Modules.kicad_sym")(options "")(descr "Jenix modules"))\n)\n', encoding="utf-8")
(OUT / "fp-lib-table").write_text('(fp_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../lib/Jenix_Modules.pretty")(options "")(descr "Jenix modules"))\n)\n', encoding="utf-8")
print(f"wrote {OUT / (PROJECT + '.kicad_sch')}")
