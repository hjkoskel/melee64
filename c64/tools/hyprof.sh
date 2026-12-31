#!/bin/sh
# hyprof.sh - where HYPER's time goes: a sampling profile (tools/viceprof.py)
# of one segment of the simulation check, flown again and again
# (HY_ONESEG=SEG, HY_LOOP; 1 is the flight from Sol to a star), in VICE
# (PAL, warp, its remote monitor on HY_PORT, by default a free port).  The build
# has a debug file for the static functions; main_hyper.c is touched
# before and after, so the next build is the plain one again.
#
# usage: tools/hyprof.sh [SEG [SAMPLES]]   (run from c64/)
SEG=${1:-1}
N=${2:-3000}
PORT=${HY_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)

touch game/main_hyper.c
make uqm64_h.d81 "HY_XFLAGS=-g -Wl --dbgfile,hyper_t.dbg -DHY_LOOP -DHY_ONESEG=$SEG" \
    >/dev/null || exit 1
touch game/main_hyper.c
x64sc -pal -default -warp +sound -drive8type 1581 -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart uqm64_h.d81 >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT
sleep 25                            # (booted and flying)
python3 tools/viceprof.py hyper_t.dbg $PORT $N
