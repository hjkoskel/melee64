#!/usr/bin/env python3
"""gevpack.py - pack the rare game events' file (tools/mkgev.sh) for its
slot (game/gev_c64.s): tools/lzb.py's format, loaded so that it ends at
the slot's end: the packed stream, then its start (a word), which
gev_unpack reads to unpack it in place to the slot's start.  lzb.py's
decode checks the result and that the writing never overtakes the
reading.

usage: gevpack.py FILE SLOT SIZE  (FILE rewritten; SLOT, SIZE as numbers)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzb                           # noqa: E402


def main():
    path, slot, size = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3], 0)
    raw = open(path, "rb").read()
    if raw[0] | raw[1] << 8 != slot:
        sys.exit("gevpack: %s does not load at $%04X" % (path, slot))
    data = raw[2:]
    packed = lzb.pack(data)
    start = slot + size - 2 - len(packed)
    if start < slot:
        sys.exit("gevpack: packed, %d bytes: over the slot" % len(packed))
    try:
        ok = lzb.decode(packed, start, slot) == [(slot, data)]
    except ValueError as e:
        sys.exit("gevpack: %s" % e)
    if not ok:
        sys.exit("gevpack: the packed data does not decode to the file")
    la = start
    open(path, "wb").write(bytes([la & 255, la >> 8]) + packed
                           + bytes([la & 255, la >> 8]))
    print("gevpack: %s %d bytes (%d blocks) -> %d (%d blocks), loads at "
          "$%04X-$%04X" % (os.path.basename(path), len(raw),
                           -(-len(raw) // 254), len(packed) + 4,
                           -(-(len(packed) + 4) // 254), la,
                           slot + size - 1))


if __name__ == "__main__":
    main()
