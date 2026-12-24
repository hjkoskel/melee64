#!/bin/sh
# mkcommsrc.sh - UQM's dialogue scripts (uqm/src/uqm/comm/<dir>/) copied
# for the port (C64FULLUQMPORT.md §7.9): OUT/<dir>/ gets each script's
# .c, strings.h and resinst.h, and OUT/commall.h names game/commshim's
# comm64.h, so the scripts compile as they are, against the shim (with
# -I game/commshim -I .), for cc65 and the host (tools/commwalk.c).
#
# The few changes (sed): no speech, so speechVolumeScale's float tests
# (cc65 has no floats) are the subtitles' answers; melnorm.c's copies of
# the SIS state as a whole are calls (comm_sis_get, comm_sis_put); a
# parameter named Response (spathic.c), the macro's name, is R (cc65's
# preprocessor expands it); the animations' masks past bit 15 are long
# (cc65's int has 16 bits).
#
# usage: tools/mkcommsrc.sh UQM_COMM_DIR OUT
set -e
SRC=$1
OUT=$2
mkdir -p $OUT
printf '/* (tools/mkcommsrc.sh) */\n#include "comm64.h"\n' > $OUT/commall.h
for d in $SRC/*/; do
    r=$(basename $d)
    mkdir -p $OUT/$r
    for f in $d*.c $d*.h; do
        sed -e 's/speechVolumeScale == 0\.0f/1/g' \
            -e 's/speechVolumeScale > 0\.0f/0/g' \
            -e 's/GlobData\.SIS_state = SIS_copy;/comm_sis_put (\&SIS_copy);/' \
            -e 's/SIS_copy = GlobData\.SIS_state;/comm_sis_get (\&SIS_copy);/' \
            -e 's/RESPONSE_REF Response)/RESPONSE_REF R)/' \
            -e 's/PLAYER_SAID (Response,/PLAYER_SAID (R,/g' \
            -e 's/(1 << \(1[6-9]\))/(1L << \1)/g' \
            -e 's/(1 << \([23][0-9]\))/(1L << \1)/g' \
            $f > $OUT/$r/$(basename $f)
    done
done
