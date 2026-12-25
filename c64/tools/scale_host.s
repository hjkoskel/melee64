;
;  scale_host.s - game/scale_c64.s alone at $B200, for tools/scalecheck.py
;  (make scalecheck): its zero page and ss_shift at fixed places, a JSR
;  to it and a BRK.
;
SCALE_HOST = 1
ptr1      = $02
ptr2      = $04
tmp1      = $06
tmp2      = $07
_ss_shift = $08                     ; (tools/scalecheck.py)
        .segment "CODE"
        jsr _ss_scale7
        brk
        .include "scale_c64.s"
