#!/usr/bin/env python3
"""mkydicon.py - the shipyard's icons file "ydicon" (game/sbovl64.c
yard_icons; tools/mkyardicons.py made the icons): each icon's 160 bytes
(bitmap 128, colours 16, colour RAM 16) packed alone (tools/pack.py's
format) in a slot of SLOT bytes, the slots one after another, for the
RAM under the I/O at $D000 (COMM's text banks' buffer, free in the
starbase); that whole packed again as one stream.  The file loads so
that it ends at END ($FF40, COMM_TLOAD_END; before the picture comes
there), its last word the stream's start: comm_unpack_io puts the slots
at $D000, and an icon is unpacked from its slot when it is drawn.

With --plain (the outfit's pieces, the file odicon: tools/mkoutfit.py)
the input is put at $D000 as it is, packed as one stream; the overlay
copies a piece's bytes from there when it draws it.

usage: mkydicon.py [--plain] ICONS OUT
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack as pk                    # noqa: E402

N, RAW = 24, 161                    # (mkyardicons.py)
SLOT = 168                          # (sbovl64.c ICON_SLOT)
IO_AT, END = 0xD000, 0xFF40


def main():
    plain = "--plain" in sys.argv
    if plain:
        sys.argv.remove("--plain")
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    raw = open(sys.argv[1], "rb").read()
    if plain:
        slots = raw
    elif len(raw) != N * RAW:
        sys.exit("mkydicon: %s: %d bytes, not %d" % (sys.argv[1], len(raw),
                                                      N * RAW))
    else:
        slots = b""
    for i in range(0 if plain else N):
        d = raw[i * RAW:i * RAW + 160]
        f = pk.encode(d, pk.parse(d))
        if len(f) > SLOT:
            sys.exit("mkydicon: icon %d: %d bytes packed, over %d"
                     % (i, len(f), SLOT))
        pk.OUT_START = 0x0400
        if pk.decode(f, 0x8000) != [(0x0400, d)]:
            sys.exit("mkydicon: icon %d does not unpack to itself" % i)
        slots += f + bytes(SLOT - len(f))
    if IO_AT + len(slots) > 0xE000:
        sys.exit("mkydicon: over the RAM under the I/O")
    whole = pk.encode(slots, pk.parse(slots))
    start = END - 2 - len(whole)
    pk.OUT_START = IO_AT
    if pk.decode(whole, start) != [(IO_AT, slots)]:
        sys.exit("mkydicon: the file does not unpack to the slots")
    out = bytes([start & 255, start >> 8]) + whole + bytes([start & 255,
                                                            start >> 8])
    open(sys.argv[2], "wb").write(out)
    print("mkydicon: %s: %d bytes (%d blocks), loads at $%04X-$%04X; the "
          "slots %d bytes at $%04X" % (os.path.basename(sys.argv[2]),
                                       len(out), -(-len(out) // 254), start,
                                       END - 1, len(slots), IO_AT))


if __name__ == "__main__":
    main()
