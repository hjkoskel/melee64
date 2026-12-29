#!/usr/bin/env python3
"""mksbpic.py - a picture for COMM's starbase overlay (C64FULLUQMPORT.md
section 7.10; game/sbovl64.c pic_load): the starbase's (UQM's
ui/starbase-000.png, "sbpic"), the shipyard's ("ydpic"), the outfit's
("ofpic"), as 40 x N multicolour cells (tools/mkportrait -cols 40:
data/portraits/*.raw, in git, made by make portraits), its rows 0 ..
ROWS-1 only (the overlay clears the rest: its text), as three streams in tools/pack.py's format, each unpacked
by COMM's comm_unpack: the colour RAM's to $D800, the colours' to the
screen ($C000), the bitmap's to $E000.  The file loads to end at END
($FF40, COMM_TLOAD_END: COMM's variables after it), the bitmap's stream
last, unpacked in place (pack.py's model checks that the writing never
overtakes the reading); then its trailer: the three streams' addresses
(words) and the background, the last byte.

usage: mksbpic.py [--rows N] [--under R0 R1 C0 C1] RAW OUT

--rows: the rows kept (22); --under: those rows' cells C0..C1 zeroed
(the starbase's buttons go over them: they pack to little).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack as pk                    # noqa: E402

COLS = 40
END = 0xFF40
BITMAP, SCREEN, COLOUR = 0xE000, 0xC000, 0xD800


def stream(data, dst, at):
    """data packed; at: its address in the file, checked unpacked in
    place to dst (and to itself)"""
    f = pk.encode(data, pk.parse(data))
    pk.OUT_START = dst
    try:
        segs = pk.decode(f, at)
    except ValueError as e:
        sys.exit("mksbpic: $%04X: %s" % (dst, e))
    if segs != [(dst, data)]:
        sys.exit("mksbpic: $%04X: does not unpack to itself" % dst)
    return f


def main():
    args = sys.argv[1:]
    rows, under = 22, None
    if "--rows" in args:
        i = args.index("--rows")
        rows = int(args[i + 1])
        del args[i:i + 2]
    if "--under" in args:
        i = args.index("--under")
        under = [int(a) for a in args[i + 1:i + 5]]
        del args[i:i + 5]
    if len(args) != 2:
        sys.exit(__doc__)
    raw = open(args[0], "rb").read()
    if len(raw) % 10 != 1 or (len(raw) - 1) // 10 % COLS or \
            (len(raw) - 1) // 10 // COLS < rows:
        sys.exit("mksbpic: %s: %d bytes: not 40 x %d cells or more"
                 % (args[0], len(raw), rows))
    n = (len(raw) - 1) // 10
    raw = bytearray(raw)
    for r in range(under[0], under[1] + 1) if under else ():
        for c in range(under[2], under[3] + 1):
            i = r * COLS + c
            raw[i * 8:i * 8 + 8] = bytes(8)
            raw[n * 8 + i] = raw[n * 9 + i] = 0
    raw = bytes(raw)
    k = COLS * rows
    bitmap = raw[:k * 8]
    screen = raw[n * 8:n * 8 + k]
    colour = raw[n * 9:n * 9 + k]
    bg = raw[n * 10]
    # the streams' sizes first (their places depend on them all)
    sizes = [len(pk.encode(d, pk.parse(d))) for d in (colour, screen,
                                                     bitmap)]
    la = END - 7 - sum(sizes)
    at, parts = la, []
    for d, dst, size in zip((colour, screen, bitmap),
                            (COLOUR, SCREEN, BITMAP), sizes):
        parts.append((at, stream(d, dst, at)))
        at += size
    trailer = b"".join(bytes([a & 255, a >> 8]) for a, _ in parts) \
        + bytes([bg])
    body = b"".join(f for _, f in parts) + trailer
    if la < BITMAP or la + len(body) != END:
        sys.exit("mksbpic: the file does not fit below $%04X" % END)
    open(args[1], "wb").write(bytes([la & 255, la >> 8]) + body)
    print("mksbpic: %s: %d bytes (%d blocks), loads at $%04X-$%04X "
          "(colour RAM %d, colours %d, bitmap %d packed)"
          % (os.path.basename(args[1]), len(body) + 2,
             -(-(len(body) + 2) // 254), la, END - 1, *sizes))


if __name__ == "__main__":
    main()
