"""Place the SmartCall receiver parts on the PCB (run with KiCad's Python, after make_schematic.py + netlist):

    "C:/Program Files/KiCad/10.0/bin/python.exe" PCB/make_pcb.py

Reads the nets from receiver_rev1/receiver_rev1.net, places every part, draws the outline, the antenna
keep-out under the C3 SuperMini, pin labels on the silkscreen, and writes receiver_rev1.kicad_pcb + .dsn
for Freerouting (route_pcb.py). Rules as the Token Display rev 2.1: 2 layers, 0.8 mm tracks, 0.4 mm gap.
"""
import os
import re
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
OUT = HERE / "receiver_rev1"
JM = HERE / "lib" / "Jenix_Modules.pretty"
STD = Path(r"C:/Program Files/KiCad/10.0/share/kicad/footprints")
W, H = 74.0, 48.0                      # board (mm)
ORIGIN = (40.0, 40.0)                  # keep the board on the KiCad sheet

R0207 = ("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal")
CDISC = ("Capacitor_THT", "C_Disc_D5.0mm_W2.5mm_P2.50mm")
# ref: (library, footprint, x, y (footprint origin, mm), rotation, bottom side)
PLACE = {
    "U1": (JM, "ESP32-C3_SuperMini", 2.0, 9.5, 0, False),          # antenna at the left board edge, USB-C to the right
    "J2": ("Connector_PinHeader_2.54mm", "PinHeader_1x04_P2.54mm_Vertical", 62.0, 5.0, -90, False),   # RF module, far from the C3 antenna
    "C3": (*CDISC, 54.5, 11.0, 0, False),
    "C4": ("Capacitor_THT", "CP_Radial_D5.0mm_P2.00mm", 62.0, 12.5, 0, False),
    "SW1": ("Button_Switch_THT", "SW_PUSH_6mm", 29.0, 3.5, 0, False),
    "R1": (*R0207, 28.0, 14.0, 0, False),
    "D3": ("LED_THT", "LED_D3.0mm", 41.0, 4.5, 0, False),
    "R2": (*R0207, 28.0, 19.0, 0, False),
    "K1": ("Relay_THT", "Relay_SPDT_SANYOU_SRD_Series_Form_C", 38.0, 36.0, 0, False),
    "J3": ("Connector_Audio", "Jack_3.5mm_PJ320D_Horizontal", W - 8.4, 34.0, 180, False),   # opening at the right edge
    "F2": (JM, "PTC_Radial_P5.08mm", 24.5, 30.5, 0, False),
    "D4": ("Diode_THT", "D_DO-35_SOD27_P7.62mm_Horizontal", 34.0, 35.0, 90, False),
    "Q1": ("Package_TO_SOT_THT", "TO-92_Inline_Wide", 32.0, 45.8, 90, False),
    "R3": (*R0207, 20.5, 45.5, 0, False),
    "R4": (*R0207, 20.5, 41.0, 0, False),
    "J1": ("Connector_PinHeader_2.54mm", "PinHeader_1x02_P2.54mm_Vertical", 11.5, 45.0, -90, False),
    "F1": (JM, "PTC_Radial_P5.08mm", 11.8, 39.5, 0, False),
    "C1": ("Capacitor_THT", "CP_Radial_D8.0mm_P3.50mm", 5.5, 32.0, 0, False),
    "C2": (*CDISC, 17.2, 29.0, 0, False),
    "D1": ("Diode_SMD", "D_SMA_Handsoldering", 17.0, 33.8, 0, False),
    "D2": ("Diode_SMD", "D_SMB_Handsoldering", 26.5, 36.0, 0, False),
    "H1": ("MountingHole", "MountingHole_3.2mm_M3", 3.5, 3.5, 0, False),
    "H2": ("MountingHole", "MountingHole_3.2mm_M3", W - 3.5, 3.5, 0, False),
    "H3": ("MountingHole", "MountingHole_3.2mm_M3", 3.5, H - 3.5, 0, False),
    "H4": ("MountingHole", "MountingHole_3.2mm_M3", W - 3.5, H - 3.5, 0, False),
}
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


def main():
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    ds.m_TrackMinWidth = mm(0.5)
    ds.m_MinClearance = mm(0.4)
    nc = ds.m_NetSettings.GetDefaultNetclass()
    nc.SetTrackWidth(mm(0.8))
    nc.SetClearance(mm(0.4))
    nc.SetViaDiameter(mm(1.2))
    nc.SetViaDrill(mm(0.6))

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

    for a, b in [((0, 0), (W, 0)), ((W, 0), (W, H)), ((W, H), (0, H)), ((0, H), (0, 0))]:
        seg(board, pcbnew.Edge_Cuts, a, b, 0.1)

    keepout(board, 0.0, 7.5, 7.0, 23.0)          # C3 antenna end, down to just above the IO0 (reset) pin row

    # pin names where a wire or module goes
    for num, txt in [("1", "VDD"), ("2", "DAT"), ("3", "DAT"), ("4", "GND")]:
        x, y = pad_xy(board, "J2", num)
        silk(board, txt, x, y + 2.2, 0.8)
    x1, y1 = pad_xy(board, "J2", "1")
    x4, _ = pad_xy(board, "J2", "4")
    silk(board, "433MHz RX MODULE", (x1 + x4) / 2, y1 - 2.3, 0.8)
    for num, txt in [("1", "+5V"), ("2", "GND")]:
        x, y = pad_xy(board, "J1", num)
        silk(board, txt, x, y - 2.2, 0.8)
    silk(board, "5V IN", 15.6, 45.4, 0.8)
    silk(board, "RESET", 32.25, 10.3, 0.8)
    silk(board, "STATUS", 42.3, 8.0, 0.8)
    silk(board, "STROBE 5V", W - 6.0, 27.5, 0.8)
    silk(board, "TIP=+5V", W - 6.0, 41.0, 0.8)

    silk(board, "Jenix SmartCall RF Receiver", 52.0, 18.5, 1.2)
    silk(board, "JNX-RFNC  rev 1", 52.0, 21.0, 1.0)
    silk(board, "S/N ________   QC ____", 52.0, 23.5, 0.8)

    OUT.mkdir(exist_ok=True)
    pcb = OUT / f"{OUT.name}.kicad_pcb"
    board.Save(str(pcb))
    ok = pcbnew.ExportSpecctraDSN(board, str(pcb.with_suffix(".dsn")))
    print(f"wrote {pcb.name}, {len(board.GetFootprints())} parts, {len(nets)} nets, DSN {'ok' if ok else 'FAILED'}")
    for ref in ["J2", "J3", "J1", "K1", "D4", "F2", "U1"]:
        fp = board.FindFootprintByReference(ref)
        print(ref, [(p.GetNumber(), *map(lambda v: round(v, 2), pad_xy(board, ref, p.GetNumber()))) for p in fp.Pads()][:16])


if __name__ == "__main__":
    main()
