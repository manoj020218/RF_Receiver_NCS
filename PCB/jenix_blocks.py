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
