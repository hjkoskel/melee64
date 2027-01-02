#!/usr/bin/env python3
"""mkreloc.py - UQM64's campaign BATTLE (battlec, UQM_CAMP) keeps one
race code file a race, R<nn>A (linked for code slot 0, $E000), and
relocates it itself when it goes into slot 1 ($EBC0): the game disk
holds no R<nn>B (27 files, 178 blocks).  The relocation rides in front
of the race's packed sprites, after its captains' names: <dir>/S<nn> is

    the load address (2 bytes, as the sprites' file's: unused)
    the names' count N (0: the flagship's, the Sa-Matra's)
    the names, 8 bytes each (ASCII, upper case, padded with spaces):
        UQM's race_strings from NAME_OFFSET (build.h) on, the last
        ones beyond NUM_CAPTAINS_NAMES the special captains (Fwiffo;
        Tanaka, Katana); game/camp64.c camp_captain shows them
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

usage: mkreloc.py OVLDIR SHIPDIR UQMSHIPS [MAX]
  (UQMSHIPS: UQM's content/base/ships; MAX: the largest S<nn> file's
  contents allowed, default 1536: the sounds' buffer of a slot,
  game/render64.c DIGI_BUF)
"""
import os
import sys

DELTA = 0x0BC0          # race64.h RACE_SLOT1 - RACE_SLOT0

# the battle's ship types (game/ships64.h, text64.c r64_short_names):
# their UQM folders (None: no captains)
RACES = ["human", "spathi", "arilou", "yehat", "shofixti", "ilwrath",
         "mycon", "urquan", "androsynth", "chenjesu", "chmmr", "druuge",
         "kohrah", "melnorme", "mmrnmhrm", "orz", "pkunk", "slylandro",
         "supox", "syreen", "thraddash", "umgah", "utwig", "vux",
         "zoqfotpik", None, None]
NAME_OFFSET = 5         # build.h
CAPT_MAX = 18           # game/camp64.h
CAPT_LEN = 8            # the battle status's width (render64.c HUD_COL)


def names (uqm, n):
    """the race's captains, as the S<nn> file holds them"""
    if RACES[n] is None:
        return b"\x00"
    d = os.path.join (uqm, RACES[n])
    txt = [f for f in os.listdir (d) if f.endswith (".txt")]
    if len (txt) != 1:
        raise ValueError ("%s: not one .txt" % d)
    strs = []
    for line in open (os.path.join (d, txt[0]), encoding="latin-1"):
        line = line.rstrip ("\r\n")
        if line.startswith ("#("):
            strs.append ("")
        elif strs and not strs[-1]:
            strs[-1] = line
    caps = strs[NAME_OFFSET:]
    if not 16 <= len (caps) <= CAPT_MAX:
        raise ValueError ("%s: %d captains" % (d, len (caps)))
    out = bytearray ([len (caps)])
    for c in caps:
        if len (c) > CAPT_LEN and c[0] == c[-1] == "*":
            c = c[1:-1]             # (the Orz's *Frumple*: no room)
        c = c[:CAPT_LEN].upper ()
        if any (not 32 <= ord (ch) < 96 for ch in c):
            raise ValueError ("%s: %r, not in the font" % (d, c))
        out += c.ljust (CAPT_LEN).encode ("ascii")
    return bytes (out)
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
    o, s, u = sys.argv[1], sys.argv[2], sys.argv[3]
    mx = int (sys.argv[4]) if len (sys.argv) > 4 else 1536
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
        f = spr[:2] + names (u, n) + t + spr[2:]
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
