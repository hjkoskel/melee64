#!/usr/bin/env python3
"""prginfo.py PRG MAP [TOP] - print a program's memory usage and fail if
it (code+data+BSS) would reach TOP: VIC bank 3 at $C000 (default), or
the resident block for a mode program ($B200, game/res64.h; UQM64's
$B180, RES_LOW)."""
import re
import sys

if sys.argv[1] == "--hi":
    # prginfo.py --hi FILE: a file the program loads itself to $E000
    # (hyper.cfg), which must end below the CPU vectors
    data = open(sys.argv[2], "rb").read()
    load = data[0] | (data[1] << 8)
    end = load + len(data) - 2
    print("%s: $%04X-$%04X %d bytes, %d free below $FFFA"
          % (sys.argv[2], load, end - 1, len(data) - 2, 0xFFFA - end))
    sys.exit(0 if end <= 0xFFFA else "ERROR: over the CPU vectors")

prg, mapf = sys.argv[1], sys.argv[2]
top = int(sys.argv[3].replace("$", "0x"), 0) if len(sys.argv) > 3 else 0xC000
what = "VIC bank 3" if top == 0xC000 else "the resident block"
data = open(prg, "rb").read()
load = data[0] | (data[1] << 8)
end = load + len(data) - 2
text = open(mapf).read()
segs = {}
for m in re.finditer(r"^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})",
                     text, re.M):
    segs[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
bss = segs.get("BSS", (end, end))
print(prg + ": load $%04X, file end $%04X (%d bytes)" % (load, end, len(data) - 2))
for k in ("CODE", "RODATA", "DATA", "BSS"):
    if k in segs:
        a, b = segs[k]
        print("  %-7s $%04X-$%04X %6d bytes" % (k, a, b, b - a + 1))
free = top - (max(bss[1] + 1, end))    # (prg.cfg MUSCODE: after the BSS?)
print("  free RAM up to $%04X (%s): %d bytes" % (top, what, free))
print("  C stack $0700-$07FF (game/stack_c64.s)")
if "MUSCODE" in segs:
    a, b = segs["MUSCODE"]
    print("  MUSCODE %6d bytes (its RAM $%04X-$%04X; loaded over the BSS)"
          % (b - a + 1, a, b))
if "LOWBSS" in segs:
    a, b = segs["LOWBSS"]
    print("  LOWBSS  $%04X-$%04X %6d bytes, %d free" % (a, b, b - a + 1, 0x0700 - (b + 1)))
if "HIBSS" in segs:
    a, b = segs["HIBSS"]
    print("  HIBSS   $%04X-$%04X %6d bytes (RAM under the KERNAL), %d free"
          % (a, b, b - a + 1, 0xFFFA - (b + 1)))
if free < 0:
    sys.exit("ERROR: program overlaps %s ($%04X)" % (what, top))
