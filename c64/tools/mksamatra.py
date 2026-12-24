#!/usr/bin/env python3
"""mksamatra.py - the Sa-Matra's pictures for its race code
(game/races/samatra.c, C64FULLUQMPORT.md Phase 9) from UQM's
ships/samatra (CC BY-NC-SA 2.5): data/samatra64.h.

usage: mksamatra.py UQM_SHIPS OUT.h [PREVIEW.png]

The arena is UQM's space at its smallest scale (the -sml pictures: one
display pixel each, battle64.h), the Sa-Matra in its middle (128, 100):

  - its body (samatra-sml-000) as hires characters on the background,
    one colour a cell (its turret, frames 1-10, is the ship's sprite:
    tools/mkgfx.py);
  - the eight generators (generator-sml, at lastbat.c's offsets / 4,
    moved to the nearest cell: one character each as the race draws
    them) as 8x8 masks, three of their frames;
  - the gate (samatra-sml-011..013, 22 x 3 under the body) as three
    8-pixel strips, three frames.
"""
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mkgfx import C64, nearest, read_ani  # noqa: E402
from PIL import Image  # noqa: E402

CX, CY = 128, 100           # the Sa-Matra's centre, display px
W, H = 256, 200
# lastbat.c samatra_preprocess offs[] (UQM display px, the -big scale)
GEN_OFFS = [(-127 - 9, -53 + 18), (-38 - 9, -88 + 18), (44 - 9, -85 + 18),
            (127 - 9, -60 + 18), (124 - 9, 28 + 18), (73 - 9, 61 + 18),
            (-87 - 9, 58 + 18), (-136 - 9, 29 + 18)]
GEN_FRAMES = (0, 3, 6)
# free character codes (render64.c): after the font (83..95), and the
# soft sprites' last 16 of each buffer's 80 (the Sa-Matra's battle uses
# 64 a buffer: SAM_DYN_N)
SAM_DYN_N = 64
CODES = (list(range(83, 96)) + list(range(96 + SAM_DYN_N, 176))
         + list(range(176 + SAM_DYN_N, 256)))


def pixels(path):
    """(w, h, rows of None or (r, g, b)); black is empty"""
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = im.load()
    return w, h, [[None if px[x, y][3] < 128 or px[x, y][:3] == (0, 0, 0)
                   else px[x, y][:3] for x in range(w)] for y in range(h)]


def colour(p):
    """a source colour as a C64 one: greys (the shell) grey"""
    r, g, b = p
    if max(r, g, b) - min(r, g, b) < 12:
        lum = (r + g + b) // 3
        return 11 if lum < 80 else 12 if lum < 150 else 15 if lum < 200 else 1
    c = nearest(p)
    return c if c else 11


def lit(p):
    return p is not None and 0.3 * p[0] + 0.59 * p[1] + 0.11 * p[2] > 30


def c_bytes(name, data, ctype="unsigned char"):
    s = "static const %s %s[%d] = {\n" % (ctype, name, len(data))
    for i in range(0, len(data), 12):
        s += "    " + ", ".join(
            ("%d" % v) if ctype == "signed char" else "0x%02x" % v
            for v in data[i:i + 12]) + ",\n"
    return s + "};\n"


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    d = os.path.join(sys.argv[1], "samatra")
    out = sys.argv[2]
    ani = read_ani(os.path.join(d, "samatra-sml.ani"))
    gani = read_ani(os.path.join(d, "generator-sml.ani"))

    # the body, painted at the centre
    img = [[None] * W for _ in range(H)]
    png, hx, hy = ani[0]
    w, h, pix = pixels(os.path.join(d, png))
    for y in range(h):
        for x in range(w):
            if pix[y][x]:
                img[CY - hy + y][CX - hx + x] = pix[y][x]
    x0, y0 = (CX - hx) // 8, (CY - hy) // 8
    x1, y1 = (CX - hx + w - 1) // 8, (CY - hy + h - 1) // 8
    cols, rows = x1 - x0 + 1, y1 - y0 + 1
    chars, index, cmap, ccol = [], {}, [], []
    for cy in range(y0, y1 + 1):
        for cx in range(x0, x1 + 1):
            bits, cnt = bytearray(8), Counter()
            for y in range(8):
                for x in range(8):
                    p = img[cy * 8 + y][cx * 8 + x]
                    if lit(p):
                        bits[y] |= 0x80 >> x
                        cnt[colour(p)] += 1
            if not any(bits):
                cmap.append(0)
                ccol.append(0)
                continue
            bits = bytes(bits)
            if bits not in index:
                index[bits] = len(chars)
                chars.append(bits)
            cmap.append(CODES[index[bits]])
            ccol.append(cnt.most_common(1)[0][0])
    if len(chars) > len(CODES):
        sys.exit("mksamatra: %d characters, room for %d" % (len(chars),
                                                            len(CODES)))

    # the generators: centres at 4 mod 8 (one cell as race_plot draws
    # an 8-row mask centred there)
    gdx, gdy = [], []
    for ox, oy in GEN_OFFS:
        gx = CX + round(ox / 4)
        gy = CY + round(oy / 4)
        gx = (gx - 4 + 4) // 8 * 8 + 4
        gy = (gy - 4 + 4) // 8 * 8 + 4
        gdx.append(gx - CX)
        gdy.append(gy - CY)
    gmask, gcnt = bytearray(), Counter()
    for f in GEN_FRAMES:
        png, hx, hy = gani[f]
        w, h, pix = pixels(os.path.join(d, png))
        m = bytearray(8)
        for y in range(h):
            for x in range(w):
                sx, sy = x - hx + 4, y - hy + 4
                # (all of it: dark reds, darker than the body's
                # threshold; red, as UQM shows them)
                if pix[y][x] and 0 <= sx < 8 and 0 <= sy < 8:
                    m[sy] |= 0x80 >> sx
                    gcnt[2] += 1
        gmask += m

    # the gate: 3 strips of 3 rows, 3 frames; left edge and top
    gate, gtcnt = bytearray(), Counter()
    gx0 = gy0 = None
    for f in (11, 12, 13):
        png, hx, hy = ani[f]
        w, h, pix = pixels(os.path.join(d, png))
        gx0, gy0 = CX - hx, CY - hy
        for s in range(3):
            for y in range(3):
                v = 0
                for x in range(8):
                    sx = s * 8 + x
                    if sx < w and y < h and pix[y][sx]:
                        v |= 0x80 >> x
                        gtcnt[colour(pix[y][sx])] += 1
                gate.append(v)

    with open(out, "w") as fh:
        fh.write("/* auto-generated by tools/mksamatra.py from UQM's ships/samatra\n"
                 " * (UQM content: CC BY-NC-SA 2.5, see ../uqm/COPYING) - do not\n"
                 " * edit */\n#ifndef SAMATRA64_H\n#define SAMATRA64_H\n\n")
        fh.write("/* the centre, display px */\n#define SAM_X %d\n#define SAM_Y %d\n"
                 % (CX, CY))
        fh.write("/* the soft sprites' characters a buffer in its battle */\n"
                 "#define SAM_DYN_N %d\n" % SAM_DYN_N)
        fh.write("/* the body: cells from (SAM_C0, SAM_R0), SAM_COLS x SAM_ROWS;\n"
                 " * per cell its character code (0: empty) and colour, then\n"
                 " * each code's 8 bytes (SAM_NCHR of them, in CODES's order:\n"
                 " * 83.., then the soft sprites' last %d of each buffer's 80) */\n"
                 % (80 - SAM_DYN_N))
        fh.write("#define SAM_C0 %d\n#define SAM_R0 %d\n#define SAM_COLS %d\n"
                 "#define SAM_ROWS %d\n#define SAM_NCHR %d\n"
                 % (x0, y0, cols, rows, len(chars)))
        fh.write(c_bytes("sam_map", cmap))
        fh.write(c_bytes("sam_col", ccol))
        fh.write(c_bytes("sam_chr", b"".join(chars)))
        fh.write("/* the generators' masks (%d frames of 8 rows), colour */\n"
                 % len(GEN_FRAMES))
        fh.write("#define SAM_GEN_FRAMES %d\n#define SAM_GEN_COL %d\n"
                 % (len(GEN_FRAMES), gcnt.most_common(1)[0][0]))
        fh.write(c_bytes("sam_gmask", gmask))
        # its parts as race elements (races/samatra.c): kind, place
        # (display px from the middle), radius, hits
        parts = [(1, gdx[k], gdy[k], 4, 15) for k in range(8)]
        parts.append((2, gx0 - CX + 11, gy0 - CY + 1, 5, 255))   # the gate
        parts += [(3, -26, 0, 12, 255), (3, 20, 0, 12, 255)]    # its body
        fh.write("/* its parts (races/samatra.c's elements): SAM_K_* kind,\n"
                 " * place from the middle (display px), radius, hits: the\n"
                 " * generators (lastbat.c's offsets / 4, in a cell each),\n"
                 " * the gate, the body beside its middle (74 x 37 px as three\n"
                 " * circles with the Sa-Matra's own) */\n")
        fh.write("#define SAM_K_GEN 1\n#define SAM_K_GATE 2\n#define SAM_K_BODY 3\n"
                 "#define SAM_NPARTS %d\n" % len(parts))
        for i, name in enumerate(("sam_pk", "sam_px", "sam_py", "sam_pr", "sam_ph")):
            fh.write(c_bytes(name, [q[i] for q in parts],
                             "signed char" if i in (1, 2) else "unsigned char"))
        fh.write("/* the gate: from (SAM_X + SAM_GATE_DX, SAM_Y + SAM_GATE_DY),\n"
                 " * 3 frames of 3 strips (8 px) of 3 rows */\n")
        fh.write("#define SAM_GATE_DX %d\n#define SAM_GATE_DY %d\n#define SAM_GATE_COL %d\n"
                 % (gx0 - CX, gy0 - CY, gtcnt.most_common(1)[0][0]))
        fh.write(c_bytes("sam_gate", gate))
        fh.write("\n#endif /* SAMATRA64_H */\n")
    sys.stderr.write("mksamatra: body %dx%d cells, %d characters; generators %s\n"
                     % (cols, rows, len(chars), list(zip(gdx, gdy))))

    if len(sys.argv) > 3:           # preview: the body and its parts
        im = Image.new("RGB", (W, H))
        for r in range(rows):
            for c in range(cols):
                code = cmap[r * cols + c]
                if not code:
                    continue
                bits = chars[CODES.index(code)]
                for y in range(8):
                    for x in range(8):
                        if bits[y] & (0x80 >> x):
                            im.putpixel(((x0 + c) * 8 + x, (y0 + r) * 8 + y),
                                        C64[ccol[r * cols + c]])
        gc = C64[gcnt.most_common(1)[0][0]]
        for k in range(8):
            for y in range(8):
                for x in range(8):
                    if gmask[y] & (0x80 >> x):
                        im.putpixel((CX + gdx[k] - 4 + x, CY + gdy[k] - 4 + y), gc)
        tc = C64[gtcnt.most_common(1)[0][0]]
        for s in range(3):
            for y in range(3):
                for x in range(8):
                    if gate[s * 3 + y] & (0x80 >> x):
                        im.putpixel((gx0 + s * 8 + x, gy0 + y), tc)
        im.crop((72, 60, 184, 140)).resize((448, 320), Image.NEAREST).save(sys.argv[3])


if __name__ == "__main__":
    main()
