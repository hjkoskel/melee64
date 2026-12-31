#!/bin/sh
# mkd64.sh - melee64.d64: the game, then per ship its sprites (S<nn>,
# data/ships/s<nn>.spr), digitized sounds (D<nn>, data/digi/d<nn>, and
# E<nn>, data/digi/e<nn>, for a race with more,
# tools/mkdigi.py) and race code (R<nn>A / R<nn>B, ovl/), see race64.h.  Needs VICE's c1541.
# usage: [MODE_PRGS="name=file ..."] [NO_PICS=1] tools/mkd64.sh [prg] [ovl dir] [d64]   (default melee64.prg ovl
# melee64.d64; make d64 gives the packed melee64p.prg; the race
# benchmark: melee64_rbench.prg ovl_rbench
# melee64_rbench.d64)
set -e
PRG=${1:-melee64.prg}
O=${2:-ovl}
D=${3:-melee64.d64}
c1541 -format "melee64,64" d64 $D -write $PRG melee64 >/dev/null
# the mode programs (C64FULLUQMPORT.md section 5): MODE_PRGS="name=file
# ..." (make d64), right after the boot file
for p in $MODE_PRGS; do
    c1541 $D -write "${p#*=}" "${p%%=*}" >/dev/null
done
# SuperMelee's ships only, 00..24 (MELEE_TYPES: the UQM64 disk's
# tools/mkd81.sh takes the flagship, 25, too)
TYPES=${MELEE_TYPES:-24}
melee () {
    n=$(basename "$1" | tr -dc 0-9)
    [ "$n" -le "$TYPES" ]
}
for f in data/ships/s*.spr; do
    melee "$f" || continue
    n=$(basename "$f" .spr)
    c1541 $D -write "$f" "$n" >/dev/null
done
for f in data/pics/p??; do         # loading-screen pictures (mkpic.py;
    [ -z "$NO_PICS" ] || break      # NO_PICS: a BATTLE without them)
    melee "$f" || continue
    c1541 $D -write "$f" "$(basename "$f")" >/dev/null
done
for f in data/digi/d?? data/digi/e??; do
    melee "$f" || continue
    c1541 $D -write "$f" "$(basename "$f")" >/dev/null
done
for f in $O/R??A $O/R??B; do
    melee "$f" || continue
    c1541 $D -write "$f" "$(basename "$f" | tr '[:upper:]' '[:lower:]')" >/dev/null
done
c1541 $D -list 2>/dev/null | grep "blocks free"
