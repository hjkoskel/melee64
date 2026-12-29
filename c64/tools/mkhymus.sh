#!/bin/sh
# mkhymus.sh - HYPER's music file (game/hymusovl_c64.s: the player and
# a tune), linked for the rare game events' slot (HYPER's label
# _gev_slot, SIZE bytes: ssovl.cfg) and packed as their file (gevpack.py:
# main_hyper.c mus_load unpacks it with gev_unpack).  ASFLAGS: ca65's
# (--asm-define QUASI: the QuasiSpace tune).
# usage: tools/mkhymus.sh LABELS OUT SIZE ASFLAGS...
set -e
LBL=$1
OUT=$2
SIZE=$3
shift 3
O=$OUT.d
mkdir -p $O
SLOT=0x$(awk '$1 == "al" && $3 == "._gev_slot" { print $2 }' $LBL)
[ "$SLOT" != "0x" ] || { echo "mkhymus: no _gev_slot in $LBL" >&2; exit 1; }
ca65 -t c64 "$@" -o $O/hdr.o game/hymusovl_c64.s
ca65 -t c64 -D MUS_LITE -o $O/music.o game/music_c64.s
out=$(ld65 -C ssovl.cfg -D __SLOT__=$SLOT -D __SLOTSIZE__=$SIZE \
    -m $OUT.map -Ln $OUT.lbl -o $OUT $O/hdr.o $O/music.o 2>&1) \
    || { printf '%s\n' "$out" >&2; exit 1; }
if [ -n "$out" ]; then                  # (a warning: failing, as mkgev.sh)
    printf '%s\n' "$out" >&2
    echo "mkhymus: linker warning: failing" >&2
    exit 1
fi
printf '%s: %d of %d bytes at $%s\n' $(basename $OUT) \
    $(($(wc -c < $OUT) - 2)) $(($SIZE)) ${SLOT#0x}
${PYTHON:-python3} tools/gevpack.py $OUT $SLOT $SIZE
