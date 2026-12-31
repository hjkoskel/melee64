#!/bin/sh
# vicerand.sh - game/rand_c64.s against TFB_Random's C: randtest.prg
# (tools/sysoracle/randtest64.c) stores 'R' 'N' and its CRC at $C000;
# read over the remote monitor, compared with the host's randtest.
#
# usage: tools/vicerand.sh PRG RANDTEST   (run from c64/)
PRG=$1
PORT=${SYS_PORT:-$(python3 tools/freeport.py)}   # (a port of its own: tools/freeport.py)

x64sc -pal -default -warp +sound -remotemonitor \
      -remotemonitoraddress ip4://127.0.0.1:$PORT \
      -autostart "$PRG" >/dev/null 2>&1 &
VPID=$!
trap 'kill $VPID 2>/dev/null; wait $VPID 2>/dev/null' EXIT

i=0
while [ $i -lt 60 ]; do
    sleep 3
    i=$((i + 1))
    R=$(printf 'm c000 c003\nx\n' | timeout 5 nc -q 1 127.0.0.1 $PORT 2>/dev/null)
    case "$R" in
        *">C:c000  52 4e"*)
            C=$(printf '%s\n' "$R" | sed -n 's/.*>C:c000  52 4e \([0-9a-f][0-9a-f]\) \([0-9a-f][0-9a-f]\).*/\2\1/p')
            H=$("$2" | awk '{ print $2 }')
            echo "vicerand: C64 $C, host $H"
            [ "$C" = "$H" ] && { echo "vicerand: the step is the C's"; exit 0; }
            echo "vicerand: FAILED"
            exit 1 ;;
    esac
done
echo "vicerand: the C64 run did not finish"
exit 1
