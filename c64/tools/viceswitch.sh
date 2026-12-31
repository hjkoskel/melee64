#!/bin/sh
# viceswitch.sh - the mode switch test (make vice-switch,
# C64FULLUQMPORT.md section 11, phase 0): boot a disk of the PRG_AUTOTEST
# programs in VICE (PAL, true drive emulation of a 1541, warp) and read
# the resident state over the remote monitor once MELEE has seen
# AUTOTEST_SWITCHES switches (MELEE -> BATTLE -> MELEE ...): the time of
# each switch (res_state.sw_log, CIA #2 cycles counted by res_c64.s).
# Each switch must take under SW_LIMIT_S seconds (default 5, the goal;
# the Makefile passes what phase 0 measured).
#
# usage: tools/viceswitch.sh DISK [vice options...]
#   e.g. +drive8truedrive -virtualdev8: the KERNAL's own LOAD without the
#   drive's emulation (a device like SD2IEC)
DISK=${1:-melee64_switch.d64}
shift
PORT=${VS_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
STATE=b680                          # RES_STATE (game/res64.h)
LIMIT_S=${SW_LIMIT_S:-5}

x64sc -pal -default -warp +sound -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -drive8truedrive "$@" -autostart "$DISK" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

i=0
OUT=""
while [ $i -lt ${VS_TRIES:-300} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'bank ram\nm %s b6aa\nx\n' "$STATE" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    # test_done (offset 10) = RES_TEST_DONE ($AA): the third byte of the
    # third group of the first line (VICE prints groups of 4 bytes)
    case "$R" in
        *">C:b680  "??" "??" "??" "??"  "??" "??" "??" "??"  "??" "??" aa"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "viceswitch: the switch test did not finish"; exit 1; }
printf 'screenshot "vice_switch.png" 2\nx\n' | timeout 5 nc -q 1 127.0.0.1 $PORT >/dev/null 2>&1
python3 - "$OUT" "$LIMIT_S" <<'PY'
import re, sys
b = []
for line in sys.argv[1].splitlines():
    m = re.search(r">C:([0-9a-f]{4})\s+((?:[0-9a-f]{2}\s+)+)", line)
    if m:
        b += [int(x, 16) for x in m.group(2).split()]
limit = float(sys.argv[2])
n = b[5]
print("viceswitch: %d switches" % n)
bad = 0
for k in range(min(n, 8)):
    a = b[11 + 4 * k: 15 + 4 * k]
    cycles = (0xFFFF - (a[2] | a[3] << 8)) * 65536 + 0xFFFF - (a[0] | a[1] << 8)
    s = cycles / 985248.0
    prog = ("boot -> MELEE" if k == 0 else
            "MELEE -> BATTLE" if k % 2 else "BATTLE -> MELEE")
    flag = "" if s < limit else "  (over %g s)" % limit
    bad += s >= limit
    print("  switch %d %-16s %9d cycles %6.2f s%s" % (k + 1, prog, cycles, s, flag))
sys.exit(1 if bad else 0)
PY
