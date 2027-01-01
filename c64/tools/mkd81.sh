#!/bin/sh
# mkd81.sh - a UQM64 disk: a D81 image (the full game's format,
# C64FULLUQMPORT.md section 4), the boot first as "uqm64", then the mode
# programs.  Needs VICE's c1541.
# usage: tools/mkd81.sh OUT.d81 BOOT name=file ...
set -e
D=$1
B=$2
shift 2
c1541 -format "uqm64,u6" d81 "$D" -write "$B" uqm64 >/dev/null
for p in "$@"; do
    c1541 "$D" -write "${p#*=}" "${p%%=*}" >/dev/null
done
# BATTLE_OVL=dir: the BATTLE program's files (as tools/mkd64.sh writes
# them, all the ships: the flagship's too; not the loading screen's
# pictures, data/pics: UQM64's battles have none), its race code overlays
# and the campaign overlay from dir: the sprites with slot 1's relocation
# in front (dir/S<nn>, tools/mkreloc.py), so only slot 0's code, R<nn>A
# (battlec relocates it for slot 1: game/reloc_c64.s)
if [ -n "$BATTLE_OVL" ]; then
    for f in "$BATTLE_OVL"/S??; do
        c1541 "$D" -write "$f" \
            "$(basename "$f" | tr '[:upper:]' '[:lower:]')" >/dev/null
    done
    for f in data/digi/d?? data/digi/e??; do
        c1541 "$D" -write "$f" "$(basename "$f")" >/dev/null
    done
    for f in "$BATTLE_OVL"/R??A; do
        c1541 "$D" -write "$f" \
            "$(basename "$f" | tr '[:upper:]' '[:lower:]')" >/dev/null
    done
    c1541 "$D" -write "$BATTLE_OVL/CAMP" camp >/dev/null
fi
c1541 "$D" -list 2>/dev/null | tail -1
# the 1581 loader's directory cache keys files by name hashes: distinct
# on this disk (else: make hseed)
python3 tools/chkhash.py "$D" >/dev/null || python3 tools/chkhash.py "$D"
