"""Rev 2 (ESP32-C3-WROOM-02 on the board): place the SmartCall receiver parts on the PCB (run with KiCad's Python, after make_schematic.py + netlist):

    "C:/Program Files/KiCad/10.0/bin/python.exe" PCB/make_pcb_rev2.py

Reads the nets from receiver_rev1/receiver_rev1.net, places every part, draws the outline, the antenna
keep-out under the C3 SuperMini, pin labels on the silkscreen, and writes receiver_rev1.kicad_pcb + .dsn
for Freerouting (route_pcb.py). Rules as the Token Display rev 2.1: 2 layers, 0.8 mm tracks, 0.4 mm gap.
"""
import os
import re
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
OUT = HERE / "receiver_rev21"          # rev 2.1; rev 2 stays in receiver_rev2/ (git 7a71a60)
JM = HERE / "lib" / "Jenix_Modules.pretty"
STD = Path(r"C:/Program Files/KiCad/10.0/share/kicad/footprints")
W, H = 64.0, 65.6                      # right / bottom edge (mm): + spare IO / RS485 section along the bottom
X0 = 6.0                               # left edge: the WROOM-02 antenna (x 0..6) hangs out past the board (Espressif layout)
ORIGIN = (40.0, 40.0)                  # keep the board on the KiCad sheet

R1206 = ("Resistor_SMD", "R_1206_3216Metric_Pad1.30x1.75mm_HandSolder")
C1206 = ("Capacitor_SMD", "C_1206_3216Metric_Pad1.33x1.80mm_HandSolder")
CP5 = ("Capacitor_THT", "CP_Radial_D5.0mm_P2.00mm")
# ref: (library, footprint, x, y (footprint origin, mm), rotation, bottom side)
PLACE = {
    "U1": (JM, "ESP32-C3-WROOM-02_NoVias", 13.1, 22.0, 90, False),     # antenna overhangs the LEFT edge (x 0..6)
    "J4": ("Connector_PinHeader_2.54mm", "PinHeader_1x04_P2.54mm_Vertical", 23.2, 9.5, 0, False),   # PROG: GND TX RX 5V
    "J5": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", 8.0, 3.0, 90, False),   # EN + GND (reset), top-left
    "J8": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", 14.2, 3.0, 90, False),  # IO9 + GND (boot jumper), top-left
    # one row of 1206 parts under the button (standing, 3 mm apart)
    "R5": (*R1206, 28.0, 14.0, 90, False), "C8": (*C1206, 31.0, 14.0, 90, False), "R6": (*R1206, 34.0, 14.0, 90, False),
    "R7": (*R1206, 37.0, 14.0, 90, False), "R8": (*R1206, 40.0, 14.0, 90, False), "R1": (*R1206, 43.0, 14.0, 90, False),
    "R2": (*R1206, 46.0, 14.0, 90, False), 
    "U2": ("Package_TO_SOT_SMD", "SOT-223-3_TabPin2", 31.0, 21.0, 0, False),
    "C5": (*CP5, 28.0, 28.5, 0, False), "C6": (*CP5, 33.5, 28.5, 0, False),
    "R3": (*R1206, 37.0, 22.5, 90, False), "R4": (*R1206, 39.6, 18.4, 0, False), "C7": (*C1206, 23.5, 27.5, 90, False),
    "Q1": ("Package_TO_SOT_THT", "TO-92_Inline_Wide", 40.2, 33.5, 90, False),
    "D4": ("Diode_SMD", "D_SOD-123", 40.2, 23.0, 90, False),
    "SW1": ("Button_Switch_THT", "SW_PUSH_6mm", 28.5, 3.0, 0, False),
    "D3": ("LED_THT", "LED_D3.0mm", 39.5, 4.5, 0, False),
    "J2": ("Connector_PinHeader_2.54mm", "PinHeader_1x04_P2.54mm_Vertical", W - 9.0, 4.0, -90, False),   # RF module, far end
    "C3": (*C1206, 46.3, 9.0, 90, False), "C4": (*C1206, 49.3, 9.0, 90, False),
    "J3": ("TerminalBlock_Phoenix", "TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal", W - 6.0, 10.5, -90, False),   # SIREN OUT
    "K1": ("Relay_THT", "Relay_SPDT_SANYOU_SRD_Series_Form_C", W - 19.5, 28.9, 0, False),
    "J1": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", 60.5, 40.5, -90, False),   # 5V DC IN, right side
    "F1": (JM, "PTC_Radial_P5.08mm", 47.0, 40.5, 0, False),    # right at J1: input fused at the connector
    "C1": ("Capacitor_THT", "CP_Radial_D6.3mm_P2.50mm", 29.4, 40.0, 0, False),
    "F2": (JM, "PTC_Radial_P5.08mm", 36.2, 40.5, 0, False),
    "D2": ("Diode_SMD", "D_SMB_Handsoldering", 19.5, 40.8, 0, False),   # TVS after F1 (reverse polarity: conducts, F1 trips)
    "H1": ("MountingHole", "MountingHole_3.2mm_M3", 22.0, 3.5, 0, False),   # top, between BOOT pins and button
    "H2": ("MountingHole", "MountingHole_3.2mm_M3", W - 3.5, 3.5, 0, False),
    "H3": ("MountingHole", "MountingHole_3.2mm_M3", X0 + 3.5, 37.4, 0, False),   # left, above J7
    "J7": ("Connector_PinHeader_2.54mm", "PinHeader_1x08_P2.54mm_Vertical", 9.5, 43.0, 0, False),   # spare IO, left edge
    "H4": ("MountingHole", "MountingHole_3.2mm_M3", W - 3.5, H - 3.5, 0, False),
}
import jenix_blocks
RS485_AT = (15.0, H - jenix_blocks.RS485_STRIP[1])            # RS485 strip along the bottom edge (rev 2.1)                  # top-left of the RS485 box
PLACE.update(jenix_blocks.rs485_strip_layout(*RS485_AT))
import json
for ref, v in json.loads(os.environ.get("PLACE_JSON", "{}")).items():     # layout experiments: {"R1": [x, y, rot]}
    lib, name, *_rest = PLACE[ref]
    PLACE[ref] = (lib, name, v[0], v[1], v[2], PLACE[ref][5])


def mm(v): return pcbnew.FromMM(v)
def at(x, y): return pcbnew.VECTOR2I(mm(x + ORIGIN[0]), mm(y + ORIGIN[1]))


def netlist():
    t = (OUT / f"{OUT.name}.net").read_text(encoding="utf-8")
    pin_net = {}
    for blk in re.split(r"\(net\s*\(code", t[t.find("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]+)"\)', blk).group(1)
        for ref, pin in re.findall(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            pin_net[(ref, pin)] = name
    values = dict(re.findall(r'\(comp\s*\(ref "([^"]+)"\)\s*\(value "([^"]*)"\)', t))
    return pin_net, values


def seg(board, layer, a, b, w=0.15):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetLayer(layer)
    s.SetWidth(mm(w))
    s.SetStart(at(*a))
    s.SetEnd(at(*b))
    board.Add(s)


def silk(board, txt, x, y, size=1.0, layer=pcbnew.F_SilkS, angle=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetLayer(layer)
    t.SetPosition(at(x, y))
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(max(0.15, size * 0.15)))
    t.SetTextAngleDegrees(angle)
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    board.Add(t)


def pad_xy(board, ref, num):
    p = next(p for p in board.FindFootprintByReference(ref).Pads() if p.GetNumber() == num)
    return pcbnew.ToMM(p.GetPosition().x) - ORIGIN[0], pcbnew.ToMM(p.GetPosition().y) - ORIGIN[1]


def keepout(board, x0, y0, x1, y1):
    """Rule area on both copper layers: no tracks, vias or pour (C3 SuperMini PCB antenna)."""
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    ls.AddLayer(pcbnew.F_Cu)
    ls.AddLayer(pcbnew.B_Cu)
    z.SetLayerSet(ls)
    o = z.Outline()
    o.NewOutline()
    for x, y in [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]:
        o.Append(at(x, y))
    z.SetZoneName("C3 antenna keep-out")
    board.Add(z)


SIGNAL_NETS = ("/IO*", "/EN", "/U0RXD", "/U0TXD", "/RF_DATA", "/LED_STATUS", "/RELAY_DRV", "/RESET_BTN",
               "/RS_DI", "/RS_DE", "/RS_RO", "/RS_RO3V3", "/RS_LED_*")


def main():
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    ds.m_TrackMinWidth = mm(0.4)
    ds.m_MinClearance = mm(0.4)
    nc = ds.m_NetSettings.GetDefaultNetclass()
    nc.SetTrackWidth(mm(0.8))
    nc.SetClearance(mm(0.4))
    nc.SetViaDiameter(mm(1.2))
    nc.SetViaDrill(mm(0.6))
    ds.m_MinClearance = mm(0.25)
    sig = pcbnew.NETCLASS("Signal")             # thin MCU lines: the module pads are at 1.5 mm pitch
    sig.SetTrackWidth(mm(0.4))
    sig.SetClearance(mm(0.25))
    sig.SetViaDiameter(mm(1.1))
    sig.SetViaDrill(mm(0.6))
    sig.SetPriority(0)
    ds.m_NetSettings.SetNetclass("Signal", sig)
    for pat in SIGNAL_NETS:
        ds.m_NetSettings.SetNetclassPatternAssignment(pat, "Signal")

    pin_net, values = netlist()
    nets = {}
    for name in sorted(set(pin_net.values())):
        n = pcbnew.NETINFO_ITEM(board, name)
        board.Add(n)
        nets[name] = n

    for ref, (lib, name, x, y, rot, bottom) in PLACE.items():
        path = lib if isinstance(lib, Path) else STD / f"{lib}.pretty"
        fp = pcbnew.FootprintLoad(str(path), name)
        if fp is None:
            raise SystemExit(f"footprint not found: {path}/{name}")
        fp.SetReference(ref)
        fp.SetValue(values.get(ref, ref))
        fp.SetFPID(pcbnew.LIB_ID("Jenix_Modules" if path == JM else path.stem, name))
        fp.SetPosition(at(x, y))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        if bottom:
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        for pad in fp.Pads():
            net = pin_net.get((ref, pad.GetNumber()))
            if net:
                pad.SetNet(nets[net])
        if ref.startswith("H"):
            fp.Reference().SetVisible(False)
            fp.Value().SetVisible(False)
        else:
            fp.Value().SetVisible(False)          # values go in the BOM; the silkscreen keeps the references

    for a, b in [((X0, 0), (W, 0)), ((W, 0), (W, H)), ((W, H), (X0, H)), ((X0, H), (X0, 0))]:
        seg(board, pcbnew.Edge_Cuts, a, b, 0.1)

    for num, txt in [("1", "VDD"), ("2", "DAT"), ("3", "DAT"), ("4", "GND")]:
        x, y = pad_xy(board, "J2", num)
        silk(board, txt, x, y - 2.1, 0.8)
    # reference labels where they do not sit on pads or other parts (x, y, angle; None = hidden)
    REF_AT = {"R5": (28.0, 10.4, 0), "C8": (31.0, 10.4, 0), "R6": (34.0, 10.4, 0), "R7": (37.0, 10.4, 0),
              "R8": (40.0, 10.4, 0), "R1": (43.0, 10.4, 0), "R2": (46.0, 17.5, 0), "R4": (36.0, 18.4, 0),
              "R3": (38.5, 22.5, 90), "U2": (30.2, 21.0, 0), "Q1": (40.2, 36.0, 0), "D4": (40.2, 26.3, 0),
              "C3": (44.6, 9.0, 90), "C4": (51.0, 9.0, 90), "C5": (28.0, 32.3, 0), "J1": None, "J3": None}
    for ref, where in REF_AT.items():
        t = board.FindFootprintByReference(ref).Reference()
        if where is None:
            t.SetVisible(False)
            continue
        t.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        t.SetTextThickness(mm(0.15))
        t.SetPosition(at(where[0], where[1]))
        t.SetTextAngleDegrees(where[2])
    for ref, num, txt in [("J4", "1", "GND"), ("J4", "2", "TX"), ("J4", "3", "RX"), ("J4", "4", "5V")]:
        x, y = pad_xy(board, ref, num)
        silk(board, txt, x + 2.2, y, 0.8)
    for num, txt in [("1", "+5V"), ("2", "GND")]:
        x, y = pad_xy(board, "J1", num)
        silk(board, txt, x, y - 2.2, 0.8)
    for ref, num, txt in [("J5", "1", "EN"), ("J5", "2", "GND"), ("J8", "1", "IO9"), ("J8", "2", "GND")]:
        x, y = pad_xy(board, ref, num)
        silk(board, txt, x, y + 2.3, 0.8)
    sw = board.FindFootprintByReference("SW1").Reference()      # name the button where its reference was
    sx, sy = pcbnew.ToMM(sw.GetPosition().x) - ORIGIN[0], pcbnew.ToMM(sw.GetPosition().y) - ORIGIN[1]
    sw.SetVisible(False)
    silk(board, "RESET", sx, sy, 0.8)
    silk(board, "LED", 40.8, 8.6, 0.8)
    silk(board, "SIREN OUT", 48.6, 16.2, 0.8, pcbnew.F_SilkS, 90)
    for num, txt in [("1", "+"), ("2", "-")]:
        x, y = pad_xy(board, "J3", num)
        silk(board, txt, W - 6.0, y + (-3.9 if num == "1" else 3.9), 1.2)
    for num, txt in [("1", "3V3"), ("2", "IO1"), ("3", "IO3"), ("4", "IO19"), ("5", "IO18"), ("6", "IO10"), ("7", "IO6"), ("8", "GND")]:
        x, y = pad_xy(board, "J7", num)
        silk(board, txt, x + 3.0, y, 0.8)
    silk(board, "SPARE IO J7", X0 + 0.9, 51.9, 0.8, pcbnew.F_SilkS, 90)
    for r in ("J4", "J5", "J8"):                      # pins are labelled; refs would sit on the pads
        board.FindFootprintByReference(r).Reference().SetVisible(False)
    board.FindFootprintByReference("J7").Reference().SetVisible(False)
    jenix_blocks.rs485_strip_silk(board, seg, silk, *RS485_AT, pcbnew.F_SilkS)
    # board name on the back, under the module (no THT pads there)
    silk(board, "Jenix SmartCall RF Receiver", 11.0, 22.0, 1.0, pcbnew.B_SilkS, 90)
    silk(board, "JNX-RFNC rev 2.1  433MHz RX", 13.5, 22.0, 0.9, pcbnew.B_SilkS, 90)
    silk(board, "S/N ______  QC ___", 16.0, 22.0, 0.9, pcbnew.B_SilkS, 90)

    OUT.mkdir(exist_ok=True)
    pcb = OUT / f"{OUT.name}.kicad_pcb"
    ds.m_NetSettings.RecomputeEffectiveNetclasses()
    board.SynchronizeNetsAndNetClasses(True)
    board.Save(str(pcb))
    ok = pcbnew.ExportSpecctraDSN(board, str(pcb.with_suffix(".dsn")))
    print(f"wrote {pcb.name}, {len(board.GetFootprints())} parts, {len(nets)} nets, DSN {'ok' if ok else 'FAILED'}")
    for ref in ["J2", "J4", "J5", "K1", "U1", "U2"]:
        fp = board.FindFootprintByReference(ref)
        print(ref, [(p.GetNumber(), *map(lambda v: round(v, 2), pad_xy(board, ref, p.GetNumber()))) for p in fp.Pads()][:20])


if __name__ == "__main__":
    main()
