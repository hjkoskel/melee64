#!/bin/sh
# vicesm.sh - the starmap's render check in VICE (PAL, warp, a 1581 with
# the D81 made by make uqm64_t.d81): STARMAP built with SM_RCHK runs
# game/smtest64.c and stores each render's bm_hash in g_sm_out, then 'S'
# 'M'; read over the remote monitor, compared with test_starmap's.
# A match means cc65's build draws the map exactly as the host's.  Each
# render's time (PAL cycles) is that of the steps before it as well: the
# zooms are one sm_draw each, the first also a new game and the stars'
# base coordinates, "moved" 70 cursor moves, the 2159 one 1550 days.
#
# usage: tools/vicesm.sh D81 LABELS TEST_STARMAP   (run from c64/)
D81=$1
LBL=$2
TEST=$3
PORT=${SM_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
N=14                                # SM_TEST_RENDERS (smtest64.h)

L=$(awk '$3 == "._g_sm_out" { print $2 }' "$LBL")
[ -n "$L" ] || { echo "no _g_sm_out in $LBL"; exit 2; }
ADDR=$(printf '%04x' $((0x$L)))
END=$(printf '%04x' $((0x$L + 1 + 5 * N)))

x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$D81" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${SM_TRIES:-120} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %s\nx\n' "$ADDR" "$END" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:$ADDR  53 4d"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "vicesm: the C64 run did not finish"; exit 1; }
echo "vicesm: done after $(( $(date +%s) - T0 )) s (warp)"

# the SM_PROF build (make vice-starmap-prof): sm_draw's parts, summed
P=$(awk '$3 == "._g_sm_prof" { print $2 }' "$LBL")
if [ -n "$P" ]; then
    R=$(printf 'm %04x %04x\nx\n' $((0x$P)) $((0x$P + 31)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    python3 - "$R" <<'PY'
import re, sys
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", sys.argv[1]):
    b += [int(x, 16) for x in m.group(1).split()]
names = ["outside", "clear", "fuel", "stars", "spheres", "grid", "find",
         "panel"]
for i, n in enumerate(names):
    v = b[4 * i] | b[4 * i + 1] << 8 | b[4 * i + 2] << 16 | b[4 * i + 3] << 24
    print("vicesm: profile %-8s %10d cycles %6.2f s" % (n, v, v / 985248.0))
PY
fi

python3 - "$OUT" "$("$TEST")" "$N" <<'PY'
import re, sys
out, host, n = sys.argv[1], sys.argv[2], int(sys.argv[3])
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", out):
    b += [int(x, 16) for x in m.group(1).split()]
hl = [l.split() for l in host.splitlines() if " hash " in l]
ok = len(hl) == n
for i, l in enumerate(hl):
    c = b[2 + 2 * i] | b[3 + 2 * i] << 8
    h = int(l[3], 16)
    ok = ok and c == h
    o = 2 + 2 * n + 3 * i
    t = (b[o] | b[o + 1] << 8 | b[o + 2] << 16) * 256
    print("vicesm: %-16s C64 %04x host %04x: %s (%9d cycles, %5.2f s)"
          % (l[1], c, h, "ok" if c == h else "DIFFERENT", t, t / 985248.0))
print("vicesm: " + ("the C64 draws the host's map" if ok else "FAILED"))
sys.exit(0 if ok else 1)
PY
