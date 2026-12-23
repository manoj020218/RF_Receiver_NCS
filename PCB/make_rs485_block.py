"""Export the RS485 section as a KiCad 10 design block (reusable in any Jenix board):

    python PCB/make_rs485_block.py                                   -> schematic part
    "C:/Program Files/KiCad/10.0/bin/python.exe" PCB/make_rs485_block.py pcb   -> layout part (from the routed rev 2 board)

Library: PCB/lib/Jenix_Blocks.kicad_blocks/RS485_MAX485.kicad_block/ (RS485_MAX485.kicad_sch / .kicad_pcb / .json)
Add it once in KiCad: Preferences > Manage Design Block Libraries > add PCB/lib/Jenix_Blocks.kicad_blocks.
Interface nets of the block: RS485_TX, RS485_RX, RS485_DE (MCU side of jumper block JP1), +5V, GND.
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
NAME = "RS485_MAX485"
BLK = HERE / "lib" / "Jenix_Blocks.kicad_blocks" / f"{NAME}.kicad_block"
BLK.mkdir(parents=True, exist_ok=True)


def schematic():
    """Run the rev 2 generator's helper code with only the RS485 section on the sheet."""
    src = (HERE / "make_schematic_rev2.py").read_text(encoding="utf-8")
    head = src[:src.index('FP = "Jenix_Modules:"')]
    tail = src[src.index("# ---------------- write"):]
    tail = tail[:tail.index("pro = OUT /")]          # schematic only, no project / lib tables
    head = head.replace('OUT = HERE / "receiver_rev2"', f'OUT = Path(r"{BLK}")')
    head = head.replace('PROJECT = OUT.name', f'PROJECT = "{NAME}"')
    head = head.replace('ROOT_UUID = "8b1e6c27-5a4d-4f93-b2c8-1d7e9a3f6c52"', 'ROOT_UUID = "3f0c9e14-7b2a-4c6d-9e81-5a4b2d7c0f19"')
    body = ("import jenix_blocks\n"
            "jenix_blocks.rs485_schematic(dict(place=place, label=label, power=power, text=text), 20 * G, 30 * G,"
            " tx='RS485_TX', rx='RS485_RX', de='RS485_DE')\n")
    tail = tail.replace('(title "Jenix SmartCall RF Receiver (JNX-RFNC) rev 2")', '(title "Jenix block: RS485 (MAX485, DIP-8)")')
    tail = tail.replace("OUT.mkdir(exist_ok=True)\n", "")
    tail = tail.replace('(OUT / f"{PROJECT}.kicad_sch")', f'(OUT / "{NAME}.kicad_sch")')
    code = head + body + tail
    sys.path.insert(0, str(HERE))
    exec(compile(code, "rs485_block", "exec"), {"__file__": str(HERE / "make_schematic_rev2.py"), "__name__": "rs485_block"})
    (BLK / f"{NAME}.json").write_text(json.dumps({
        "description": "RS485 half duplex, MAX485 (DIP-8, 5 V). Jumper block JP1: on = RS485, off = MCU pins free for DI/DO. "
                       "RO 5V->3V3 divider (R9 1k / R10 2k), DE+/RE pull-down (R11), JP2 120R terminator, optional bias "
                       "(R12/R13 680R) and TVS (D5/D6 SMAJ6.5CA), 3-pin 5.08 mm screw terminal A B GND. Footprint area 41.4 x 21.6 mm.",
        "keywords": "RS485 MAX485 Jenix half-duplex jumper DIO",
        "fields": {}}, indent=2) + "\n", encoding="utf-8")
    print("schematic + json written to", BLK)


def layout():
    """Keep only the RS485 parts, their tracks inside the box and the box silkscreen from the routed rev 2 board."""
    import pcbnew
    sys.path.insert(0, str(HERE))
    import jenix_blocks
    src = HERE / "receiver_rev2" / "receiver_rev2.kicad_pcb"
    board = pcbnew.LoadBoard(str(src))
    ox, oy = 15.6 + 40.0, 44.6 + 40.0          # box top-left on the sheet (make_pcb_rev2.RS485_AT + ORIGIN)
    w, h = jenix_blocks.RS485_BOX

    def inside(pt, m=0.3):
        x, y = pcbnew.ToMM(pt.x), pcbnew.ToMM(pt.y)
        return ox - m <= x <= ox + w + m and oy - m <= y <= oy + h + m

    # decide everything first, remove afterwards: KiCad's lists go stale once items are removed
    drop = []
    for t in board.GetTracks():
        ends = [t.GetPosition()] if t.GetClass() == "PCB_VIA" else [t.GetStart(), t.GetEnd()]
        if not all(inside(e) for e in ends):
            drop.append(t)
    drop += [fp for fp in board.GetFootprints() if fp.GetReference() not in jenix_blocks.RS485_REFS]
    drop += list(board.Zones())
    for d in board.GetDrawings():
        bb = d.GetBoundingBox()
        if not (inside(bb.GetOrigin(), 0.5) and inside(bb.GetEnd(), 0.5)):
            drop.append(d)
    for item in drop:
        board.Remove(item)
    board.Save(str(BLK / f"{NAME}.kicad_pcb"))
    print("layout written:", len(board.GetFootprints()), "parts,", len(board.GetTracks()), "track pieces")


if __name__ == "__main__":
    layout() if sys.argv[1:] == ["pcb"] else schematic()
