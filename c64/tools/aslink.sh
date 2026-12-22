#!/bin/sh
# aslink.sh - assemble one 6502 file and link it alone (no C library):
# the resident block (res.cfg) and the boot file (boot.cfg).  Fails on
# any assembler or linker warning, as tools/cl65.sh does.
# usage: tools/aslink.sh CFG OUT SRC [ca65 options...]
set -e
CFG=$1
OUT=$2
SRC=$3
shift 3
OBJ=${OUT%.*}.o
out=$(ca65 -t c64 -I game -I . "$@" -o "$OBJ" "$SRC" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
[ -z "$out" ] || { printf '%s\n' "$out" >&2; echo "aslink.sh: assembler warning: failing" >&2; exit 1; }
out=$(ld65 -C "$CFG" -o "$OUT" "$OBJ" 2>&1) || { printf '%s\n' "$out" >&2; exit 1; }
[ -z "$out" ] || { printf '%s\n' "$out" >&2; echo "aslink.sh: linker warning: failing" >&2; exit 1; }
rm -f "$OBJ"
