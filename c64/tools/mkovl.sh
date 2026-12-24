#!/bin/sh
# mkovl.sh - build the race code overlays (race64.h): each race in
# game/races/ linked for code slot 0 ($E000, ovl/R<nn>A) and slot 1
# ($EBC0, ovl/R<nn>B) against the main program's exports (melee64.lbl).
# Ship type nn = position in RACES (ships64.c order).
# usage: tools/mkovl.sh [labels] [outdir]   (default melee64.lbl ovl;
# the race benchmark links against melee64_rbench.lbl into ovl_rbench)
set -e
LBL=${1:-melee64.lbl}
O=${2:-ovl}
RACES="earthling spathi arilou yehat shofixti ilwrath mycon urquan
       androsynth chenjesu chmmr druuge kohrah melnorme mmrnmhrm orz pkunk
       slylandro supox syreen thraddash umgah utwig vux zoqfotpik flagship
       samatra"
mkdir -p $O
# ld65, failing on a warning: '"jmp (abs)" across page border' is a
# crash (the 6502's JMP ($xxFF) bug), and each slot links differently
link () {
    out=$(ld65 "$@" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
    if [ -n "$out" ]; then
        printf '%s\n' "$out" >&2
        echo "mkovl: linker warning: failing" >&2
        exit 1
    fi
}
${PYTHON:-python3} tools/mksyms.py $LBL $O/syms.s
ca65 -t c64 -o $O/syms.o $O/syms.s
ca65 -t c64 -o $O/hdr.o game/ovlhdr_c64.s
ca65 -t c64 -g -o $O/laser.o game/races/laser_c64.s
# UQM64's BATTLE (battlec, UQM_CAMP: battle64.h's B64_CAMPAIGN parts):
# its labels have the campaign's pick
CAMP=; grep -q '_camp_pick$' $LBL && CAMP=-DUQM_CAMP
n=0
for r in $RACES; do
    nn=$(printf %02d $n)
    CL=-Cl; [ $r = mmrnmhrm ] || [ $r = samatra ] && CL=; [ -n "$NOCL" ] && CL=
    cc65 -t c64 -Ors $CL -g -I. $CAMP --code-name RCODE --rodata-name RRODATA \
        --data-name RDATA --bss-name RBSS -o $O/$r.s game/races/$r.c
    ca65 -t c64 -g -o $O/$r.o $O/$r.s
    # the straight laser (races/laser_c64.s) for the races that fire it
    X=
    case $r in chmmr|mmrnmhrm|vux) X=$O/laser.o ;; esac
    # a race's own assembler (races/<race>_c64.s)
    if [ -f game/races/${r}_c64.s ]; then
        ca65 -t c64 -g -o $O/${r}_c64.o game/races/${r}_c64.s
        X="$X $O/${r}_c64.o"
    fi
    link -C ovl.cfg -D __SLOT__=0xE000 -m $O/$r.map -Ln $O/$r.lbl -o $O/R${nn}A \
        $O/hdr.o $O/$r.o $X $O/syms.o c64.lib
    link -C ovl.cfg -D __SLOT__=0xEBC0 -Ln $O/${r}_b.lbl -o $O/R${nn}B \
        $O/hdr.o $O/$r.o $X $O/syms.o c64.lib
    # a second form's sprites (RALT) end the slot: the file must too
    if grep -q '^RALT ' $O/$r.map \
            && [ $(wc -c < $O/R${nn}A) -ne $((0xBC0 + 2)) ]; then
        echo "mkovl: $r: RALT is not at the end of the file" >&2
        exit 1
    fi
    printf '%-11s R%sA/B %5d of %d bytes\n' $r $nn \
        $(($(wc -c < $O/R${nn}A) - 2)) $((0xBC0))
    n=$((n + 1))
done
# the campaign battle's set-up and end (game/campovl64.c, camp64.h):
# slot 0, the file "camp" (UQM64's disk; only a program with camp64.c,
# its labels, links it)
if [ -n "$CAMP" ]; then
    cc65 -t c64 -Ors -Cl -g -I. -DPRG_BATTLE $CAMP --code-name RCODE \
        --rodata-name RRODATA --data-name RDATA --bss-name RBSS \
        -o $O/campovl64.s game/campovl64.c
    ca65 -t c64 -g -o $O/campovl64.o $O/campovl64.s
    link -C ovl.cfg -D __SLOT__=0xE000 -m $O/camp.map -o $O/CAMP \
        $O/hdr.o $O/campovl64.o $O/syms.o c64.lib
    printf '%-11s CAMP   %5d of %d bytes\n' campaign \
        $(($(wc -c < $O/CAMP) - 2)) $((0xBC0))
fi
