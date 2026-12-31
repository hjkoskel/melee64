#!/bin/sh
# vicesys.sh - the solar system generator's check in VICE (PAL, warp):
# systest.prg (tools/sysoracle/systest64.c) makes the records of a new
# game's 502 stars with cc65's build of game/sysgen64.c and sysspec64.c,
# both modes; their CRCs are read over the remote monitor and compared
# with the host's (./sysport, ./sysport -s).  A match means the C64
# generates every system, every world's orbit and nodes as the host (as
# UQM: make syscheck).  Then the speed: the cycles of entering a system
# (sys_load) and of all its worlds' orbits (the record).
#
# usage: tools/vicesys.sh PRG SYSPORT   (run from c64/)
PRG=$1
SYSPORT=$2
PORT=${SYS_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)
END=$(printf '%04x' $((0xF000 + 4 + 8 * 502 - 1)))

T=$(mktemp -d)
x64sc -pal -default -warp +sound -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$PRG" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null; rm -rf "$T"' EXIT

i=0
OUT=""
T0=$(date +%s)
while [ $i -lt ${SYS_TRIES:-600} ]; do
    sleep 3
    i=$((i + 1))
    R=$(printf 'm f000 f001\nx\n' | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:f000  53 59"*)
            OUT=$(printf 'm f000 %s\nx\n' "$END" \
                  | timeout 10 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
            break ;;
    esac
done
[ -n "$OUT" ] || { echo "vicesys: the C64 run did not finish"; exit 1; }
echo "vicesys: done after $(( $(date +%s) - T0 )) s (warp)"

printf '%s\n' "$OUT" > "$T/c64"
"$SYSPORT" > "$T/host"
"$SYSPORT" -s | tail -1 > "$T/host_s"
python3 - "$T" <<'PY'
import os, re, sys

t = sys.argv[1]
b = []
for m in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)",
                     open(os.path.join(t, "c64")).read()):
    b += [int(x, 16) for x in m.group(1).split()]
host = [int(m.group(1), 16)
        for m in re.finditer(r"^star \d+: .* crc ([0-9a-f]{4})$",
                             open(os.path.join(t, "host")).read(), re.M)]
host_s = int(open(os.path.join(t, "host_s")).read().split()[1], 16)
n = 502
ok = len(b) >= 4 + 8 * n and len(host) == n
bad = []
load, full = [], []
for k in range(n if ok else 0):
    o = 4 + 8 * k
    if (b[o] | b[o + 1] << 8) != host[k]:
        bad.append(k)
    load.append((b[o + 2] | b[o + 3] << 8 | b[o + 4] << 16) * 256)
    full.append((b[o + 5] | b[o + 6] << 8 | b[o + 7] << 16) * 256)
all_s = b[2] | b[3] << 8 if ok else -1
ok = ok and not bad and all_s == host_s
print("vicesys: the ships destroyed: %d of %d records as the host's%s"
      % (n - len(bad), n, " (first different: star %d)" % bad[0] if bad else ""))
print("vicesys: the ships surviving: all %04x, host %04x" % (all_s, host_s))
if load:
    hz = 985248.0
    kl, kf = load.index(max(load)), full.index(max(full))
    print("vicesys: entering a system: %.2f s on average, %.2f s the slowest"
          " (star %d)" % (sum(load) / n / hz, load[kl] / hz, kl))
    print("vicesys: every world's orbit too: %.2f s on average, %.2f s the"
          " slowest (star %d)" % (sum(full) / n / hz, full[kf] / hz, kf))
print("vicesys: " + ("the C64 generates as the host" if ok else "FAILED"))
sys.exit(0 if ok else 1)
PY
