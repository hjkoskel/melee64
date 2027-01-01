#!/usr/bin/env python3
"""omain.py - orbtopo's variables (orbovl.cfg TOPOHI) and its sorted
faults (game/topo_c64.s hsort) lie in ORBIT's main RAM, from ORB_TOPOHI
(game/orbsph64.h) to the resident block: free while orbtopo runs, if the
ORBIT program's BSS ends below ORB_TOPOHI.  Checked for each ORBIT build the overlay is linked
against.

usage: omain.py PROGRAM.map
"""
import re
import sys


def main():
    prg = sys.argv[1]
    h = open("game/orbsph64.h").read()
    flt = int(re.search(r"#define ORB_TOPOHI\s+0x([0-9A-Fa-f]+)u",
                        h).group(1), 16)
    t = open(prg).read().split("Segment list:")[1]
    m = re.search(r"^BSS\s+([0-9A-F]{6})\s+([0-9A-F]{6})", t, re.M)
    if not m:
        sys.exit("omain: no BSS in " + prg)
    end = int(m.group(2), 16)
    if end >= flt:
        sys.exit("omain: %s's BSS ends at $%04X, orbtopo's variables "
                 "start at $%04X (orbsph64.h ORB_TOPOHI)" % (prg, end, flt))
    print("omain: %s's BSS ends at $%04X, below ORB_TOPOHI $%04X"
          % (prg, end, flt))


if __name__ == "__main__":
    main()
