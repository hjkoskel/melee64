#!/bin/sh
# vice-ev.sh - run the event oracle's C64 program (evc64.c) in VICE (PAL,
# warp), read its results over the remote monitor and compare each
# scenario's hash with the host's (evhost.c on the port; `make evcheck'
# shows the port equals UQM on the host).  A match means cc65's build of
# game/clock64.c and game/gameev64.c runs the events exactly as UQM.
#
# usage: tools/evoracle/vice-ev.sh PRG LABELS EVPORT SCEN.bin...
# (run from c64/)
PRG=$1
LBL=$2
EVPORT=$3
shift 3
PORT=6512

L=$(awk '$3 == "._g_ev_out" { print $2 }' "$LBL")
[ -n "$L" ] || { echo "no _g_ev_out in $LBL"; exit 2; }
ADDR=$(printf '%04x' $((0x$L)))
END=$(printf '%04x' $((0x$L + 2 + 12 * $#)))

x64sc -pal -default -warp +sound -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostartprgmode 1 -autostart "$PRG" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null' EXIT

i=0
OUT=""
while [ $i -lt ${EV_TRIES:-300} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %s\nx\n' "$ADDR" "$END" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:$ADDR  45 56"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "vice-ev: the C64 run did not finish"; exit 1; }

HOST=""
for s in "$@"; do
    HOST="$HOST$("$EVPORT" "$s" -q)
"
done

python3 - "$OUT" "$HOST" "$@" <<'PY'
import re, sys
out, host, scens = sys.argv[1], sys.argv[2], sys.argv[3:]
# ">C:addr  xx xx xx xx  xx ...   ascii", the first after the prompt
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", out):
    b += [int(x, 16) for x in m.group(1).split()]
n = b[2]
hl = [l.split() for l in host.splitlines() if l.startswith("hash")]
ok = n == len(scens) == len(hl)
for i in range(n):
    r = b[3 + 12 * i: 15 + 12 * i]
    h, days, jif = r[0] | r[1] << 8, r[2] | r[3] << 8, r[4] | r[5] << 8 | r[6] << 16
    avg, most = r[7] | r[8] << 8, r[9] | r[10] << 8 | r[11] << 16
    hh, hd = int(hl[i][1], 16), int(hl[i][3])
    good = h == hh and days == hd
    ok = ok and good
    print("vice-ev: %-10s C64 hash %04x days %4d, host %04x days %4d: %s;"
          " a day %d cycles, at most %d (%.1f s in all)"
          % (scens[i].split("/")[-1], h, days, hh, hd,
             "ok" if good else "DIFFERENT", avg, most, jif / 60.0))
print("vice-ev: " + ("the C64 matches the host" if ok else "FAILED"))
sys.exit(0 if ok else 1)
PY
