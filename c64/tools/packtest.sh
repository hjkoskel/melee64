#!/bin/sh
# packtest.sh - check tools/unpack_c64.s on the C64 (VICE): a test build
# of the packed program (pack.py --test) unpacks itself and SAVEs the
# result to its disk; it must equal the program.  usage: tools/packtest.sh
# [prg] (default melee64.prg; run from c64/)
set -e
PRG=${1:-melee64.prg}
T=$(mktemp -d)
python3 tools/pack.py --test $PRG $T/t.prg >/dev/null
c1541 -format "packtest,64" d64 $T/t.d64 -write $T/t.prg t >/dev/null
timeout 300 x64sc -pal -default -warp -limitcycles 40000000 +drive8truedrive -trapdevice8 \
    -autostart $T/t.d64 >$T/vice.log 2>&1 || true
c1541 $T/t.d64 -read d $T/d.prg >/dev/null 2>&1 || true
if [ ! -f $T/d.prg ]; then
    echo "packtest: FAILED: the test build saved nothing (see $T)"
    exit 1
fi
# the saved file: the program, then the timer counts (unpacking's time)
n=$(wc -c < $PRG)
head -c $n $T/d.prg > $T/u.prg
if cmp -s $T/u.prg $PRG; then
    python3 - $T/d.prg $n <<'PY'
import sys
d = open(sys.argv[1], "rb").read()[int(sys.argv[2]):]
a, b = d[0] | d[1] << 8, d[2] | d[3] << 8
cycles = (0xFFFF - b) * 65536 + (0xFFFF - a)
print("packtest: %s unpacked on the C64 byte for byte, in %.2f s "
      "(%d cycles: moving the data and unpacking)"
      % (sys.argv[1].split("/")[-1] and "the program", cycles / 985248, cycles))
PY
    rm -r $T
else
    echo "packtest: FAILED: the unpacked program differs (see $T)"
    cmp $T/u.prg $PRG | head -3
    exit 1
fi
