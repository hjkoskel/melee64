#!/bin/sh
# vicelandall.sh - the lander's check on every world type
# (C64FULLUQMPORT.md §7.8, make vice-lander-all): for the first world of
# each of the 50 types that test_lander lands on, the check disk is made
# with that world's hand-over (make uqm64_l.d81 LND_WORLD=...) and
# tools/vicelander.py compares the C64's landing with the host's.  One
# VICE at a time (each on a free port, or CAMP_PORT).  About 10 s a world (warp).
#
# usage: tools/vicelandall.sh   (in c64/; exit 1 if any world differs)
fails=0
n=0
for w in $(./test_lander | sed -n -E \
        's/^star +([0-9]+) planet +([0-9]+) moon +(-?[0-9]+) type +([0-9]+).*/\1,\2,\3,\4/p')
do
    set -- $(echo "$w" | tr ',' ' ')
    n=$((n + 1))
    if ! make uqm64_l.d81 LND_WORLD="$1 $2 $3" > /dev/null 2>&1; then
        echo "vicelandall: type $4 ($1 $2 $3): the build failed"
        fails=$((fails + 1))
        continue
    fi
    r=$(${PYTHON:-python3} -u tools/vicelander.py uqm64_l.d81 lander_t.lbl \
            ./test_lander $1 $2 $3 2>&1 | tail -1)
    echo "vicelandall: type $4 ($1 $2 $3): $r"
    case "$r" in
        *"all match"*) ;;
        *) fails=$((fails + 1)) ;;
    esac
done
echo "vicelandall: $n worlds, $fails differ"
[ $fails -eq 0 ] && [ $n -eq 50 ]
