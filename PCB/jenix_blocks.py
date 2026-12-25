"""Reusable Jenix board sections for the generator scripts (schematic part + layout part + silkscreen).

RS485 (MAX485, fit only when used):
    rs485_schematic(api, x, y, tx, rx, de)   -> symbols and nets in a make_schematic*.py
    rs485_layout(ox, oy)                     -> PLACE entries for a make_pcb*.py (ox, oy = top-left of the box)
    rs485_silk(board, seg, silk, ox, oy)     -> the "RS485" boundary box and labels on the top silkscreen
    RS485_BOX = (width, height) of the section in mm

The MCU pins reach the MAX485 only through jumper block JP1 (2x3): jumpers on = RS485, jumpers off = the three
pins are free for any DI/DO. MAX485 runs on 5 V: DI / DE from a 3.3 V pin are fine (VIH 2.0 V); RO (5 V) goes
through R9 1k / R10 2k to 3.3 V before the MCU. DE and /RE are tied (half duplex), R11 holds them low = receive.
R12 / R13 bias and D5 / D6 TVS are optional (fit bias at ONE end of the bus only); JP2 adds the 120R terminator.
"""
from pathlib import Path

RS485_BOX = (41.4, 21.6)
R1206 = ("Resistor_SMD", "R_1206_3216Metric_Pad1.30x1.75mm_HandSolder")
LED1206 = ("LED_SMD", "LED_1206_3216Metric_Pad1.42x1.75mm_HandSolder")
C1206 = ("Capacitor_SMD", "C_1206_3216Metric_Pad1.33x1.80mm_HandSolder")


def rs485_schematic(api, x, y, tx, rx, de):
    """api = dict(place=, label=, power=, text=) from the generator; tx / rx / de = MCU-side net names."""
    place, label, power, text = api["place"], api["label"], api["power"], api["text"]
    g = 2.54
    text("RS485 section (MAX485, DIP-8) - fit only when used. JP1 jumpers on = RS485, off = pins free for DI/DO.", x, y - 4 * g, 1.5)
    jp1 = place("Connector_Generic:Conn_02x03_Odd_Even", "JP1", "RS485 / DIO select", x + 4 * g, y + 6 * g,
                "Connector_PinHeader_2.54mm:PinHeader_2x03_P2.54mm_Vertical")
    for num, net in {"1": tx, "2": "RS_DI", "3": rx, "4": "RS_RO3V3", "5": de, "6": "RS_DE"}.items():
        label(jp1[num], net)
    u3 = place("Interface_UART:LTC2850xS8", "U3", "MAX485 (DIP-8)", x + 26 * g, y + 8 * g, "Package_DIP:DIP-8_W7.62mm",
               fields_dy=(-19.05, 19.05))
    for num, net in {"1": "RS_RO", "2": "RS_DE", "3": "RS_DE", "4": "RS_DI", "6": "RS_A", "7": "RS_B"}.items():
        label(u3[num], net)
    power(u3["8"], "+5V")
    power(u3["5"], "GND")
    for i, (ref, val, a, b) in enumerate([("R9", "1k", "RS_RO", "RS_RO3V3"), ("R10", "2k", "RS_RO3V3", "GND"),
                                          ("R11", "10k", "RS_DE", "GND"), ("R12", "680 (opt)", "RS_A", "+5V"),
                                          ("R13", "680 (opt)", "RS_B", "GND"), ("R14", "120", "RS_A", "RS_TERM")]):
        r = place("Device:R", ref, val, x + (4 + 9 * i) * g, y + 24 * g, R1206[0] + ":" + R1206[1], fx=3.81)
        for pin, net in (("1", a), ("2", b)):
            power(r[pin], net) if net in ("GND", "+5V", "+3V3") else label(r[pin], net)
    c9 = place("Device:C", "C9", "100nF", x + 58 * g, y + 24 * g, C1206[0] + ":" + C1206[1], fx=3.81)
    power(c9["1"], "+5V")
    power(c9["2"], "GND")
    jp2 = place("Connector_Generic:Conn_01x02", "JP2", "120R TERM", x + 48 * g, y + 6 * g,
                "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
    label(jp2["1"], "RS_TERM")
    label(jp2["2"], "RS_B")
    for i, (ref, net) in enumerate([("D5", "RS_A"), ("D6", "RS_B")]):
        d = place("Device:D_TVS", ref, "SMAJ6.5CA (opt)", x + (6 + 14 * i) * g, y + 34 * g, "Diode_SMD:D_SMA_Handsoldering",
                  fields_dy=(-3.81, 3.81))
        label(d["1"], net)
        power(d["2"], "GND")
    j6 = place("Connector_Generic:Conn_01x03", "J6", "RS485 A B GND", x + 48 * g, y + 34 * g,
               "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal")
    label(j6["1"], "RS_A")
    label(j6["2"], "RS_B")
    power(j6["3"], "GND")
    text("R9 1k / R10 2k: 5 V RO -> 3.3 V. R11 10k: DE//RE low = receive. JP2 on = 120R terminator (end of the bus).", x, y + 42 * g)
    text("R12 / R13 680R bias: fit at ONE end of the bus only. D5 / D6 SMAJ6.5CA: A / B surge protection (optional).", x, y + 44 * g)


def rs485_layout(ox, oy):
    """Footprint origins (mm, board coords) for a box whose top-left corner is (ox, oy)."""
    def p(dx, dy): return ox + dx, oy + dy
    return {
        "JP1": ("Connector_PinHeader_2.54mm", "PinHeader_2x03_P2.54mm_Vertical", *p(2.4, 2.4), 0, False),
        "R9": (*R1206, *p(11.4, 3.9), 90, False), "R10": (*R1206, *p(14.4, 3.9), 90, False),
        "R11": (*R1206, *p(17.4, 3.9), 90, False), "C9": (*C1206, *p(20.4, 3.9), 90, False),
        "U3": ("Package_DIP", "DIP-8_W7.62mm", *p(24.4, 1.0), 0, False),
        "JP2": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", *p(35.9, 2.4), 0, False),
        "R14": (*R1206, *p(39.4, 3.4), 90, False),
        "R12": (*R1206, *p(14.4, 10.4), 90, False), "R13": (*R1206, *p(17.4, 10.4), 90, False),
        "D5": ("Diode_SMD", "D_SMA_Handsoldering", *p(4.4, 14.0), 90, False),
        "D6": ("Diode_SMD", "D_SMA_Handsoldering", *p(9.4, 14.0), 90, False),
        "J6": ("TerminalBlock_Phoenix", "TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal", *p(38.2, 15.8), 180, False),
    }


RS485_REFS = ["JP1", "R9", "R10", "R11", "C9", "U3", "JP2", "R14", "R12", "R13", "D5", "D6", "J6"]


ORIGIN = (40.0, 40.0)        # sheet offset the generators use for board coordinates


def rs485_silk(board, seg, silk, ox, oy, layer):
    w, h = RS485_BOX
    t0 = oy - 1.0                                        # box top 1 mm above the block origin: clear of U3's outline
    for a, b in [((ox, t0), (ox + w, t0)), ((ox + w, t0), (ox + w, oy + h)), ((ox + w, oy + h), (ox, oy + h)), ((ox, oy + h), (ox, t0))]:
        seg(board, layer, a, b, 0.2)
    silk(board, "RS485", ox + 19.0, oy + 14.5, 1.6)
    silk(board, "fit only when used", ox + 18.0, oy + 16.8, 0.8)
    silk(board, "JP1 on = RS485", ox + 18.0, oy + 18.6, 0.8)
    silk(board, "TX", ox + 7.6, oy + 2.4, 0.8)
    silk(board, "RX", ox + 7.6, oy + 4.94, 0.8)
    silk(board, "DE", ox + 7.6, oy + 7.48, 0.8)
    silk(board, "TERM", ox + 36.6, oy + 7.4, 0.8)
    import pcbnew as _p
    for dx, txt in [(38.2, "A"), (33.12, "B"), (28.04, "GND")]:          # J6 turned 180: pin 1 (A) on the right
        silk(board, txt, ox + dx, oy + 12.8, 1.0, _p.B_SilkS)          # back side: no room on top between U3 and J6
    silk(board, "J6: GND  B  A", ox + 18.0, oy + 20.4, 0.8)
    import pcbnew
    for ref, where in {"R9": (11.4, 0.9), "R10": (14.4, 0.9), "R11": (17.4, 0.9), "C9": (20.4, 0.9),
                       "R12": (14.4, 7.3), "R13": (17.4, 7.3), "R14": (39.4, 0.1), "U3": (28.2, 4.8, 90),
                       "JP1": None, "JP2": None, "J6": None}.items():
        t = board.FindFootprintByReference(ref).Reference()
        if where is None:
            t.SetVisible(False)
            continue
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(0.8), pcbnew.FromMM(0.8)))
        t.SetTextThickness(pcbnew.FromMM(0.15))
        t.SetTextAngleDegrees(where[2] if len(where) > 2 else 0)
        t.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + ox + where[0]), pcbnew.FromMM(ORIGIN[1] + oy + where[1])))


# ======================= RS485, 3.3 V SMD version (rev 2.1, owner 2026-12-24) =======================
# SP3485 / MAX3485 (SOIC-8, 3.3 V): RO straight to the MCU (no divider), DI / DE+/RE from the MCU (no jumper block:
# with U3 not fitted the three pins are free anyway). F3 / F4 PTC 50 mA in A / B + one SM712 (D5) on the chip side:
# survives +5..24 V wired to A or B by mistake. R12 / R13 bias (optional, ONE end of the bus), JP2 = 120R terminator.
RS485_3V3_REFS = ["U3", "R11", "C9", "F3", "F4", "D5", "R14", "JP2", "R12", "R13", "J6", "R15", "D6", "R16", "D7"]


def rs485_3v3_schematic(api, x, y, tx, rx, de):
    place, label, power, text = api["place"], api["label"], api["power"], api["text"]
    g = 2.54
    text("RS485 section (SP3485 / MAX3485, 3.3 V, SOIC-8) - fit only when used. Not fitted = IO pins free for DI/DO.", x, y - 4 * g, 1.5)
    u3 = place("Interface_UART:LTC2850xS8", "U3", "SP3485 / MAX3485 (3.3V)", x + 14 * g, y + 8 * g, "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               fields_dy=(-19.05, 19.05))
    for num, net in {"1": rx, "2": de, "3": de, "4": tx, "6": "RS_A", "7": "RS_B"}.items():
        label(u3[num], net)
    power(u3["8"], "+3V3")
    power(u3["5"], "GND")
    parts = [("R11", "10k", "Device:R", R1206, de, "GND"), ("C9", "100nF", "Device:C", C1206, "+3V3", "GND"),
             ("F3", "PTC 1206 50mA", "Device:Polyfuse", ("Fuse", "Fuse_1206_3216Metric_Pad1.42x1.75mm_HandSolder"), "RS_A", "BUS_A"),
             ("F4", "PTC 1206 50mA", "Device:Polyfuse", ("Fuse", "Fuse_1206_3216Metric_Pad1.42x1.75mm_HandSolder"), "RS_B", "BUS_B"),
             ("R12", "680 (opt)", "Device:R", R1206, "BUS_A", "+3V3"), ("R13", "680 (opt)", "Device:R", R1206, "BUS_B", "GND"),
             ("R14", "120", "Device:R", R1206, "BUS_A", "RS_TERM"),
             ("R15", "1k", "Device:R", R1206, "+3V3", "RS_LED_RX"), ("R16", "1k", "Device:R", R1206, de, "RS_LED_TX")]
    for i, (ref, val, lib, fp, a, b) in enumerate(parts):
        r = place(lib, ref, val, x + (4 + 9 * i) * g, y + 24 * g, fp[0] + ":" + fp[1], fx=3.81)
        for pin, net in (("1", a), ("2", b)):
            power(r[pin], net) if net in ("GND", "+5V", "+3V3") else label(r[pin], net)
    d5 = place("Device:D_TVS_Dual_AAC", "D5", "SM712", x + 34 * g, y + 8 * g, "Package_TO_SOT_SMD:SOT-23", fields_dy=(-6.35, 6.35))
    label(d5["1"], "RS_A")
    label(d5["2"], "RS_B")
    power(d5["3"], "GND")
    jp2 = place("Connector_Generic:Conn_01x02", "JP2", "120R TERM", x + 48 * g, y + 6 * g,
                "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
    label(jp2["1"], "RS_TERM")
    label(jp2["2"], "BUS_B")
    j6 = place("Connector_Generic:Conn_01x03", "J6", "RS485 A B GND", x + 58 * g, y + 6 * g,
               "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal")
    label(j6["1"], "BUS_A")
    label(j6["2"], "BUS_B")
    power(j6["3"], "GND")
    # status LEDs, no GPIO needed (owner 2026-12-24: A/B link must be visible at site)
    # D6 RX green: lit while RO is low = bus data arriving; solid on with an idle bus = A/B swapped (bias at the master)
    # D7 TX red: lit while DE is high = this board is answering. RX + TX both blinking = link established.
    d6 = place("Device:LED", "D6", "LED green 1206 (RX)", x + 40 * g, y + 30 * g, "LED_SMD:LED_1206_3216Metric_Pad1.42x1.75mm_HandSolder")
    label(d6["2"], "RS_LED_RX")
    label(d6["1"], rx)
    d7 = place("Device:LED", "D7", "LED red 1206 (TX)", x + 50 * g, y + 30 * g, "LED_SMD:LED_1206_3216Metric_Pad1.42x1.75mm_HandSolder")
    label(d7["2"], "RS_LED_TX")
    power(d7["1"], "GND")
    text("D6 RX (green): blinks = master data arrives, solid = A/B swapped, off = no bus. D7 TX (red): blinks = this board answers.", x, y + 38 * g)
    text("R11 10k: DE//RE low at boot = receive. F3/F4 PTC + D5 SM712: A/B protection. JP2 on = 120R terminator (bus ends only).", x, y + 34 * g)
    text("R12 / R13 680R bias: fit at ONE end of the bus only (usually the master).", x, y + 36 * g)


def rs485_3v3_layout(ox, oy):
    def p(dx, dy): return ox + dx, oy + dy
    F = ("Fuse", "Fuse_1206_3216Metric_Pad1.42x1.75mm_HandSolder")
    return {
        "R11": (*R1206, *p(3.0, 4.5), 90, False),
        "U3": ("Package_SO", "SOIC-8_3.9x4.9mm_P1.27mm", *p(10.0, 4.5), 0, False),
        "C9": (*C1206, *p(17.0, 4.5), 90, False),
        "F3": (*F, *p(21.5, 4.5), 90, False), "F4": (*F, *p(24.5, 4.5), 90, False),
        "D5": ("Package_TO_SOT_SMD", "SOT-23", *p(29.0, 4.5), 0, False),
        "R14": (*R1206, *p(34.5, 4.5), 90, False),
        "JP2": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", *p(38.6, 2.4), 0, False),
        "R12": (*R1206, *p(17.0, 13.0), 90, False), "R13": (*R1206, *p(20.0, 13.0), 90, False),
        "J6": ("TerminalBlock_Phoenix", "TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal", *p(38.2, 15.8), 180, False),
    }


def rs485_3v3_silk(board, seg, silk, ox, oy, layer):
    import pcbnew
    w, h = RS485_BOX
    t0 = oy - 1.0
    for a, b in [((ox, t0), (ox + w, t0)), ((ox + w, t0), (ox + w, oy + h)), ((ox + w, oy + h), (ox, oy + h)), ((ox, oy + h), (ox, t0))]:
        seg(board, layer, a, b, 0.2)
    silk(board, "RS485", ox + 7.5, oy + 13.0, 1.6)
    silk(board, "fit only when used", ox + 7.5, oy + 15.6, 0.8)
    silk(board, "J6: GND  B  A", ox + 7.5, oy + 17.6, 0.8)
    silk(board, "TERM", ox + 38.6, oy + 6.9, 0.8)
    for dx, txt in [(38.2, "A"), (33.12, "B"), (28.04, "GND")]:
        silk(board, txt, ox + dx, oy + 12.8, 1.0, pcbnew.B_SilkS)
    for ref, where in {"R11": (3.0, 8.9, 90), "U3": (10.0, 8.6, 0), "C9": (17.0, 8.9, 90), "F3": (21.5, 8.9, 90),
                       "F4": (24.5, 8.9, 90), "D5": (29.0, 7.6, 0), "R14": (34.5, 8.9, 90), "R12": (17.0, 17.4, 90),
                       "R13": (20.0, 17.4, 90), "JP2": None, "J6": None}.items():
        t = board.FindFootprintByReference(ref).Reference()
        if where is None:
            t.SetVisible(False)
            continue
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(0.8), pcbnew.FromMM(0.8)))
        t.SetTextThickness(pcbnew.FromMM(0.15))
        t.SetTextAngleDegrees(where[2])
        t.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + ox + where[0]), pcbnew.FromMM(ORIGIN[1] + oy + where[1])))


# ---- RS485 3.3 V as a STRIP (like the sold MAX485 modules), owner 2026-12-24 ----
# One line, MCU side on the left, bus terminal on the right: row A = R11, U3, C9, F3, F4, D5 (SM712);
# row B = R12, R13 (bias, optional), R14 + JP2 (terminator); row C = R15 + D6 RX LED, R16 + D7 TX LED;
# J6 screw terminal at the right end, wires leave through the board edge below the strip.
# Box = 42.5 x 14.4 mm; (ox, oy) = top-left corner.
RS485_STRIP = (42.5, 14.4)


def rs485_strip_layout(ox, oy):
    def p(dx, dy): return ox + dx, oy + dy
    F = ("Fuse", "Fuse_1206_3216Metric_Pad1.42x1.75mm_HandSolder")
    ya, yb, yc = 2.6, 9.4, 12.9
    return {
        "R11": (*R1206, *p(1.6, ya), 90, False),
        "U3": ("Package_SO", "SOIC-8_3.9x4.9mm_P1.27mm", *p(7.0, ya), 0, False),
        "C9": (*C1206, *p(12.3, ya), 90, False),
        "F3": (*F, *p(15.3, ya), 90, False), "F4": (*F, *p(18.3, ya), 90, False),
        "D5": ("Package_TO_SOT_SMD", "SOT-23", *p(22.0, ya), 0, False),
        "R12": (*R1206, *p(2.6, yb), 0, False), "R13": (*R1206, *p(7.6, yb), 0, False),
        "R14": (*R1206, *p(12.6, yb), 0, False),
        "JP2": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", *p(17.0, yb), 90, False),
        "R15": (*R1206, *p(2.95, yc), 0, False), "D6": (*LED1206, *p(7.9, yc), 180, False),
        "R16": (*R1206, *p(14.4, yc), 0, False), "D7": (*LED1206, *p(19.35, yc), 180, False),
        "J6": ("TerminalBlock_Phoenix", "TerminalBlock_Phoenix_MKDS-1,5-3-5.08_1x03_P5.08mm_Horizontal",
               *p(38.6, RS485_STRIP[1] - 5.4), 180, False),
    }


def rs485_strip_silk(board, seg, silk, ox, oy, layer):
    import pcbnew
    w, h = RS485_STRIP
    t0 = oy - 0.6
    for a, b in [((ox, t0), (ox + w, t0)), ((ox + w, t0), (ox + w, oy + h - 0.6)), ((ox, t0), (ox, oy + h - 0.6))]:
        seg(board, layer, a, b, 0.2)                     # open at the bottom: the board edge closes the strip
    silk(board, "RS485 (fit only when used)   J6: GND  B  A", ox + 21.0, t0 - 1.0, 0.8)
    silk(board, "TERM", ox + 23.2, oy + 9.4, 0.8)
    for dx, txt in [(38.6, "A"), (33.52, "B"), (28.44, "GND")]:
        silk(board, txt, ox + dx, oy + 2.6, 1.0, pcbnew.B_SilkS)
    refs = {"R11": (1.6, 5.75), "U3": (7.0, 5.75), "C9": (12.3, 5.75), "F3": (15.3, 5.75), "F4": (18.3, 5.75),
            "D5": (22.0, 5.75), "R12": (2.6, 7.75), "R13": (7.6, 7.75), "R14": (12.6, 7.75), "JP2": None, "J6": None,
            "R15": (2.95, 11.05), "D6": (7.9, 11.05), "R16": (14.4, 11.05), "D7": (24.4, 12.9)}
    silk(board, "RX", ox + 11.2, oy + 12.9, 0.8)          # green: bus data in (solid = A/B swapped)
    silk(board, "TX", ox + 22.6, oy + 12.9, 0.8)          # red: this board answers
    for ref, where in refs.items():
        t = board.FindFootprintByReference(ref).Reference()
        if where is None:
            t.SetVisible(False)
            continue
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(0.8), pcbnew.FromMM(0.8)))
        t.SetTextThickness(pcbnew.FromMM(0.15))
        t.SetTextAngleDegrees(0)
        t.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + ox + where[0]), pcbnew.FromMM(ORIGIN[1] + oy + where[1])))
