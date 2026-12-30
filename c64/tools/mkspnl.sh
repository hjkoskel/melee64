#!/bin/sh
# mkspnl.sh - SOLARSYS's flight panel picture's file
# (game/sspanel_c64.s, its head game/pnovl_c64.s), linked for the
# bitmap's RAM at the events' slot (the program's label _gev_slot, SIZE
# bytes: below the picture's first row, ipdraw64.h PN_CY) against the
# program's exports (its ld65 labels), packed as the events' file
# (game/gev_c64.s pn_unpack).
# usage: tools/mkspnl.sh LABELS OUT SIZE
set -e
LBL=$1
OUT=$2
SIZE=$3
O=$OUT.d
mkdir -p $O
SLOT=0x$(awk '$1 == "al" && $3 == "._gev_slot" { print $2 }' $LBL)
[ "$SLOT" != "0x" ] || { echo "mkspnl: no _gev_slot in $LBL" >&2; exit 1; }
# ld65, failing on a warning (as mkssovl.sh)
link () {
    out=$(ld65 "$@" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
    if [ -n "$out" ]; then
        printf '%s\n' "$out" >&2
        echo "mkspnl: linker warning: failing" >&2
        exit 1
    fi
}
${PYTHON:-python3} tools/mksyms.py $LBL $O/syms.s _pn_draw
ca65 -t c64 -o $O/syms.o $O/syms.s
ca65 -t c64 -o $O/hdr.o game/pnovl_c64.s
ca65 -t c64 -I. -o $O/pn.o game/sspanel_c64.s
link -C ssovl.cfg -D __SLOT__=$SLOT -D __SLOTSIZE__=$SIZE \
    -m $OUT.map -o $OUT $O/hdr.o $O/pn.o $O/syms.o
printf '%s: %d of %d bytes at $%s\n' $(basename $OUT) \
    $(($(wc -c < $OUT) - 2)) $(($SIZE)) ${SLOT#0x}
${PYTHON:-python3} tools/gevpack.py $OUT $SLOT $SIZE
