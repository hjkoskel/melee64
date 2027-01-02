#!/usr/bin/env python3
"""mkslides.py - UQM's slide presentations for the SLIDES program
(game/main_slides.c, C64FULLUQMPORT.md Phase 9): the intro
(cutscene/intro/intro.txt: Introduction) and the ending
(cutscene/ending/final.txt: Victory).

  tools/mkslides.py UQM_CONTENT OUT_DIR HEADER [PREVIEW.png]

OUT_DIR gets (the story disk's files, make uqm64s.d81):
  si, sf    the two scripts (below): intro, final
  sl00..    the pictures (below), each once (DRAW n of an ANI: its
            n-th picture)

HEADER (data/slides64.h): the picture's rows, the largest script and
packed picture (main_slides.c's buffers).

A picture: UQM's 320 x 200, 160 x 168 multicolour on the C64 (21 rows
of 40 cells: scaled to 184 lines, 8 cut off at the top and the bottom;
row 21 is black, the 3 rows below are text, for the subtitles,
game/slides_c64.s); a cell's colours its 3 most used, the background
black.  Its 8400 bytes, the bitmap (6720), the screen's colours (840:
high nibble %01, low %10) and the colour RAM's (840: %11), packed
(pack below).

pack: a byte b < $80: b + 1 bytes as they are follow; b >= $80: a copy
of what was unpacked already, ((b >> 3) & 15) + 3 bytes, from
((b & 7) << 8 | the next byte) + 1 bytes back.  Unpacked to its known
length (game/main_slides.c sl_unpack).

A script: its opcodes (UQM's, intro.c DoPresentation) as bytes, times
in PAL frames (UQM's ms / 20), 16 bits, low byte first:
  $00         the end
  $01 n       DRAW: picture n (sl<n>)
  $02 t       WAIT t (fire skips it)
  $03 t       SYNC: until t after the last RESYNC (no skip)
  $04         RESYNC
  $05 t       FTB: t + 5 frames, then black (a fade: the C64 blanks)
  $06 t       FTC: shown, then t + 5 frames
  $07 t       FTW: as FTB, to white
  $08 n s..   TFI: n rows of text, each NUL-ended (PETSCII as cc65's
              strings; centred)
  $09         TFO: the text away
  $0A         CLS: black, no picture
  $0B n       MUSIC: tune n of TUNES (main_slides.c; tools/mkmusic.py)
  $0C n       ANIM: the animation sa<n> played (tools/mkvictory.py)
The ending's script ("sf") starts with UQM's victory sequences
(cutscene/ending/ending.txt: victory1.txt, victory2.txt, then
final.txt): each its tune, its animation, its fade (victory_ops).
UQM's DIMS, TC, TBC, TE, FONT, TFC, TVA (the text: white on black at
the bottom) are left out.
"""
import os
import sys
import textwrap

from PIL import Image

# the C64's colours as a PAL machine shows them (Colodore, VICE's
# default look): png2c64's palette is the host renderer's, darker, and
# would map pale tones to the bright yellow and light red
C64_PALETTE = [
    (0x00, 0x00, 0x00), (0xFF, 0xFF, 0xFF), (0x81, 0x33, 0x38),
    (0x75, 0xCE, 0xC8), (0x8E, 0x3C, 0x97), (0x56, 0xAC, 0x4D),
    (0x2E, 0x2C, 0x9B), (0xED, 0xF1, 0x71), (0x8E, 0x50, 0x29),
    (0x55, 0x38, 0x00), (0xC4, 0x6C, 0x71), (0x4A, 0x4A, 0x4A),
    (0x7B, 0x7B, 0x7B), (0xA9, 0xFF, 0x9F), (0x70, 0x6D, 0xEB),
    (0xB2, 0xB2, 0xB2)]


def nearest_c64(rgb):
    return min(range(16), key=lambda i: dist(C64_PALETTE[i], rgb))

ROWS = 21                           # the picture's rows of cells
SCALED = 184                        # its lines scaled, before the cut
TEXT_ROWS = 3
COLS = 40
FRAME_MS = 20

PRES = (("si", "cutscene/intro/intro.txt"),
        ("sf", "cutscene/ending/final.txt"))
SKIP = {"DIMS", "TC", "TBC", "TE", "FONT", "TFC", "TVA"}
# MUSIC's tunes, in main_slides.c's order (game/slmus_c64.s)
TUNES = ["cutscene/intro/introx.mod", "cutscene/ending/victoryf.mod",
         "cutscene/ending/victory1.mod", "cutscene/ending/victory2.mod"]


def entries(path):
    """a string table's entries (each after a "#(name)" line): (opcode,
    its argument's lines)"""
    ents, cur = [], None
    for line in open(path, encoding="latin-1").read().split("\n"):
        if line.startswith("#("):
            if cur is not None:
                ents.append(cur)
            cur = []
            continue
        if cur is None:
            cur = []
        cur.append(line.rstrip("\r"))
    if cur is not None:
        ents.append(cur)
    out = []
    for e in ents:
        while e and not e[-1].strip():
            e.pop()
        while e and not e[0].strip():
            e.pop(0)
        if e:
            op, _, rest = e[0].partition(" ")
            out.append((op, [rest] + e[1:]))
    return out


def frames(arg):
    return max(0, (int(arg.split()[0]) + FRAME_MS // 2) // FRAME_MS)


def word(v):
    assert 0 <= v < 65536
    return [v & 255, v >> 8]


def rows_of(lines):
    """a subtitle's rows: its lines, each wrapped at 40 columns"""
    out = []
    for ln in lines:
        ln = " ".join(ln.split())
        out += textwrap.wrap(ln, COLS) or [""]
    if len(out) > TEXT_ROWS:
        sys.exit("mkslides: a subtitle of %d rows: %r" % (len(out), lines))
    for r in out:
        if any(ord(c) < 32 or ord(c) > 126 for c in r):
            sys.exit("mkslides: a character not in the font: %r" % r)
    return out


def script(content, path, pics):
    """the script's bytes; its pictures added to pics (paths)"""
    out = []
    ani = []
    for op, arg in entries(os.path.join(content, path)):
        a = arg[0]
        if op in SKIP:
            continue
        if op == "ANI":
            d = os.path.join(content, a.split()[0].split("/", 1)[1])
            ani = [os.path.join(os.path.dirname(d), ln.split()[0])
                   for ln in open(d) if ln.strip()]
        elif op == "DRAW":
            p = ani[int(a.split()[0])]
            if p not in pics:
                pics.append(p)
            out += [1, pics.index(p)]
        elif op == "WAIT":
            out += [2] + word(frames(a))
        elif op == "SYNC":
            out += [3] + word(frames(a))
        elif op == "RESYNC":
            out += [4]
        elif op in ("FTB", "FTC", "FTW"):
            out += [{"FTB": 5, "FTC": 6, "FTW": 7}[op]] + word(frames(a) + 5)
        elif op == "TFI":
            r = rows_of(arg)
            out += [8, len(r)]
            for t in r:
                out += [petscii(c) for c in t] + [0]
        elif op == "TFO":
            out += [9]
        elif op == "CLS":
            out += [10]
        elif op == "MUSIC":
            out += [11, TUNES.index(a.split()[0].split("/", 1)[1])]
        else:
            sys.exit("mkslides: %s: opcode %s" % (path, op))
    return bytes(out + [0])


def victory_ops():
    """victory1.txt and victory2.txt's opcodes but the drawing (the
    animations'): CLS, MUSIC, ANIM, then victory1's WAIT 400 and FTB
    400, victory2's FTB 800"""
    return bytes(
        [10, 11, TUNES.index("cutscene/ending/victory1.mod"), 12, 1,
         2] + word(frames("400")) + [5] + word(frames("400") + 5) +
        [10, 11, TUNES.index("cutscene/ending/victory2.mod"), 12, 2,
         5] + word(frames("800") + 5))


def petscii(c):
    """cc65's charmap: a-z to $41.., A-Z to $C1.."""
    o = ord(c)
    if 0x61 <= o <= 0x7A:
        return o - 0x20
    if 0x41 <= o <= 0x5A:
        return o + 0x80
    return o


def dist(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b))


def convert(path):
    """a picture's 8800 bytes, and its look (160 x 176 indices)"""
    im = Image.open(path).convert("RGB").resize((160, SCALED), Image.BOX)
    cut = (SCALED - ROWS * 8) // 2
    im = im.crop((0, cut, 160, cut + ROWS * 8))
    px = im.load()
    near = {}
    idx = []
    for y in range(ROWS * 8):
        row = []
        for x in range(160):
            c = px[x, y]
            if c not in near:
                near[c] = nearest_c64(c)
            row.append(near[c])
        idx.append(row)
    bmp, scr, col = bytearray(), bytearray(), bytearray()
    look = [[0] * 160 for _ in range(ROWS * 8)]
    for cy in range(ROWS):
        for cx in range(COLS):
            cnt = {}
            for y in range(8):
                for x in range(4):
                    c = idx[cy * 8 + y][cx * 4 + x]
                    cnt[c] = cnt.get(c, 0) + 1
            cnt.pop(0, None)
            top = sorted(cnt, key=lambda c: (-cnt[c], c))[:3]
            top += [0] * (3 - len(top))
            pal = [0] + top
            for y in range(8):
                b = 0
                for x in range(4):
                    c = idx[cy * 8 + y][cx * 4 + x]
                    k = min(range(4), key=lambda k: dist(
                        C64_PALETTE[pal[k]], C64_PALETTE[c]))
                    b = b << 2 | k
                    look[cy * 8 + y][cx * 4 + x] = pal[k]
                bmp.append(b)
            scr.append(top[0] << 4 | top[1])
            col.append(top[2])
    return bytes(bmp + scr + col), look


def pack(d):
    """pack (the module's doc): greedy, the longest copy"""
    out = bytearray()
    lit = bytearray()

    def flush():
        while lit:
            n = min(len(lit), 128)
            out.append(n - 1)
            out.extend(lit[:n])
            del lit[:n]

    i = 0
    while i < len(d):
        best_l, best_o = 0, 0
        for j in range(i - 1, max(-1, i - 2049), -1):
            if d[j] != d[i]:
                continue
            ln = 0
            while i + ln < len(d) and ln < 18 and d[j + ln] == d[i + ln]:
                ln += 1
            if ln > best_l:
                best_l, best_o = ln, i - j
                if ln == 18:
                    break
        if best_l >= 3:
            flush()
            o = best_o - 1
            out.append(0x80 | (best_l - 3) << 3 | o >> 8)
            out.append(o & 255)
            i += best_l
        else:
            lit.append(d[i])
            i += 1
    flush()
    return bytes(out)


def unpack(z, n):
    out = bytearray()
    i = 0
    while len(out) < n:
        b = z[i]
        i += 1
        if b < 0x80:
            out += z[i:i + b + 1]
            i += b + 1
        else:
            ln = ((b >> 3) & 15) + 3
            o = ((b & 7) << 8 | z[i]) + 1
            i += 1
            for _ in range(ln):
                out.append(out[-o])
    return bytes(out)


def preview(looks, path):
    w, h = 160 * 2, ROWS * 8
    cols = 3
    sheet = Image.new("RGB", (w * cols, h * ((len(looks) + cols - 1) // cols)))
    for k, look in enumerate(looks):
        im = Image.new("RGB", (w, h))
        p = im.load()
        for y in range(h):
            for x in range(160):
                p[2 * x, y] = p[2 * x + 1, y] = C64_PALETTE[look[y][x]]
        sheet.paste(im, ((k % cols) * w, (k // cols) * h))
    sheet.save(path)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    content, outdir, header = sys.argv[1:4]
    os.makedirs(outdir, exist_ok=True)
    pics = []
    smax = zmax = 0
    import mkvictory
    anims = mkvictory.write(content, outdir)
    amax = max(n for n, r in anims)
    rmax = max(r for n, r in anims)
    for name, path in PRES:
        s = script(content, path, pics)
        if name == "sf":
            s = victory_ops() + s
        smax = max(smax, len(s))
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(bytes([0, 0x60]) + s)      # (a load address)
        print("mkslides: %s: %d bytes" % (name, len(s)))
    looks = []
    total = 0
    for k, p in enumerate(pics):
        d, look = convert(p)
        z = pack(d)
        assert unpack(z, len(d)) == d
        looks.append(look)
        total += len(z)
        zmax = max(zmax, len(z))
        with open(os.path.join(outdir, "sl%02d" % k), "wb") as f:
            f.write(bytes([0, 0x60]) + z)
        print("mkslides: sl%02d %-16s %5d bytes" % (k, os.path.basename(p),
                                                   len(z)))
    print("mkslides: %d pictures, %d bytes" % (len(pics), total))
    with open(header, "w") as f:
        f.write("/* slides64.h - the presentations' sizes (tools/mkslides.py,"
                "\n * generated) */\n#ifndef SLIDES64_H\n#define SLIDES64_H\n"
                "#define SL_ROWS %d\n#define SL_SCRIPT_MAX %d\n"
                "#define SL_PACKED_MAX %d\n#define SL_PICTURES %d\n"
                "#define SL_ANIM_MAX %d\n#define SL_BIG %d\n"
                "#endif\n" % (ROWS, (smax + 255) & ~255, (zmax + 255) & ~255,
                              len(pics), amax, max(
                                  ((zmax + 255) & ~255) + ROWS * 400,
                                  amax + rmax)))
    if len(sys.argv) > 4:
        preview(looks, sys.argv[4])


if __name__ == "__main__":
    main()
