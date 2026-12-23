#!/bin/sh
# mkssovl.sh - the special-generator overlays (game/sysspec64.c): group
# n (SS_GROUP=n) linked for the slot SLOT of SIZE bytes (ssovl.cfg)
# against the main program's exports (its ld65 labels) as
# OUTDIR/<NAME><n>: SOLARSYS's flight parts (-DSS_FLIGHT, ssfl at
# $C800, $400) and ORBIT's whole generators (ssgen at $C400, $C00).
# usage: tools/mkssovl.sh LABELS OUTDIR NAME SLOT SIZE CFLAGS...
set -e
LBL=$1
O=$2
N=$3
SLOT=$4
SIZE=$5
shift 5
SPEC_GROUPS="1 2 3 4 5 6"                # SPEC_GROUPS (sysspec64.c)
mkdir -p $O
# ld65, failing on a warning (as mkovl.sh)
link () {
    out=$(ld65 "$@" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
    if [ -n "$out" ]; then
        printf '%s\n' "$out" >&2
        echo "mkssovl: linker warning: failing" >&2
        exit 1
    fi
}
${PYTHON:-python3} tools/mksyms.py $LBL $O/syms.s _spec_get
ca65 -t c64 -o $O/syms.o $O/syms.s
ca65 -t c64 -o $O/hdr.o game/ssovl_c64.s
for g in $SPEC_GROUPS; do
    cc65 -t c64 -Ors -I. "$@" -DSS_GROUP=$g -o $O/$N$g.s game/sysspec64.c
    ca65 -t c64 -o $O/$N$g.o $O/$N$g.s
    link -C ssovl.cfg -D __SLOT__=$SLOT -D __SLOTSIZE__=$SIZE \
        -m $O/$N$g.map -o $O/$N$g $O/hdr.o $O/$N$g.o $O/syms.o c64.lib
    printf '%s%s %5d of %d bytes\n' $N $g $(($(wc -c < $O/$N$g) - 2)) \
        $(($SIZE))
done
