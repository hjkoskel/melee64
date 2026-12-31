#!/bin/sh
# vicess.sh - the solar system's checks in VICE (PAL, warp, a 1581 with
# the D81 of make uqm64_s.d81 or uqm64_o.d81), compared with the host's:
#   ss: SOLARSYS built with SS_RCHK flies game/sstest64.c, drawing every
#       frame; each mark folded (SS_MARK: ss_checksum, the world handed
#       to ORBIT, bm_hash) in g_ss_out, then 'S' 'O'; the frames' cycles
#       in g_ss_prof (25 Hz is 39408 cycles).
#   or: ORBIT built with OR_RCHK runs game/ortest64.c; each mark's
#       orb_checksum, star, bm_hash in g_or_out, then 'O' 'R'.
# A match means cc65's build, its overlays loaded from the disk, flies,
# orbits and draws exactly as the host's.
#
# usage: tools/vicess.sh ss|or D81 LABELS TEST   (run from c64/)
MODE=$1
D81=$2
LBL=$3
TEST=$4
PORT=${SS_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
case "$MODE" in
    ss) SYM=._g_ss_out; MAGIC="53 4f"; REC=2; MAX=272 ;;
    or) SYM=._g_or_out; MAGIC="4f 52"; REC=6; MAX=64 ;;
    *) echo "usage: vicess.sh ss|or D81 LABELS TEST"; exit 2 ;;
esac

L=${SS_ADDR:-$(awk -v s="$SYM" '$3 == s { print $2; exit }' "$LBL")}
[ -n "$L" ] || { echo "no $SYM in $LBL"; exit 2; }
P=$(awk '$3 == "._g_ss_prof" { print $2; exit }' "$LBL")
ADDR=$(printf '%04x' $((0x$L)))
END=$(printf '%04x' $((0x$L + 3 + REC * MAX)))

x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$D81" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

HOST=$("$TEST") || { echo "vicess: $TEST failed"; exit 1; }

i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${SS_TRIES:-450} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %s\nx\n' "$ADDR" "$END" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:$ADDR  $MAGIC"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "vicess: the C64 run did not finish"; exit 1; }
echo "vicess: done after $(( $(date +%s) - T0 )) s (warp)"
RP=""
[ -n "$P" ] && RP=$(printf 'm %04x %04x\nx\n' $((0x$P)) $((0x$P + 43)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)

python3 - "$MODE" "$OUT" "$HOST" "$RP" <<'PY'
import re, sys

def mem(s):
    b = []
    for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", s):
        b += [int(x, 16) for x in m.group(1).split()]
    return b

mode, b, host, p = sys.argv[1], mem(sys.argv[2]), sys.argv[3], mem(sys.argv[4])
w16 = lambda o: b[o] | b[o + 1] << 8
n = w16(2)
ok = True
bad = 0
if mode == "ss":
    hl = [l.split() for l in host.splitlines() if " mark " in l]
    for i, l in enumerate(hl):
        want = int(l[l.index("mark") + 1], 16)
        got = w16(4 + 2 * i) if i < n else None
        if got != want:
            ok = False
            bad += 1
            if bad <= 10:
                print("vicess: mark %3s %-10s star %s: C64 %s, host %04x"
                      % (l[0], l[1], l[3], "%04x" % got if got is not None
                         else "none", want))
else:
    hl = [l.split() for l in host.splitlines() if " orbit " in l]
    for i, l in enumerate(hl):
        o = 4 + 6 * i
        got = (w16(o), w16(o + 2), w16(o + 4)) if i < n else None
        want = (int(l[6], 16), int(l[2]), int(l[8], 16))
        if got != want:
            ok = False
            bad += 1
            if bad <= 10:
                print("vicess: mark %s: C64 %s, host orbit %04x star %d "
                      "bm %04x" % (l[0], got and "orbit %04x star %d bm %04x"
                                   % got, want[0], want[1], want[2]))
if n != len(hl):
    ok = False
    print("vicess: the C64 made %d marks, the host %d" % (n, len(hl)))
print("vicess: %d marks, %d different" % (len(hl), bad))
if len(p) >= 24:
    v = [p[4 * k] | p[4 * k + 1] << 8 | p[4 * k + 2] << 16 | p[4 * k + 3] << 24
         for k in range(6)]
    f = max(v[2], 1)
    t = [0, 0]
    if mode == "ss":                # (SOLARSYS sums cycles / 16)
        v[0] *= 16
        v[1] *= 16
        if len(p) >= 44:            # the timers' own cycles taken off
            t = [p[4 * k] | p[4 * k + 1] << 8 | p[4 * k + 2] << 16
                 | p[4 * k + 3] << 24 for k in (9, 10)]
            v[0] -= (t[0] + t[1]) * f
            v[1] -= t[0] * f
            print("vicess: the check's timers taken off: %d cycles a step, "
                  "%d a drawing" % (t[0] + t[1], t[0]))
    print("vicess: %d frames: ss_step %d, drawing %d cycles a frame "
          "(%.1f Hz); the slowest %d, %d with a redraw (%d redraws)"
          % (v[2], v[0] // f, v[1] // f, 985248.0 / max((v[0] + v[1]) / f, 1),
             v[3], v[4], v[5]))
if len(p) >= 32:
    g = [p[4 * k] | p[4 * k + 1] << 8 | p[4 * k + 2] << 16 | p[4 * k + 3] << 24
         for k in (6, 7)]
    g[0] = g[0] * 16 - t[0] * f
    if g[1]:
        print("vicess: the IP groups: %d cycles a frame, %d a group moved "
              "(%d moves)" % (g[0] // max(v[2], 1), g[0] // g[1], g[1]))
if mode == "ss" and len(p) >= 36:
    r = (p[32] | p[33] << 8 | p[34] << 16 | p[35] << 24) * 16 - t[0] * v[5]
    q = max(v[2] - v[5], 1)
    d = (v[1] - r) // q
    print("vicess: without a redraw: drawing %d cycles a frame (%.1f Hz "
          "with ss_step's); a redraw %d" % (d, 985248.0 / max(v[0] // f + d,
          1), r // max(v[5], 1)))
print("vicess: " + ("the C64 is the host" if ok else "FAILED"))
sys.exit(0 if ok else 1)
PY
