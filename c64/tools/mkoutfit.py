#!/usr/bin/env python3
"""mkoutfit.py - the outfit screen's picture and its pieces (game/sbovl64.c
outfit_screen; C64FULLUQMPORT.md section 7.10): UQM's flagship blueprint
(ui/outfit-000.png) and the pieces UQM draws on it (ui/outfitmodules:
starbase.c DrawShipPiece, outfit.c DisplayLanders), each piece as the
multicolour cells it covers.

The picture is 40 x 22 cells (tools/mkportrait -stretch): UQM's 243 x 187
pixels padded by PAD on the left and cut to 240 across, so a slot's 12
pixels are 2 cells; 187 down as 176 lines.  An element is a slot of a
row (16 modules, 11 drives, 8 jets, 10 landers); its cells, the cells
any of its pieces' pixels fall in, are the same for each slot of a row
moved by the row's pitch (2 cells; the landers 5 for two), and no two
elements share a cell (both checked; GIVE_UP's rows left out).  A piece's cells come from the
picture converted with every slot of its row holding it, the empty
slot's from the picture itself, at a slot in the row's middle.

Writes PICTURE.raw (mkportrait's raw of the empty blueprint: bitmap,
colours, colour RAM, background), PIECES.bin (the pieces' cells, for
the RAM under the I/O at $D000: tools/mkydicon.py --plain) and HEADER.h
(the rows' cells, the pieces' addresses: data/outfit64.h).

usage: mkoutfit.py UQM_BASE MKPORTRAIT PICTURE.raw PIECES.bin HEADER.h
                   [PREVIEW.png]
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

SRC_W, SRC_H = 243, 187             # ui/outfit-000.png
PAD, CUT_W = 1, 240                 # (17 + PAD) * 2 / 3: cell 3's start
COLS, ROWS = 40, 22
UP = 4                              # (the picture drawn 4 times as fine)
IO_AT, IO_END = 0xD000, 0xE000
NUM_MODULES, EMPTY = 20, 20         # sis.h (EMPTY_SLOT)
MODULES = list(range(3, 20)) + [EMPTY]  # the modules, the bomb's, empty
# the rows: slots, pitch (cells a slot), the slot whose cells are kept,
# each slot's frames (outfitmodules' index, x, y; sis.h's *_TOP_*,
# *_SIDE_*, the side view's frame the top's + 25; outfit.c LANDER_*)
SLOTS = {"mod": 16, "drive": 11, "jet": 8, "lander": 10}
# rows a row's pieces give up to the drives' (a line or two of pixels
# each: the jets' lower lights' ends, the landers' top line)
GIVE_UP = {"jet": (20,), "lander": (7,)}


def frames(kind, k, t=None):
    if kind == "mod":
        return [(t, 17 + 12 * k, 117), (t + 25, 17 + 12 * k, 14)]
    if kind == "drive":
        return [(1, 33 + 12 * k, 86), (26, 31 + 12 * k, 56)]
    if kind == "jet":
        return [(2, 70 + 12 * k, 94), (27, 71 + 12 * k, 48)]
    return [(0, 24 + 15 * k, 67)]


class Art:
    def __init__(self, base):
        self.ui = os.path.join(base, "ui")
        self.ani = [ln.split() for ln in
                    open(os.path.join(self.ui, "outfitmodules.ani"))]
        self.cache = {}

    def frame(self, i):
        if i not in self.cache:
            f, _, _, hx, hy = self.ani[i]
            self.cache[i] = (Image.open(os.path.join(self.ui, f))
                             .convert("RGBA"), int(hx), int(hy))
        return self.cache[i]

    def render(self, pieces):
        """the blueprint with pieces: (kind, slot, type) each"""
        im = Image.open(os.path.join(self.ui, "outfit-000.png"))
        im = im.convert("RGBA")
        for kind, k, t in pieces:
            for i, x, y in frames(kind, k, t):
                f, hx, hy = self.frame(i)
                im.alpha_composite(f, (x - hx, y - hy))
        out = Image.new("RGBA", (CUT_W, SRC_H), (0, 0, 0, 255))
        out.alpha_composite(im.crop((0, 0, CUT_W - PAD, SRC_H)), (PAD, 0))
        return out.convert("RGB")

    def cells(self, kind, k, types):
        """the cells (col, row) any of the slot's pieces' pixels fall in"""
        out = set()
        for t in types:
            for i, x, y in frames(kind, k, t):
                f, hx, hy = self.frame(i)
                a = f.split()[3].load()
                for py in range(f.size[1]):
                    for px in range(f.size[0]):
                        if not a[px, py]:
                            continue
                        sx = x - hx + px + PAD
                        sy = y - hy + py
                        c0 = int(sx * 2 / 3 / 4)
                        c1 = int(((sx + 1) * 2 / 3 - 1e-6) / 4)
                        r0 = int(sy * ROWS * 8 / SRC_H / 8)
                        r1 = int(((sy + 1) * ROWS * 8 / SRC_H - 1e-6) / 8)
                        for c in range(c0, c1 + 1):
                            for r in range(r0, r1 + 1):
                                if 0 <= c < COLS and 0 <= r < ROWS \
                                        and r not in GIVE_UP.get(kind, ()):
                                    out.add((c, r))
        return out


def types_of(kind):
    return MODULES if kind == "mod" else [None]


def convert(mkp, im, tmp, name):
    png = os.path.join(tmp, name + ".png")
    raw = os.path.join(tmp, name + ".raw")
    im.resize((CUT_W * UP, SRC_H * UP), Image.NEAREST).save(png)
    subprocess.run([mkp, "-cols", str(COLS), "-rows", str(ROWS), "-stretch",
                    "-bg", "0", "-blur", "0", png, raw], check=True,
                   stdout=subprocess.DEVNULL)
    return open(raw, "rb").read()


def cell_bytes(raw, c, r):
    o = r * COLS + c
    n = COLS * ROWS
    return (raw[o * 8:o * 8 + 8], raw[n * 8 + o], raw[n * 9 + o])


def runs(cells):
    """the cells as runs along their rows: (row, col, n)"""
    out = []
    for c, r in sorted(cells, key=lambda q: (q[1], q[0])):
        if out and out[-1][0] == r and out[-1][1] + out[-1][2] == c:
            out[-1][2] += 1
        else:
            out.append([r, c, 1])
    return [tuple(x) for x in out]


def icon(raw, rs, dx):
    """the runs' cells (moved by dx) of a converted picture: for each
    run its bitmap, its colours, its colour RAM"""
    out = b""
    for r, c, n in rs:
        cs = [cell_bytes(raw, c + dx + i, r) for i in range(n)]
        out += b"".join(q[0] for q in cs) + bytes(q[1] for q in cs) \
            + bytes(q[2] for q in cs)
    return out


def main():
    if len(sys.argv) not in (6, 7):
        sys.exit(__doc__)
    base, mkp, pic_out, pieces_out, hdr_out = sys.argv[1:6]
    art = Art(base)
    # the elements' cells: each row's slots alike, none shared
    foot = {}
    owner = {}
    for kind, n in SLOTS.items():
        for k in range(n):
            cs = art.cells(kind, k, types_of(kind))
            foot[kind, k] = cs
            for q in cs:
                if q in owner:
                    sys.exit("mkoutfit: cell %s: %s %d and %s %d"
                             % (q, kind, k, owner[q][0], owner[q][1]))
                owner[q] = (kind, k)
    tmpl = {}
    for kind, n in SLOTS.items():
        for k in range(n):
            ref, pitch = ((k % 2, 5 * (k // 2)) if kind == "lander"
                          else (0, 2 * k))
            moved = set((c + pitch, r) for c, r in foot[kind, ref])
            if foot[kind, k] != moved:
                sys.exit("mkoutfit: %s %d's cells are not slot %d's moved"
                         % (kind, k, ref))
    tmpl = {"mod": runs(foot["mod", 0]), "drive": runs(foot["drive", 0]),
            "jet": runs(foot["jet", 0]), "lander0": runs(foot["lander", 0]),
            "lander1": runs(foot["lander", 1])}
    tmp = tempfile.mkdtemp(prefix="mkoutfit")
    pic = convert(mkp, art.render([]), tmp, "base")
    open(pic_out, "wb").write(pic)
    table = b""
    addr = {}

    def put(name, data):
        nonlocal table
        addr[name] = IO_AT + len(table)
        table += data
    # the modules from slot 7, the drives' from 5, the jets' from 3, the
    # landers' from 4 and 5 (each row's middle)
    for t in MODULES:
        raw = pic if t == EMPTY else convert(
            mkp, art.render([("mod", k, t) for k in range(16)]), tmp,
            "mod%d" % t)
        put("mod%d" % t, icon(raw, tmpl["mod"], 14))
    raw = convert(mkp, art.render([("drive", k, None) for k in range(11)]),
                  tmp, "drive")
    put("drive_on", icon(raw, tmpl["drive"], 10))
    put("drive_off", icon(pic, tmpl["drive"], 10))
    raw = convert(mkp, art.render([("jet", k, None) for k in range(8)]),
                  tmp, "jet")
    put("jet_on", icon(raw, tmpl["jet"], 6))
    put("jet_off", icon(pic, tmpl["jet"], 6))
    raw = convert(mkp, art.render([("lander", k, None) for k in range(10)]),
                  tmp, "lander")
    for ph in (0, 1):
        put("lander%d_on" % ph, icon(raw, tmpl["lander%d" % ph], 10))
        put("lander%d_off" % ph, icon(pic, tmpl["lander%d" % ph], 10))
    if IO_AT + len(table) > IO_END:
        sys.exit("mkoutfit: the pieces take %d bytes, over the 4 KB"
                 % len(table))
    open(pieces_out, "wb").write(table)

    def size(rs):
        return sum(n for _, _, n in rs) * 10
    h = ["/* outfit64.h - the outfit screen's pieces (tools/mkoutfit.py,",
         " * make portraits; game/sbovl64.c outfit_screen): each row's",
         " * cells, its slot 0's as runs (row, col, cells), a slot k's",
         " * moved by OD_PITCH * k (the landers: two a pitch, odd and even",
         " * each its own); the pieces' cells in the RAM under the I/O",
         " * (the file odicon), each run's bitmap, colours, colour RAM */",
         "#define OD_PITCH 2",
         "#define OD_LANDER_PITCH 5"]
    for name, rs in tmpl.items():
        u = name.upper()
        h.append("static const ph_u8 od_%s_runs[] = { %s };"
                 % (name, ", ".join("%d, %d, %d" % q for q in rs)))
        h.append("#define OD_%s_RUNS %d" % (u, len(rs)))
        h.append("#define OD_%s_SIZE %d" % (u, size(rs)))
    h.append("/* a module's (3 .. 19, EMPTY_SLOT: od_mod[t - 3], the last) */")
    h.append("static const ph_u16 od_mod[] = { %s };"
             % ", ".join("0x%04X" % addr["mod%d" % t] for t in MODULES))
    for name in ("drive_on", "drive_off", "jet_on", "jet_off", "lander0_on",
                 "lander0_off", "lander1_on", "lander1_off"):
        h.append("#define OD_%s 0x%04X" % (name.upper(), addr[name]))
    h.append("#define OD_MAX_SIZE %d" % max(size(rs) for rs in tmpl.values()))
    open(hdr_out, "w").write("\n".join(h) + "\n")
    print("mkoutfit: %s; the pieces %d bytes at $%04X; cells: modules %d, "
          "drives %d, jets %d, landers %d/%d"
          % (os.path.basename(pic_out), len(table), IO_AT,
             size(tmpl["mod"]) // 10, size(tmpl["drive"]) // 10,
             size(tmpl["jet"]) // 10, size(tmpl["lander0"]) // 10,
             size(tmpl["lander1"]) // 10))
    if len(sys.argv) == 7:
        art.render([("mod", k, MODULES[k % 17]) for k in range(16)]
                   + [("drive", k, None) for k in range(11)]
                   + [("jet", k, None) for k in range(8)]
                   + [("lander", k, None) for k in range(10)]
                   ).resize((CUT_W * 2, SRC_H * 2), Image.NEAREST) \
            .save(sys.argv[6])


if __name__ == "__main__":
    main()
