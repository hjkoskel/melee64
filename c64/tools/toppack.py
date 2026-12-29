#!/usr/bin/env python3
"""toppack.py - pack one of LANDER's own files (lndtopo, lndsp1, lndspr)
for its unpacker (game/topunp_c64.s top_unpack): tools/lzb.py's format,
loaded so that it ends at END ($FE00, the unpacker's start): the packed
stream, then its start and the file's own load address (words), which
top_unpack unpacks it to, in place.  lzb.py's decode checks the result
and that the writing never overtakes the reading.

usage: toppack.py IN.prg OUT
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzb                           # noqa: E402

END = 0xFE00                        # (topunp_c64.s TOP_END)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    raw = open(sys.argv[1], "rb").read()
    dst, data = raw[0] | raw[1] << 8, raw[2:]
    if dst + len(data) > END:
        sys.exit("toppack: %s ends past $%04X" % (sys.argv[1], END))
    packed = lzb.pack(data)
    start = END - 4 - len(packed)
    try:
        ok = lzb.decode(packed, start, dst) == [(dst, data)]
    except ValueError as e:
        sys.exit("toppack: %s: %s" % (sys.argv[1], e))
    if not ok:
        sys.exit("toppack: the packed data does not decode to the file")
    open(sys.argv[2], "wb").write(
        bytes([start & 255, start >> 8]) + packed
        + bytes([start & 255, start >> 8, dst & 255, dst >> 8]))
    print("toppack: %s %d bytes (%d blocks) -> %d (%d blocks), loads at "
          "$%04X-$%04X, for $%04X" % (os.path.basename(sys.argv[1]),
                                     len(raw), -(-len(raw) // 254),
                                     len(packed) + 6,
                                     -(-(len(packed) + 6) // 254), start,
                                     END - 1, dst))


if __name__ == "__main__":
    main()
