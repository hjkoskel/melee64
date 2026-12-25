#!/usr/bin/env python3
"""chkhash.py - the 1581 fast loader's directory cache keys files by a
16-bit hash of their names (game/drive.s: CRC-16, polynomial $1021, over
the 16 $A0-padded name bytes, from the seed in game/hseed.inc): on one
disk, no two names may share a hash, or the cache would give one file
for the other.  Checks D81s (each's directory, from c1541, and the names
the game writes later: the saved games, game/save64.h).  Exit status 1
on a clash.

--pick: instead, the first seed from the current one on with no clash
on any of the D81s, written to game/hseed.inc.

usage: chkhash.py [--pick] D81...
"""
import os
import subprocess
import sys

SAVES = ["uqmsave.%d" % n for n in range(6)] + ["uqmsaves"]


SEED_INC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                        "game", "hseed.inc")


def seed_now():
    for ln in open(SEED_INC):
        if ln.startswith("HSEED"):
            return int(ln.split("=")[1].split(";")[0].strip().replace("$", "0x"), 0)
    sys.exit("chkhash: no HSEED in " + SEED_INC)


def name_hash(name, seed):
    """game/drive.s: CRC-16 ($1021) of the 16 bytes ($A0-padded)"""
    b = name.upper().encode("latin-1")[:16]
    b += b"\xa0" * (16 - len(b))
    v = seed
    for c in b:
        v ^= c << 8
        for _ in range(8):
            v = ((v << 1) ^ 0x1021) if v & 0x8000 else v << 1
            v &= 0xFFFF
    return v


def names(d81):
    out = subprocess.run(["c1541", "-attach", d81, "-list"],
                         capture_output=True, text=True).stdout
    found = []
    for ln in out.splitlines()[1:]:
        p = ln.split('"')
        if len(p) >= 3 and p[0].strip().isdigit():
            found.append(p[1])
    return found


def clashes(disk_names, seed):
    out = []
    for d81, ns in disk_names:
        seen = {}
        for n in ns:
            h = name_hash(n, seed)
            if h in seen:
                out.append((d81, seen[h], n, h))
            seen[h] = n
    return out


def main():
    args = sys.argv[1:]
    pick = "--pick" in args
    if pick:
        args.remove("--pick")
    disk_names = [(d, sorted(set(names(d) + SAVES))) for d in args]
    seed = seed_now()
    if pick:
        while clashes(disk_names, seed):
            seed = (seed + 1) & 0xFFFF
        open(SEED_INC, "w").write(
            "; the 1581 directory cache's name hash seed (game/drive.s),\n"
            "; chosen by tools/chkhash.py --pick: no two names on a disk\n"
            "; share a hash\n"
            "HSEED = $%04X\n" % seed)
        print("chkhash: seed $%04X" % seed)
    bad = clashes(disk_names, seed)
    for d81, a, b, h in bad:
        print("chkhash: %s: \"%s\" and \"%s\" share the hash $%04X (make "
              "hseed)" % (d81, a, b, h))
    if not bad:
        for d81, ns in disk_names:
            print("chkhash: %s: %d names, distinct hashes (seed $%04X)"
                  % (d81, len(ns), seed))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
