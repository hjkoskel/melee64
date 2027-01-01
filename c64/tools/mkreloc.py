#!/usr/bin/env python3
"""mkreloc.py - UQM64's campaign BATTLE (battlec, UQM_CAMP) keeps one
race code file a race, R<nn>A (linked for code slot 0, $E000), and
relocates it itself when it goes into slot 1 ($EBC0): the game disk
holds no R<nn>B (27 files, 178 blocks).  The relocation rides in front
of the race's packed sprites: <dir>/S<nn> is

    the load address (2 bytes, as the sprites' file's: unused)
    the relocation table, ended by $FF
    the packed sprites (data/ships/s<nn>.spr after its load address)

game/render64.c (r64_load_ship) loads it into the slot's sounds' buffer
(g_digi; their file comes last), unpacks the sprites from after the $FF
and, for slot 1, game/reloc_c64.s (r64_reloc) applies the table to the
code.  The table: a byte an entry, type << 6 | gap, the gap the bytes
passed over since the last entry's end:

    type 0  the byte + $C0          (an address's low byte alone)
    type 1  the byte + $0B          (its high byte alone, no carry)
    type 2  the byte + $0C          (its high byte alone, a carry)
    type 3  the word + $0BC0        (a whole address)
    $3F     63 bytes passed, nothing changed (a gap of 63 never ends
            in an entry otherwise)
    $FF     the end

Every byte in which R<nn>B differs from R<nn>A must be one of these
(ld65 links the same objects at both slots), and the table applied to
A must give B exactly: checked here.

usage: mkreloc.py OVLDIR SHIPDIR [MAX]
  (MAX: the largest S<nn> file's contents allowed, default 1536: the
  sounds' buffer of a slot, game/render64.c DIGI_BUF)
"""
import os
import sys

DELTA = 0x0BC0          # race64.h RACE_SLOT1 - RACE_SLOT0
TYPES = {0xC0: 0, 0x0B: 1, 0x0C: 2}


def table (a, b):
    if len (a) != len (b):
        raise ValueError ("A and B differ in length")
    d = [(i, (b[i] - a[i]) & 0xFF) for i in range (len (a)) if a[i] != b[i]]
    out = []
    prev = 0
    k = 0
    while k < len (d):
        i, t = d[k]
        if t not in TYPES:
            raise ValueError ("byte %d: B - A = $%02X, no relocation" % (i, t))
        if (t == 0xC0 and k + 1 < len (d) and d[k + 1][0] == i + 1
                and d[k + 1][1] in (0x0B, 0x0C)
                and ((a[i + 1] << 8 | a[i]) + DELTA) & 0xFFFF
                == b[i + 1] << 8 | b[i]):
            ty, step = 3, 2
        else:
            ty, step = TYPES[t], 1
        gap = i - prev
        while gap >= 63:
            out.append (0x3F)
            gap -= 63
        out.append (ty << 6 | gap)
        prev = i + step
        k += step
    out.append (0xFF)
    return bytes (out)


def apply (t, a):
    """as game/reloc_c64.s"""
    c = bytearray (a)
    p = 0
    for e in t:
        if e == 0xFF:
            break
        p += e & 0x3F
        if e == 0x3F:
            continue
        ty = e >> 6
        if ty == 0:
            c[p] = (c[p] + 0xC0) & 0xFF
        elif ty in (1, 2):
            c[p] = (c[p] + 0x0A + ty) & 0xFF
        else:
            w = (c[p] | c[p + 1] << 8) + DELTA
            c[p], c[p + 1] = w & 0xFF, w >> 8 & 0xFF
            p += 1
        p += 1
    return bytes (c)


def main ():
    o, s = sys.argv[1], sys.argv[2]
    mx = int (sys.argv[3]) if len (sys.argv) > 3 else 1536
    n = 0
    tt = 0
    while os.path.exists (os.path.join (o, "R%02dA" % n)):
        a = open (os.path.join (o, "R%02dA" % n), "rb").read ()
        b = open (os.path.join (o, "R%02dB" % n), "rb").read ()
        if a[:2] != b"\x00\xE0" or b[:2] != b"\xC0\xEB":
            raise ValueError ("R%02d: not linked for $E000 and $EBC0" % n)
        t = table (a[2:], b[2:])
        if apply (t, a[2:]) != b[2:]:
            raise ValueError ("R%02d: the table does not give B" % n)
        spr = open (os.path.join (s, "s%02d.spr" % n), "rb").read ()
        f = spr[:2] + t + spr[2:]
        if len (f) - 2 > mx:
            raise ValueError ("S%02d: %d bytes, the buffer %d"
                              % (n, len (f) - 2, mx))
        open (os.path.join (o, "S%02d" % n), "wb").write (f)
        tt += len (t)
        n += 1
    if n == 0:
        raise ValueError ("no R00A in " + o)
    print ("mkreloc: %d races, tables %d bytes" % (n, tt))


if __name__ == "__main__":
    try:
        main ()
    except (ValueError, OSError) as e:
        sys.stderr.write ("mkreloc: %s\n" % e)
        sys.exit (1)
