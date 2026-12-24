#!/bin/sh
# vicetrip.sh - the trip (make vice-trip): boot the D81 of make
# uqm64_trip.d81 in VICE (PAL, warp, a 1581).  A new game: HYPER hands
# it to SOLARSYS in Sol, which flies by itself (SS_TRIP) to the Moon,
# into orbit: ORBIT (OR_TRIP: the report not waited for), SOLARSYS
# again, out of Sol: HYPER.  The resident state (RES_STATE) is read over
# the remote monitor until SOLARSYS has switched to HYPER; each
# switch's time (res_state.sw_log); a screenshot of HYPER at the end.
#
# usage: tools/vicetrip.sh D81 [SHOT.png]   (run from c64/)
D81=$1
SHOT=${2:-trip.png}
PORT=${TRIP_PORT:-6512}
STATE=b680                          # RES_STATE (game/res64.h)

x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$D81" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null' EXIT

i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${TRIP_TRIES:-200} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %04x\nx\n' $STATE $((0x$STATE + 42)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    # magic 'U' 'Q', the device, next HYPER (3), prev SOLARSYS (4)
    case "$R" in
        *">C:$STATE  55 51 08 03  04"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "vicetrip: no trip back to HYPER"; echo "$R"; exit 1; }
echo "vicetrip: back in HYPER after $(( $(date +%s) - T0 )) s (warp)"
# (next and prev change before HYPER's load: its time is logged when
# it starts, in sw_log[4], offsets 27..30)
for i in 1 2 3 4 5 6 7 8 9 10; do
    sleep 3
    R=$(printf 'm %s %04x
x
' $STATE $((0x$STATE + 42)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:b690  "*) L5=$(printf '%s\n' "$R" | awk '/>C:b690/ { print $13 $14 }') ;;
    esac
    [ -n "$L5" ] && [ "$L5" != "0000" ] && { OUT="$R"; break; }
done
case "$SHOT" in /*) ;; *) SHOT="$(pwd)/$SHOT" ;; esac
printf 'screenshot "%s" 2\nx\n' "$SHOT" | timeout 5 nc -q 1 127.0.0.1 $PORT >/dev/null 2>&1
sleep 1

[ -n "$OUT" ] || { echo "vicetrip: HYPER did not log its start"; printf "%s\n" "$R"; exit 1; }
[ -n "$TRIP_DEBUG" ] && printf "%s\n" "$OUT"
python3 - "$OUT" <<'PY'
import re, sys
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", sys.argv[1]):
    b += [int(x, 16) for x in m.group(1).split()]
names = ["melee", "battle", "starmap", "hyper", "solarsys", "orbit", "comm"]
n = b[5]
print("vicetrip: %d switches since the boot, the last %s -> %s"
      % (n, names[b[4]], names[b[3]]))
for k in range(min(n, 8)):
    o = 11 + 4 * k
    a = b[o] | b[o + 1] << 8
    t = b[o + 2] | b[o + 3] << 8
    if not a and not t:
        continue                    # (not finished: not on this disk)
    c = (0xFFFF - t) * 65536 + (0xFFFF - a)
    print("vicetrip: switch %d: %.2f s" % (k + 1, c / 985248.0))
print("vicetrip: the trip went HYPER -> SOLARSYS -> ORBIT -> SOLARSYS -> HYPER"
      if n >= 4 else "vicetrip: FAILED (too few switches)")
sys.exit(0 if n >= 4 else 1)
PY
