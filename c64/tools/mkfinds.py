#!/usr/bin/env python3
"""mkfinds.py - the lander's symbols for the special finds (data/finds64.txt)
to data/finds64.h: each symbol's 16 rows of 8 pixels, a byte a row (bit
7 the left pixel), centred up and down in the 16 rows.  (Their colour is
the world's: game/lnddraw64.c ld_begin.)

usage: tools/mkfinds.py data/finds64.txt data/finds64.h
"""
import sys


def read(path):
    """[(name, [16 row bytes])], the rows centred up and down"""
    out = []
    name = None
    rows = []
    for line in open(path):
        line = line.strip()
        if not line or line == "#" or line.startswith("# "):
            if name and len(rows) == 16:
                out.append((name, centre(rows)))
                name = None
            continue
        if name is None:
            name, rows = line, []
            continue
        if len(line) != 8 or set(line) - set(".#"):
            sys.exit("mkfinds: %s: a row not 8 of '.#': %r" % (name, line))
        rows.append(int(line.replace("#", "1").replace(".", "0"), 2))
        if len(rows) > 16:
            sys.exit("mkfinds: %s: more than 16 rows" % name)
    if name:
        if len(rows) != 16:
            sys.exit("mkfinds: %s: %d rows, not 16" % (name, len(rows)))
        out.append((name, centre(rows)))
    return out


def centre(rows):
    used = [i for i, r in enumerate(rows) if r]
    if not used:
        return rows
    top, bot = used[0], used[-1]
    h = bot - top + 1
    at = (16 - h) // 2
    return [0] * at + rows[top:bot + 1] + [0] * (16 - at - h)


def main():
    finds = read(sys.argv[1])
    out = ["/* finds64.h - the lander's symbols for the special finds, made by",
           " * tools/mkfinds.py from data/finds64.txt: do not edit. */",
           "#ifndef FINDS64_H", "#define FINDS64_H", ""]
    for i, (name, rows) in enumerate(finds):
        out.append("#define LND_FIND_%-14s %2d" % (name.upper(), i))
    out.append("#define LND_FINDS %d" % len(finds))
    out += ["", "#ifdef FINDS64_DATA",
            "/* each symbol's rows: 8 pixels a byte, bit 7 the left one */",
            "static const ph_u8 find_rows[LND_FINDS][16] = {"]
    for name, rows in finds:
        out.append("    { %s },  /* %s */" % (", ".join("0x%02X" % r
                                                      for r in rows), name))
    out += ["};", "#endif", "", "#endif", ""]
    open(sys.argv[2], "w").write("\n".join(out))


if __name__ == "__main__":
    main()
