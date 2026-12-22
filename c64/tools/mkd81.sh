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
c1541 "$D" -list 2>/dev/null | tail -1
