;
;  oval_host.s - game/bm_c64.s's ovals alone, for tools/ovalcheck.py
;  (make ovalcheck; tools/oval_host.cfg): bitmap64.c's globals at fixed
;  places, the bitmap at $E000 and its colours at $C000 as on the C64.
;  At $1000 bm_oval's walk (bm_oval_core, then bm_oval_large: only the
;  steps that may show), at $1008 the whole walk (bm_oval_core, then
;  bm_oval_run to the end), each ending in a BRK.
;
        .export _bm_prio, _bm_fgs, _bm_pr, _bm_cx, _bm_cy, _bm_rx, _bm_frac
        .export _bm_lx, _bm_ly, _bm_l0, _bm_l1
        .export _bm_gx, _bm_gy, _bm_tx, _bm_ts, _bm_dx, _bm_dy
        .export _bm_x0, _bm_x1, _tiny64
        .exportzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4, sreg
        .import _bm_oval_core, _bm_oval_large, _bm_oval_run, _bm_ostop
ptr1    = $02
ptr2    = $04
ptr3    = $06
ptr4    = $08
tmp1    = $0A
tmp2    = $0B
tmp3    = $0C
tmp4    = $0D
sreg    = $0E                       ; (2 bytes)
_bm_prio = $0200                    ; (1000 bytes; tools/ovalcheck.py)
_bm_fgs  = $0600
_bm_pr   = $0601
_bm_cx   = $0602
_bm_cy   = $0604
_bm_rx   = $0606
_bm_frac = $0608
_bm_lx   = $0609
_bm_ly   = $060A
_bm_l0   = $060B
_bm_l1   = $060C
_bm_gx   = $060D
_bm_gy   = $060F
_bm_tx   = $0610
_bm_ts   = $0612
_bm_dx   = $0614
_bm_dy   = $0615
_bm_x0   = $0616
_bm_x1   = $0618
_tiny64  = $0700

        .segment "STARTUP"
        jsr _bm_oval_core           ; $1000: bm_oval's
        jsr _bm_oval_large
        brk
        nop
        nop
        jsr _bm_oval_core           ; $1008: the whole walk
        lda #$FF
        sta _bm_ostop
        sta _bm_ostop+1
        jsr _bm_oval_run
        brk
