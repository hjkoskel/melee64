#!/usr/bin/env python3
"""mkpanel.py - SOLARSYS's flight panel picture from UQM's status panel
(ui/flagshipstatus: the flagship, its modules; ships/*/*-icons-000: the
escorts' icons) for the C64's hires panel (cells 32..39; 31 its margin): its rows
PN_CY.. (game/ipdraw64.h; the picture: the escorts' grids beside the
flagship, FUEL and CREW above and below it), as data/panel64.inc for
game/sspanel_c64.s.

The flagship's hull without its modules, the grids and the labels are
cells (each 8 bytes and a colour byte, fg << 4 | bg), the same cell
once; the picture a cell index per cell.  The modules, the thrusters,
the turning jets (frames 2..22) are 3 rows of 16 bits each, drawn
where UQM draws them (sis.c DrawModules, DrawThrusters,
DrawTurningJets); the icons 16 bits a row, the race's colour.

usage: mkpanel.py UQM_CONTENT_BASE OUT.inc [PREVIEW.png]
"""
import os
import sys
from PIL import Image

W, ROWS = 8, 12                     # the picture: 8 cells by 12
# the C64's colours (Pepto)
PAL = [(0, 0, 0), (255, 255, 255), (104, 55, 43), (112, 164, 178),
       (111, 61, 134), (88, 141, 67), (53, 40, 121), (184, 199, 111),
       (111, 79, 37), (67, 57, 0), (154, 103, 89), (68, 68, 68),
       (108, 108, 108), (154, 210, 132), (108, 94, 181), (149, 149, 149)]
BLACK, WHITE, RED, CYAN, PURPLE, GREEN, BLUE, YELLOW, ORANGE, BROWN, \
    LTRED, DGREY, GREY, LTGREEN, LTBLUE, LGREY = range(16)

# UQM's panel (x, y) to the picture's pixels: the hull (UQM x 19..43,
# y 45..106) as in UQM's 63 pixels, in cells 2..5 with its spine (x
# 28..35, the modules) in cells 3 and 4, from pixel row 16 (cell rows
# 2..9: FUEL above, CREW below)
UX, UY = 0, 16 - 45
MID = (2, 3, 4, 5)                  # the middle cells
SPINE_CELLS = (3, 4)
GRID_CELLS = (0, 1, 6, 7)
GRID = BLUE
HULL = LGREY
SPINE = CYAN
FUEL_C = LTRED
CREW_C = LTGREEN

# the races (data/fleet64.h order, 0..22) and their ships' directories
RACES = [
    ("arilou", "skiff"), ("chmmr", "avatar"), ("human", "cruiser"),
    ("orz", "nemesis"), ("pkunk", "fury"), ("shofixti", "scout"),
    ("spathi", "eluder"), ("supox", "blade"), ("thraddash", "torch"),
    ("utwig", "jugger"), ("vux", "intruder"), ("yehat", "terminator"),
    ("melnorme", "trader"), ("druuge", "mauler"), ("ilwrath", "avenger"),
    ("mycon", "podship"), ("slylandro", "probe"), ("umgah", "drone"),
    ("urquan", "dreadnought"), ("zoqfotpik", "stinger"),
    ("syreen", "penetrator"), ("kohrah", "marauder"),
    ("yehat", "terminator"),
]

# a 3x5 font for the labels (UQM's are pictures in the art)
FONT = {
    "F": ["###", "#..", "##.", "#..", "#.."],
    "U": ["#.#", "#.#", "#.#", "#.#", "###"],
    "E": ["###", "#..", "##.", "#..", "###"],
    "L": ["#..", "#..", "#..", "#..", "###"],
    "C": [".##", "#..", "#..", "#..", ".##"],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
    "W": ["#.#", "#.#", "###", "###", "#.#"],
}


def ani(path):
    d = os.path.dirname(path)
    out = []
    for line in open(path):
        p = line.split()
        if len(p) >= 5:
            out.append((Image.open(os.path.join(d, p[0])).convert("RGBA"),
                        int(p[3]), int(p[4])))
    return out


def lit(px):
    r, g, b, a = px
    return a > 0 and r + g + b > 120


def near(rgb):
    return min(range(16), key=lambda i: sum((a - b) ** 2
                                            for a, b in zip(rgb, PAL[i])))


def main():
    base, out = sys.argv[1], sys.argv[2]
    pix = [[0] * (W * 8) for _ in range(ROWS * 8)]
    col = [[(WHITE << 4) | BLACK] * W for _ in range(ROWS)]

    # the grids: 2 cells each side, a line on each cell's top and left
    for cy in range(ROWS):
        for cx in GRID_CELLS:
            col[cy][cx] = (GRID << 4) | BLACK
            for y in range(8):
                for x in range(8):
                    if y == 0 or x == 0:
                        pix[cy * 8 + y][cx * 8 + x] = 1
    for cy in range(ROWS):          # the right edge of each grid
        for y in range(8):
            pix[cy * 8 + y][15] = pix[cy * 8 + y][63] = 1
    # the middle: the hull's cells, the spine's
    for cy in range(ROWS):
        for cx in MID:
            col[cy][cx] = ((SPINE if cx in SPINE_CELLS else HULL) << 4) | BLACK
    fs = ani(os.path.join(base, "ui", "flagshipstatus.ani"))
    art, hx, hy = fs[0]
    ax, ay = 1 - hx, 1 - hy         # (drawn at (1, 1), sis.c)
    for y in range(art.height):
        for x in range(art.width):
            ux, uy = ax + x, ay + y
            if 19 <= ux <= 43 and 45 <= uy <= 106 and lit(art.getpixel((x, y))):
                px, py = ux + UX, uy + UY
                if 0 <= py < ROWS * 8:
                    pix[py][px] = 1
    # the labels: FUEL in row 0, CREW in row 10 (the numbers: the
    # program's, rows 1 and 11)
    def label(s, cy, c):
        w = len(s) * 4 - 1
        x0 = 16 + (32 - w) // 2
        for i, ch in enumerate(s):
            for r, line in enumerate(FONT[ch]):
                for k, v in enumerate(line):
                    if v == "#":
                        pix[cy * 8 + 2 + r][x0 + i * 4 + k] = 1
        for cx in MID:
            col[cy][cx] = (c << 4) | BLACK
    label("FUEL", 0, FUEL_C)
    label("CREW", 10, CREW_C)
    for cx in MID:
        col[1][cx] = (FUEL_C << 4) | BLACK
        col[11][cx] = (CREW_C << 4) | BLACK

    # the cells, each once
    cells, index = [], []
    for cy in range(ROWS):
        for cx in range(W):
            b = []
            for y in range(8):
                v = 0
                for x in range(8):
                    v = v << 1 | pix[cy * 8 + y][cx * 8 + x]
                b.append(v)
            key = tuple(b) + (col[cy][cx],)
            if key not in cells:
                cells.append(key)
            index.append(cells.index(key))

    # the modules' pieces: frames 2..22, each up to 9 x 3, as 16-bit rows
    # with its place: x from the picture's left, y of slot 0 (UQM: each
    # next slot 3 pixels up)
    pieces = []
    for f in range(2, 23):
        im, phx, phy = fs[f]
        rows = []
        for y in range(3):
            v = 0
            for x in range(16):
                if x < im.width and y < im.height and lit(im.getpixel((x, y))):
                    v |= 0x8000 >> x
            rows.append(v)
        # its origin: thrusters (2, 3) (1, 0); jets (4, 5) (1, 0);
        # modules (6..) (1, 1) (sis.c)
        ox, oy = (1, 1) if f >= 6 else (1, 0)
        pieces.append((ox - phx + UX, oy - phy + UY, rows))

    # the escorts' icons
    icons = []
    for d, n in RACES:
        im = Image.open(os.path.join(base, "ships", d,
                                     n + "-icons-000.png")).convert("RGBA")
        cnt = {}
        rows = []
        for y in range(16):
            v = 0
            for x in range(16):
                if x < im.width and y < im.height:
                    p = im.getpixel((x, y))
                    if lit(p):
                        v |= 0x8000 >> (x + (16 - im.width) // 2)
                        c = near(p[:3])
                        if c not in (BLACK, DGREY):
                            cnt[c] = cnt.get(c, 0) + 1
            rows.append(v)
        top = (16 - im.height) // 2
        rows = [0] * top + rows[:16 - top]
        while rows and rows[-1] == 0:
            rows.pop()
        first = 0
        while first < len(rows) and rows[first] == 0:
            first += 1
        icons.append((max(cnt, key=cnt.get) if cnt else WHITE, first,
                      rows[first:]))

    L = ["; data/panel64.inc - SOLARSYS's flight panel picture, generated by",
         "; tools/mkpanel.py from UQM's pictures: do not edit.",
         "PN_W = %d" % W, "PN_ROWS = %d" % ROWS,
         "PN_FUEL_C = %d" % FUEL_C, "PN_CREW_C = %d" % CREW_C,
         "PN_NRACES = %d" % len(icons),
         "; the cells' 8 bytes, then their colours (fg << 4 | bg)",
         "pn_cell:"]
    for c in cells:
        L.append("        .byte " + ", ".join(str(v) for v in c[:8]))
    L.append("pn_ccol:")
    for i in range(0, len(cells), 16):
        L.append("        .byte " + ", ".join(str(c[8]) for c in cells[i:i + 16]))
    L.append("; the picture's cells, row by row")
    L.append("pn_map:")
    for i in range(0, len(index), W):
        L.append("        .byte " + ", ".join(str(v) for v in index[i:i + W]))
    L += ["; the pieces (UQM's frames 2..22): x, y of slot 0, then 3 rows of",
          "; 16 bits (high byte first)", "pn_piece:"]
    for x, y, rows in pieces:
        L.append("        .byte %d, %d, %s" % (x, y, ", ".join(
            "%d, %d" % (v >> 8, v & 255) for v in rows)))
    L += ["; the icons: the colour, the first row, the rows' count, the rows",
          "; (2 bytes each, high first); pn_icon_lo, _hi: each race's"]
    for k, (c, first, rows) in enumerate(icons):
        L.append("pn_icon%d:" % k)
        L.append("        .byte %d, %d, %d" % (c, first, len(rows)))
        for i in range(0, len(rows), 8):
            L.append("        .byte " + ", ".join(
                "%d, %d" % (v >> 8, v & 255) for v in rows[i:i + 8]))
    L.append("pn_icon_lo:")
    L.append("        .lobytes " + ", ".join("pn_icon%d" % k for k in range(len(icons))))
    L.append("pn_icon_hi:")
    L.append("        .hibytes " + ", ".join("pn_icon%d" % k for k in range(len(icons))))
    L.append("")
    open(out, "w").write("\n".join(L))
    total = len(cells) * 9 + len(index) + len(pieces) * 8 + len(icons) * 5 \
        + sum(len(r) * 2 for c, f, r in icons)
    print("mkpanel: %d cells, %d pieces, %d icons: %d bytes"
          % (len(cells), len(pieces), len(icons), total))
    if len(sys.argv) > 3:
        img = Image.new("RGB", (W * 8, ROWS * 8))
        for y in range(ROWS * 8):
            for x in range(W * 8):
                c = col[y >> 3][x >> 3]
                img.putpixel((x, y), PAL[c >> 4 if pix[y][x] else c & 15])
        img.resize((W * 24, ROWS * 24), Image.NEAREST).save(sys.argv[3])


main()
