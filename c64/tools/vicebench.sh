#!/bin/sh
# vicebench.sh - run melee64_perf.prg (the benchmark battle) in VICE (PAL,
# warp) and read its results over the VICE remote monitor; compare the
# simulation checksum with the host build (game_main_host bench).  A match
# means the C64 build (cc65 + the 6502 kernels) simulates exactly like the
# C reference.
#
# usage: tools/vicebench.sh [prg] [labels] [host bench args] [d64]
# (run from c64/).  With a d64 (the race benchmark) VICE boots the disk,
# whose first file is the prg, and the race code loads from it.
PRG=${1:-melee64_perf.prg}
LBL=${2:-melee64_perf.lbl}
HOSTARGS=${3:-bench}
DISK=$4
PORT=${VB_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)

L=$(awk '$3 == "._g_bench_out" { print $2 }' "$LBL")
[ -n "$L" ] || { echo "no _g_bench_out in $LBL"; exit 2; }
ADDR=$(printf '%04x' $((0x$L)))
HEX=$(printf '%04x' $((0x$L + 29)))

if [ -n "$DISK" ]; then
    x64sc -pal -default -warp +sound -remotemonitor \
          -remotemonitoraddress ip4://127.0.0.1:$PORT \
          +drive8truedrive -busdevice8 -trapdevice8 \
          -autostart "$DISK" >/dev/null 2>&1 &
    TRIES=${VB_TRIES:-450}
else
    x64sc -pal -default -warp +sound -remotemonitor \
          -remotemonitoraddress ip4://127.0.0.1:$PORT \
          -autostartprgmode 1 -autostart "$PRG" >/dev/null 2>&1 &
    TRIES=120
fi
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

i=0
OUT=""
while [ $i -lt $TRIES ]; do
    sleep 2
    i=$((i + 1))
    # "m" stops the machine; "x" resumes it
    R=$(printf 'm %s %s\nx\n' "$ADDR" "$HEX" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:$ADDR  42 4e"*) OUT="$R"; break ;;
    esac
done
[ -n "$OUT" ] || { echo "benchmark did not finish"; exit 1; }
# the largest single step of each phase (perf_c64.s g_perf_max)
M=$(awk '$3 == "._g_perf_max" { print $2 }' "$LBL")
if [ -n "$M" ]; then
    MA=$(printf '%04x' $((0x$M)))
    MB=$(printf '%04x' $((0x$M + 39)))     # g_perf_max, g_perf_at
    OUT="$OUT
MAX
$(printf 'm %s %s\nx\n' "$MA" "$MB" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)"
fi

# the race benchmark: its checksum every 16 steps (g_bench_trace)
TR=""
T=$(awk '$3 == "._g_bench_trace" { print $2 }' "$LBL")
if [ -n "$DISK" ] && [ -n "$T" ]; then
    TA=$(printf '%04x' $((0x$T)))
    TB=$(printf '%04x' $((0x$T + 207)))      # (GAME_TRACE_N 104)
    TR=$(printf 'm %s %s\nx\n' "$TA" "$TB" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
fi

# ... and its frames and steps per ship type (g_race_fr, g_race_st)
RF=""
F=$(awk '$3 == "._g_race_fr" { print $2 }' "$LBL")
if [ -n "$DISK" ] && [ -n "$F" ]; then
    FA=$(printf '%04x' $((0x$F)))
    FB=$(printf '%04x' $((0x$F + 99)))
    RF=$(printf 'm %s %s\nx\n' "$FA" "$FB" | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
fi

python3 - "$OUT" "$PRG" "$HOSTARGS" "$TR" "$RF" <<'PY'
import os, re, sys, subprocess
# monitor lines: ">C:addr  xx xx xx xx  xx ...   ascii"
def dump(text):
    b = []
    for m in re.finditer(r">C:[0-9a-f]{4}  ((?:[0-9a-f]{2} {1,2})+)", text):
        b += [int(x, 16) for x in m.group(1).split()]
    return b
parts = sys.argv[1].split("\nMAX\n")
b = dump(parts[0])[:30]
mx = dump(parts[1])[:40] if len(parts) > 1 else []
mx = [mx[i] | (mx[i + 1] << 8) for i in range(0, len(mx) - 1, 2)]
at, mx = mx[10:], mx[:10]
w = [b[i] | (b[i + 1] << 8) for i in range(0, 30, 2)]
names = ["wait+flip", "ship pre", "weapon pre", "gravity", "move+list",
         "collisions", "ship post", "step tail", "input+ai", "render"]
print("C64 benchmark: %d sim steps, %.2f frames per step (%.1f Hz, 2.0 = 25 Hz)"
      % (w[3], w[1] / 100, 50 / (w[1] / 100)))
timed = any(w[4:14])
if "rchk" not in sys.argv[2]:
    print("  drawings left out (behind the schedule): %d of %d steps"
          % (w[14], w[3]))
if not timed:
    print("  (phase timers off: the frame rate of the release build)")
for i, (n, v) in enumerate(zip(names, w[4:14]) if timed else []):
    print("  %-14s %4d x 256 cycles%s" % (n, v,
          "   (worst step %4d at frame %d)" % (mx[i], at[i])
          if i < len(at) else ""))
if len(sys.argv) > 5 and sys.argv[5]:
    # frames per step with each ship type in play (load steps left out)
    f = dump(sys.argv[5])[:100]
    f = [f[i] | (f[i + 1] << 8) for i in range(0, len(f) - 1, 2)]
    fr, st = f[:25], f[25:50]
    print("  frames per step by ship in play:"
          + "".join("\n    type %2d  %5d steps  %.2f" % (t, st[t], fr[t] / st[t])
                    for t in range(25) if st[t]))
work = sum(w[5:14])
if timed: print("  work per step  %4d x 256 cycles = %.2f frames (budget 2.0 = 153)"
      % (work, work * 256 / 19656.0))
host = subprocess.run(["./game_main_host"] + sys.argv[3].split(), capture_output=True,
                      text=True).stdout.strip()
print("C64 checksum: %04X   host: %s" % (w[2], host))
ok = ("checksum=%04X " % w[2]) in host and ("frame=%d " % w[3]) in host
print("simulation matches the host build" if ok else "MISMATCH")
if "rchk" in sys.argv[2]:
    r = host.endswith("render=%04X" % w[14])
    print("C64 render check: %04X -> %s" % (w[14],
          "rendering matches the host build" if r else "RENDER MISMATCH"))
    ok = ok and r
if not ok and sys.argv[4]:
    # the first traced step (every 16th) where the two differ
    t = dump(sys.argv[4])[:208]
    t = [t[i] | (t[i + 1] << 8) for i in range(0, len(t) - 1, 2)]
    tb, ts = (int(os.environ.get("TRACE_BASE", "0")),
              int(os.environ.get("TRACE_SHIFT", "4")))
    # a render check build traces its render hash (game64.c trace)
    env = dict(os.environ)
    if "rchk" in sys.argv[2]:
        env["RCHK_TRACE"] = "1"
    ht = subprocess.run(["./game_main_host"] + sys.argv[3].split()
                        + ["trace", str(tb), str(ts)],
                        capture_output=True, text=True, env=env).stdout.split("\n")
    for line in ht:
        f = line.split()
        if len(f) == 3 and f[0] == "trace":
            i = (int(f[1]) - tb) >> ts
            if i < len(t) and t[i] != int(f[2], 16):
                print("first difference at step %s (C64 %04X, host %s)"
                      % (f[1], t[i], f[2]))
                break
sys.exit(0 if ok else 1)
PY
