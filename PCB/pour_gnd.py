"""GND pour on the bottom copper after routing (same as the Token Display rev 2.1), then DRC:

    "C:/Program Files/KiCad/10.0/bin/python.exe" PCB/pour_gnd.py

The C3 antenna keep-out (rule area from make_pcb.py) stays empty.
"""
import subprocess
from pathlib import Path

import pcbnew

PCB = Path(__file__).resolve().parent / "receiver_rev1" / "receiver_rev1.kicad_pcb"
CLI = r"C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"


def mm(v): return pcbnew.FromMM(v)


board = pcbnew.LoadBoard(str(PCB))
gnd = board.GetNetsByName()["GND"].GetNetCode()
for z in [z for z in board.Zones() if not z.GetIsRuleArea()]:
    board.Delete(z)
bb = board.GetBoardEdgesBoundingBox()
z = pcbnew.ZONE(board)
z.SetLayer(pcbnew.B_Cu)
z.SetNetCode(gnd)
z.SetLocalClearance(mm(0.5))
z.SetMinThickness(mm(0.3))
z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
z.SetThermalReliefGap(mm(0.5))
z.SetThermalReliefSpokeWidth(mm(0.6))
z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
o = z.Outline()
o.NewOutline()
for x, y in [(bb.GetLeft(), bb.GetTop()), (bb.GetRight(), bb.GetTop()), (bb.GetRight(), bb.GetBottom()), (bb.GetLeft(), bb.GetBottom())]:
    o.Append(x, y)
board.Add(z)
pcbnew.ZONE_FILLER(board).Fill(board.Zones())
board.Save(str(PCB))
rpt = PCB.with_name("drc.rpt")
subprocess.run([CLI, "pcb", "drc", "--schematic-parity", "-o", str(rpt), str(PCB)], capture_output=True, text=True)
for line in rpt.read_text(encoding="utf-8", errors="replace").splitlines():
    if line.startswith("**") and ("Found" in line or "violations" in line):
        print(line)
