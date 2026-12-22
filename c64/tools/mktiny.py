#!/usr/bin/env python3
"""mktiny.py - UQM's tiny font (content/base/fonts/tiny.fon: one PNG a
glyph, 1-5 pixels wide, 8 high) as data/tiny64.h for the bitmap programs
(game/bitmap64.c bm_text): ASCII 32..126, each glyph its width and 8 rows
with the pixels in the high bits.  C64FULLUQMPORT.md section 5.1 (the 4x8
font).

Reads the PNGs itself (8-bit RGBA, no interlace): no Pillow needed.

usage: tools/mktiny.py UQM_CONTENT_DIR OUT.h
"""
import os
import struct
import sys
import zlib

FIRST, LAST = 32, 126


def read_png(path):
    """(width, height, rows of alpha values) of an 8-bit RGBA PNG"""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit("mktiny: %s is no PNG" % path)
    pos, idat = 8, b""
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
            if depth != 8 or ctype != 6 or inter:
                sys.exit("mktiny: %s: only 8-bit RGBA" % path)
        elif kind == b"IDAT":
            idat += body
        pos += n + 12
    raw = zlib.decompress(idat)
    bpp, stride = 4, w * 4
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 255
        rows.append([line[x * 4 + 3] for x in range(w)])
        prev = line
    return w, h, rows


def main():
    content, dst = sys.argv[1:]
    d = os.path.join(content, "fonts", "tiny.fon")
    glyphs = []
    for code in range(FIRST, LAST + 1):
        p = os.path.join(d, "%05x.png" % code)
        if not os.path.exists(p):
            glyphs.append((0, [0] * 8))
            continue
        w, h, rows = read_png(p)
        if h != 8 or w > 8:
            sys.exit("mktiny: %s is %dx%d" % (p, w, h))
        bits = []
        for r in rows:
            v = 0
            for x, a in enumerate(r):
                if a:
                    v |= 0x80 >> x
            bits.append(v)
        glyphs.append((w, bits))
    L = ["/* tiny64.h - UQM's tiny font (fonts/tiny.fon), made by",
         " * tools/mktiny.py: do not edit.  ASCII %d..%d: a glyph's width in"
         % (FIRST, LAST),
         " * pixels, then its 8 rows, the pixels in the high bits. */",
         "#ifndef TINY64_H", "#define TINY64_H", "",
         "#define TINY_FIRST %d" % FIRST, "#define TINY_LAST %d" % LAST,
         "#define TINY_HEIGHT 8", "#define TINY_SPACE 1    /* between glyphs */",
         "",
         "#ifdef TINY64_DATA",
         "/* (not static: bm_c64.s reads it too) */",
         "const unsigned char tiny64[%d][9] = {" % len(glyphs)]
    for i, (w, bits) in enumerate(glyphs):
        c = chr(FIRST + i)
        com = c if c not in "\\*/" else "0x%02x" % (FIRST + i)
        L.append("    { %d, %s },  /* %s */"
                 % (w, ", ".join("0x%02x" % b for b in bits), com))
    L += ["};", "#else",
          "extern const unsigned char tiny64[%d][9];" % len(glyphs),
          "#endif", "", "#endif", ""]
    open(dst, "w").write("\n".join(L))
    print("mktiny: %d glyphs" % len(glyphs))


main()
