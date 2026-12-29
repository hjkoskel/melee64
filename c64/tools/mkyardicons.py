#!/usr/bin/env python3
"""mkyardicons.py - the shipyard's ships in their hangar bays (game/sbovl64.c
yard_bay; C64FULLUQMPORT.md section 7.10): for each race of the fleet
(data/fleet64.h's order), UQM's melee icon (ships/<race>/*-meleeicons-000)
over the bay's own picture (ui/shipyard-000.png), as 4 x 4 multicolour
cells (tools/mkportrait, the hangar picture's background), the ship on
the bay's blue (its chevrons would take a cell's colours); the last, an
empty bay.  The C64 shows each bay's 4 x 4 cells by one of these, so a
bay never needs its picture back.

The hangar picture is 40 x 22 cells, the whole of UQM's 244 x 155 pixels
(mkportrait -stretch); the icons' cells cover bay 0's at YARD_COL,
YARD_ROW (sbovl64.c's yard_col[0], yard_row[0]); the icons are scaled as
the picture is, then by SCALE to fit the 4 x 4 cells.

usage: mkyardicons.py UQM_BASE MKPORTRAIT OUT.raw [PREVIEW.png]
(OUT.raw: 24 x 161 bytes, each mkportrait's raw: bitmap, colours, colour
RAM, background)
"""
import glob
import os
import subprocess
import sys
import tempfile

from PIL import Image

# data/fleet64.h's races (fleet_name), UQM's ship folders; None: no ship
FLEET = ["arilou", "chmmr", "human", "orz", "pkunk", "shofixti", "spathi",
         "supox", "thraddash", "utwig", "vux", "yehat", "melnorme",
         "druuge", "ilwrath", "mycon", "slylandro", "umgah", "urquan",
         "zoqfotpik", "syreen", "kohrah", "yehat", None]
SRC_W, SRC_H = 244, 155             # ui/shipyard-000.png
COLS, ROWS = 40, 22                 # its cells (sbovl64.c YARD_ROWS)
YARD_COL, YARD_ROW = 1, 3           # bay 0's icon cells (sbovl64.c)
BG = 11                             # the hangar's background (mkportrait's)
SCALE = 0.76                        # UQM's icons (32 pixels at most) in
                                    # the 4 x 4 cells' 24 x 28 of the bay
UP = 4                              # (the canvas drawn 4 times as fine)
BAY_BLUE = (0, 64, 96)              # (UQM's bays)


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    base, mkp, out = sys.argv[1:4]
    pic = Image.open(os.path.join(base, "ui", "shipyard-000.png"))
    pic = pic.convert("RGB")
    # the 4 x 4 cells' part of the picture (pixels: 8 x COLS across,
    # 8 x ROWS down)
    x0 = YARD_COL * 8 * SRC_W / (COLS * 8)
    y0 = YARD_ROW * 8 * SRC_H / (ROWS * 8)
    w = 32 * SRC_W / (COLS * 8)
    h = 32 * SRC_H / (ROWS * 8)
    bay = pic.resize((SRC_W * UP, SRC_H * UP), Image.BICUBIC).crop(
        (round(x0 * UP), round(y0 * UP), round((x0 + w) * UP),
         round((y0 + h) * UP)))
    raws, pvs = [], []
    tmp = tempfile.mkdtemp(prefix="mkyardicons")
    for i, race in enumerate(FLEET):
        canvas = bay.copy()
        if race:
            # (the chevrons under a ship painted over with the bay's blue:
            # a cell's three colours are the ship's then)
            canvas.paste(BAY_BLUE, (0, 0, canvas.width, canvas.height))
            f = sorted(glob.glob(os.path.join(
                base, "ships", race, "*-meleeicons-000.png")))[0]
            ic = Image.open(f).convert("RGBA")
            ic = ic.resize((max(1, round(ic.width * SCALE * UP)),
                            max(1, round(ic.height * SCALE * UP))),
                           Image.LANCZOS)
            canvas.paste(ic, ((canvas.width - ic.width) // 2,
                              (canvas.height - ic.height) // 2), ic)
        src = os.path.join(tmp, "%02d.png" % i)
        canvas.save(src)
        r, pv = os.path.join(tmp, "%02d.raw" % i), os.path.join(
            tmp, "%02d_pv.png" % i)
        subprocess.run([mkp, "-cols", "4", "-rows", "4", "-stretch", "-bg",
                        str(BG), "-blur", "0", src, r, pv], check=True)
        d = open(r, "rb").read()
        if len(d) != 161:
            sys.exit("mkyardicons: %s: %d bytes" % (race, len(d)))
        raws.append(d)
        pvs.append(pv)
    open(out, "wb").write(b"".join(raws))
    if len(sys.argv) > 4:
        sheet = Image.new("RGB", (len(pvs) * 68, 68), (60, 60, 60))
        for i, pv in enumerate(pvs):
            sheet.paste(Image.open(pv), (i * 68 + 2, 2))
        sheet.save(sys.argv[4])
    print("mkyardicons: %d icons, %s" % (len(raws), out))


if __name__ == "__main__":
    main()
