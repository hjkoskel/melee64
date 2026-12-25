;
;  unlzb_host.s - game/unlzb.inc alone at $B200, for tools/unlzbcheck.py
;  (make unlzbcheck): the resident block's zero page (game/res_c64.s),
;  the input all there (unp_page: Y = 0), a BRK at the end.
;
src     = $FB
dst     = $FD
cp      = $F9
lenlo   = $F7
lenhi   = $F8
tok     = $02
lit     = $13
        .segment "CODE"
        .include "unlzb.inc"
        brk                         ; (unp_done)
unp_page:
        ldy #0
        rts
