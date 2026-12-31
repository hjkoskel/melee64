#!/bin/sh
# vicetrip.sh - the trip (make vice-trip): boot the D81 of make
# uqm64_trip.d81 in VICE (PAL, warp, a 1581).  A new game: HYPER hands
# it to SOLARSYS in Sol, which flies by itself (SS_TRIP) to the Moon,
# into orbit: ORBIT (OR_TRIP: the report not waited for, the scans, a
# landing: LANDER, LND_TRIP, plays by itself), ORBIT again, SOLARSYS
# again, out of Sol: HYPER.  The resident state (RES_STATE) is read over
# the remote monitor until HYPER has logged its start; each switch's
# time (res_state.sw_log); a screenshot of HYPER at the end.
#
# usage: tools/vicetrip.sh D81 [SHOT.png]   (run from c64/)
# TRIP_VICE: more of VICE's options (make vice-trip-kernal: no 1581, its
# virtual drive: the KERNAL's LOAD)
D81=$1
SHOT=${2:-trip.png}
PORT=${TRIP_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
STATE=b680                          # RES_STATE (game/res64.h)

x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT $TRIP_VICE \
      -autostart "$D81" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

# the state's bytes from the monitor's dump (0 if not there)
bytes_of() {
    python3 -c '
import re, sys
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", sys.argv[1]):
    b += [int(x, 16) for x in m.group(1).split()]
print(" ".join(str(x) for x in b))' "$1"
}

# the trip: HYPER -> SOLARSYS -> ORBIT -> LANDER -> ORBIT -> SOLARSYS ->
# HYPER, whose start is the 7th switch's log (sw_log[6], offsets 35..38);
# HYPER may go on (an encounter: COMM, not on this disk)
i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${TRIP_TRIES:-200} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %04x\nx\n' $STATE $((0x$STATE + 42)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    set -- $(bytes_of "$R")
    # magic 'U' 'Q' ($1 $2), 7 switches or more ($6), HYPER's logged
    if [ $# -ge 39 ] && [ "$1" = 85 ] && [ "$2" = 81 ] && [ "$6" -ge 7 ]; then
        shift 35
        if [ "$1$2$3$4" != "0000" ]; then OUT="$R"; break; fi
    fi
done
[ -n "$OUT" ] || { echo "vicetrip: no trip back to HYPER"; echo "$R"; exit 1; }
echo "vicetrip: back in HYPER after $(( $(date +%s) - T0 )) s (warp)"
case "$SHOT" in /*) ;; *) SHOT="$(pwd)/$SHOT" ;; esac
printf 'screenshot "%s" 2\nx\n' "$SHOT" | timeout 5 nc -q 1 127.0.0.1 $PORT >/dev/null 2>&1
sleep 1

[ -n "$TRIP_DEBUG" ] && printf "%s\n" "$OUT"
python3 - "$OUT" <<'PY'
import re, sys
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", sys.argv[1]):
    b += [int(x, 16) for x in m.group(1).split()]
names = ["melee", "battle", "starmap", "hyper", "solarsys", "orbit", "comm", "lander"]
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
print("vicetrip: the trip went HYPER -> SOLARSYS -> ORBIT -> LANDER -> ORBIT"
      " -> SOLARSYS -> HYPER" if n >= 7 else "vicetrip: FAILED (too few switches)")
sys.exit(0 if n >= 7 else 1)
PY
