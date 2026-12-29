#!/bin/sh
# mkgev.sh - the rare game events' file (game/gameevr64.c), linked for
# the program's slot (its label _gev_slot, SIZE bytes: ssovl.cfg)
# against the program's exports (its ld65 labels), as OUT: HYPER's gevh,
# SOLARSYS's gevs (gameev64.c GEV_LOAD loads it when an event falls due).
# CFLAGS: the program's (cc65's) defines.
# usage: tools/mkgev.sh LABELS OUT SIZE CFLAGS...
set -e
LBL=$1
OUT=$2
SIZE=$3
shift 3
O=$OUT.d
mkdir -p $O
SLOT=0x$(awk '$1 == "al" && $3 == "._gev_slot" { print $2 }' $LBL)
[ "$SLOT" != "0x" ] || { echo "mkgev: no _gev_slot in $LBL" >&2; exit 1; }
# ld65, failing on a warning (as mkssovl.sh)
link () {
    out=$(ld65 "$@" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
    if [ -n "$out" ]; then
        printf '%s\n' "$out" >&2
        echo "mkgev: linker warning: failing" >&2
        exit 1
    fi
}
${PYTHON:-python3} tools/mksyms.py $LBL $O/syms.s _gev_rare
ca65 -t c64 -o $O/syms.o $O/syms.s
ca65 -t c64 -o $O/hdr.o game/gevovl_c64.s
cc65 -t c64 -Ors -I. "$@" -o $O/gev.s game/gameevr64.c
ca65 -t c64 -o $O/gev.o $O/gev.s
link -C ssovl.cfg -D __SLOT__=$SLOT -D __SLOTSIZE__=$SIZE \
    -m $OUT.map -o $OUT $O/hdr.o $O/gev.o $O/syms.o c64.lib
printf '%s: %d of %d bytes at $%s\n' $(basename $OUT) \
    $(($(wc -c < $OUT) - 2)) $(($SIZE)) ${SLOT#0x}
# packed, to end at the slot's end (game/gev_c64.s gev_unpack)
${PYTHON:-python3} tools/gevpack.py $OUT $SLOT $SIZE
