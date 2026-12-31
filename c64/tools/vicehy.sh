#!/bin/sh
# vicehy.sh - hyperspace's check in VICE (PAL, warp, a 1581 with the D81
# made by make uqm64_h.d81): HYPER built with HY_RCHK runs
# game/hytest64.c, drawing every frame, and stores each mark's
# hy_checksum and hr_hash in g_hy_out, then 'H' 'Y'; read over the remote
# monitor, compared with test_hyper's.  A match means cc65's build flies
# and draws exactly as the host's.  Then the speed: the cycles of each
# mark's frames, and of all frames (g_hy_prof: hy_step's and the
# drawing's, the frames, the slowest frame); 25 Hz is 39408 cycles.
#
# usage: tools/vicehy.sh D81 LABELS TEST_HYPER   (run from c64/)
D81=$1
LBL=$2
TEST=$3
PORT=${HY_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
N=8                                 # HY_TEST_MARKS (hytest64.h)

L=$(awk '$3 == "._g_hy_out" { print $2; exit }' "$LBL")
[ -n "$L" ] || { echo "no _g_hy_out in $LBL"; exit 2; }
P=$(awk '$3 == "._g_hy_prof" { print $2; exit }' "$LBL")
ADDR=$(printf '%04x' $((0x$L)))
END=$(printf '%04x' $((0x$L + 1 + 7 * N)))

x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$D81" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${HY_TRIES:-150} ]; do
    sleep 2
    i=$((i + 1))
    R=$(printf 'm %s %s\nx\n' "$ADDR" "$END" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:$ADDR  48 59"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "vicehy: the C64 run did not finish"; exit 1; }
echo "vicehy: done after $(( $(date +%s) - T0 )) s (warp)"
R=$(printf 'm %04x %04x\nx\n' $((0x$P)) $((0x$P + 15)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
# the HY_PROF build: the frame's parts (hyper64.h PROF_LAP)
Q=$(awk '$3 == "._g_hy_parts" { print $2; exit }' "$LBL")
RQ=""
[ -n "$Q" ] && RQ=$(printf 'm %04x %04x\nx\n' $((0x$Q)) $((0x$Q + 63)) | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)

python3 - "$OUT" "$("$TEST")" "$R" "$RQ" <<'PY'
import re, sys

def mem(s):
    b = []
    for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", s):
        b += [int(x, 16) for x in m.group(1).split()]
    return b

b, host, p = mem(sys.argv[1]), sys.argv[2], mem(sys.argv[3])
n = 8
hl = [l.split() for l in host.splitlines() if " hy " in l]
ok = len(hl) == n
for i, l in enumerate(hl):
    o = 2 + 4 * i
    hy, hr = b[o] | b[o + 1] << 8, b[o + 2] | b[o + 3] << 8
    good = hy == int(l[3], 16) and hr == int(l[5], 16)
    ok = ok and good
    o = 2 + 4 * n + 3 * i
    t = (b[o] | b[o + 1] << 8 | b[o + 2] << 16) * 256
    print("vicehy: %-10s C64 hy %04x hr %04x, host %s %s: %s (%10d cycles)"
          % (l[1], hy, hr, l[3], l[5], "ok" if good else "DIFFERENT", t))
if len(p) >= 16:
    w = [p[4 * k] | p[4 * k + 1] << 8 | p[4 * k + 2] << 16 | p[4 * k + 3] << 24
         for k in range(4)]
    f = max(w[2], 1)
    print("vicehy: %d frames: hy_step %d, drawing %d cycles a frame "
          "(%.1f Hz), the slowest %d" % (w[2], w[0] // f, w[1] // f,
                                        985248.0 / ((w[0] + w[1]) / f), w[3]))
q = mem(sys.argv[4]) if len(sys.argv) > 4 else []
if len(q) >= 64 and len(p) >= 16:
    f = max(q[60] | q[61] << 8 | q[62] << 16 | q[63] << 24, 1)
    print("vicehy: the parts of %d frames of one segment (HY_PROF_SEG)" % f)
    names = ["clock+checks", "seed_universe", "globes_pre", "ship_pre",
             "collisions", "view+post", "panel", "dots", "sprites",
             "radar", "commit", " radar:grid", " radar:stars",
             " radar:rest", " radar:clear"]
    for k in range(15):
        v = q[4 * k] | q[4 * k + 1] << 8 | q[4 * k + 2] << 16 | q[4 * k + 3] << 24
        print("vicehy: part %-14s %6d cycles a frame" % (names[k], v // f))
print("vicehy: " + ("the C64 flies as the host" if ok else "FAILED"))
sys.exit(0 if ok else 1)
PY
