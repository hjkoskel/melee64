;
;  lnd_host.s - game/lnd_c64.s alone, for tools/lndcheck.py (make
;  lndcheck; tools/lnd_host.cfg): its imports at fixed places, the map
;  at $4000, TFB_Random's number from $10..$13; at $1000 calls, 8 bytes
;  apart, each with A and X from $08, $09, then a BRK.
;
        .export _ld_map, _ld_lev, _lnd_obj_pool, _lnd, _lnd_w, _TFB_Random
        .export popax, popa
        .exportzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4, sreg
        .import _ld_copy, _lnd_rel_x, _bm_set, _bm_meets, _rand_mod
        .import _lnd_at, _lnd_at_init, _bm_near, _node_scan, _obj_step
ptr1          = $02
ptr2          = $04
tmp1          = $06
tmp2          = $07
tmp3          = $0A
tmp4          = $0B
sreg          = $0C                 ; (2 bytes)
_ld_map       = $4000               ; (tools/lndcheck.py)
_ld_lev       = $5400
_lnd          = $5800               ; (lnd.x at LND_X)
_lnd_w        = $5A00
_lnd_obj_pool = $6000

        .segment "STARTUP"
.macro  call f
        lda $08
        ldx $09
        jsr f
        brk
.endmacro
        call _ld_copy               ; $1000
        call _lnd_rel_x             ; $1008
        call _bm_set                ; $1010
        call _bm_meets              ; $1018
        call _rand_mod              ; $1020
        call _lnd_at                ; $1028
        call _lnd_at_init           ; $1030
        call _bm_near               ; $1038
        call _node_scan             ; $1040
        call _obj_step              ; $1048

_TFB_Random:
        lda $12
        sta sreg
        lda $13
        sta sreg + 1
        lda $10
        ldx $11
        rts
popax:
popa:   brk
