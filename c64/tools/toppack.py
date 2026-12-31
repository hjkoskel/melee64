#!/usr/bin/env python3
"""toppack.py - pack one of LANDER's own files (lndtopo, lndspr) for its
unpacker (game/topunp_c64.s top_unpack): tools/lzb.py's format, loaded
so that it ends at END ($FE00, the unpacker's start): the packed
stream, then its start and the file's own load address (words), which
top_unpack unpacks it to, in place.  lzb.py's decode checks the result
and that the writing never overtakes the reading.

More than one IN.prg: each after the first a segment of the stream,
unpacked to its own load address (a page's start): lndspr's two parts,
for $D000 (under the I/O: LANDER unpacks it with the RAM in) and $E000,
in one file (a disk block less than two, and one load).

--stub UNP.bin (ORBIT's overlays orbtopo, orbsph: ORBIT has no room for
the unpacker of its own): the unpacker itself (game/topunp_c64.s linked
for END, orbunp.cfg) after the two words, in the file, which then ends
past END: ORBIT calls it at END (game/orbsph64.h ORB_UNP) once the file
is in.

usage: toppack.py [--stub UNP.bin] IN.prg [IN2.prg ...] OUT
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzb                           # noqa: E402

END = 0xFE00                        # (topunp_c64.s TOP_END)


def main():
    args = sys.argv[1:]
    stub = b""
    if len(args) >= 4 and args[0] == "--stub":
        stub = open(args[1], "rb").read()
        args = args[2:]
        if END + len(stub) > 0xFFFA:
            sys.exit("toppack: the unpacker reaches the vectors")
    if len(args) < 2:
        sys.exit(__doc__)
    ins, out = args[:-1], args[-1]
    parts = []
    for n, f in enumerate(ins):
        raw = open(f, "rb").read()
        a, d = raw[0] | raw[1] << 8, raw[2:]
        if a + len(d) > END:
            sys.exit("toppack: %s ends past $%04X" % (f, END))
        if n and a & 255:
            sys.exit("toppack: %s: a segment starts at a page" % f)
        parts.append((a, d))
    packed = b"".join(
        lzb.pack(d, parts[n + 1][0] >> 8 if n + 1 < len(parts) else None)
        for n, (a, d) in enumerate(parts))
    dst = parts[0][0]
    raw_len = sum(len(d) + 2 for a, d in parts)
    start = END - 4 - len(packed)
    try:
        ok = lzb.decode(packed, start, dst) == parts
    except ValueError as e:
        sys.exit("toppack: %s: %s" % (ins[0], e))
    if not ok:
        sys.exit("toppack: the packed data does not decode to the file")
    open(out, "wb").write(
        bytes([start & 255, start >> 8]) + packed
        + bytes([start & 255, start >> 8, dst & 255, dst >> 8]) + stub)
    size = len(packed) + 6 + len(stub)
    print("toppack: %s %d bytes (%d blocks) -> %d (%d blocks), loads at "
          "$%04X-$%04X, for $%04X" % (" + ".join(os.path.basename(f) for f in ins),
                                     raw_len, -(-raw_len // 254),
                                     size, -(-size // 254), start,
                                     END + len(stub) - 1, dst))


if __name__ == "__main__":
    main()
