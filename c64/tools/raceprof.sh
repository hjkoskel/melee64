#!/bin/sh
# Phase profile of one race: CPU-vs-CPU mirror fleets of ship type $1
# (0..24, ships64.c order), $2 steps (default 600), with the phase timers;
# $3: the other side's type instead of a mirror match
# (run from c64/; needs VICE; RP_FLAGS: more cl65 options, such as
# "--asm-define DIGI_OFF" to compare without the digitized sounds).
# The checksum is not compared: the host bench plays other fleets.
# No loading pictures (MELEE64_NOPIC): the phase timers need the room.
T=${1:?ship type}
N=${2:-600}
T2=${3:+-DGAME_BENCH_TYPE2=$3}
P=melee64_rprof
G=game
SRC="$G/battle64.c $G/physics64.c $G/weapons64.c $G/ai64.c $G/ships64.c
 $G/menu64.c $G/render64.c $G/sound64.c $G/game64.c $G/race64.c $G/music64.c $G/text64.c
 $G/input_c64.c display_c64.c $G/main_c64.c $G/render_c64.s $G/move_c64.s
 $G/coll_c64.s $G/math_c64.s $G/sqrt_c64.s $G/phys_c64.s $G/stack_c64.s $G/irq_c64.s $G/disk_c64.s
 $G/music_c64.s $G/keys_c64.s $G/sound_c64.s $G/digi_c64.s $G/text_c64.s $G/perf_c64.s"
rm -f $P.prg
sh tools/cl65.sh -t c64 -C melee64.cfg -Ors -I. -m $P.map -Ln $P.lbl -DMELEE64_PERF \
    -DMELEE64_RBENCH=1 -DMELEE64_NOPIC -DGAME_BENCH_TYPE=$T $T2 -DGAME_BENCH_STEPS=$N $RP_FLAGS \
    -o $P.prg $SRC 2>&1 | grep -v "Warning: Control reaches"
rm -f game/*.o *.o
[ -f $P.prg ] || { echo "raceprof: the build failed" >&2; exit 1; }
sh tools/mkovl.sh $P.lbl ovl_rprof >/dev/null
python3 tools/pack.py $P.prg ${P}p.prg >/dev/null
sh tools/mkd64.sh ${P}p.prg ovl_rprof $P.d64 >/dev/null
[ -n "$RP_NORUN" ] && exit 0
sh tools/vicebench.sh $P.prg $P.lbl "bench race1" $P.d64 | grep -v "checksum\|MISMATCH\|first difference"
