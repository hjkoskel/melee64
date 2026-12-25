; ssr_c64.s - game/ssr64.c's drawing in assembler for SOLARSYS: the IP
; groups' icons (ssr_icon_xor) and the star background's modulo (below).
;
; The icon's 8 rows of 2 bytes at ic_p XORed in at x ic_x (its left), on
; the screen rows SSR_Y (ic_y + r) = (7 ic_y + 7 r) >> 3, the rows that
; fall on one screen row ORed together first.  All of it in the window
; (x SSR_X0..WIN_X1 - 16, ic_y 0..221: the screen rows 0..199): each
; screen row by bm_xor_core; otherwise by bm_xor_row, which clips (its
; clip: the window, ssr64.c's groups).  The same pixels either way.

        .export _ssr_icon_xor
        .import _ic_x, _ic_y, _ic_p
        .import _bm_xor_core, _bm_xor_row, _bm_dx, _bm_dy, _bm_l0, _bm_l1
        .import pushax

SSR_X0  = 3                         ; game/ipdraw64.h
SS_W    = 242                       ; game/ss64.h
WIN_X1  = SSR_X0 + SS_W

        .segment "TOPBSS"           ; (no room in BSS: prg.cfg)
y7:     .res 2                      ; 7 ic_y + 7 r (16 bits, as the C)
sy:     .res 2                      ; its screen row
ly:     .res 2                      ; the screen row of the rows ORed
slow:   .res 1                      ; not all of it in the window
row:    .res 1                      ; the next row's offset

        .code
_ssr_icon_xor:
        lda _ic_p
        sta get+1
        lda _ic_p+1
        sta get+2
        ldx #1
        lda _ic_x+1
        bne @s
        lda _ic_x
        sta _bm_dx
        cmp #SSR_X0
        bcc @s
        cmp #WIN_X1 - 15
        bcs @s
        lda _ic_y+1
        bne @s
        lda _ic_y
        cmp #222
        bcs @s
        dex
@s:     stx slow
        lda _ic_y                   ; y7 = 8 y - y
        sta y7
        lda _ic_y+1
        sta y7+1
        ldx #3
@x8:    asl y7
        rol y7+1
        dex
        bne @x8
        lda y7
        sec
        sbc _ic_y
        sta y7
        lda y7+1
        sbc _ic_y+1
        sta y7+1
        lda #0
        sta _bm_l0
        sta _bm_l1
        sta row
@row:   lda y7                      ; sy = y7 >> 3 (arithmetic)
        sta sy
        lda y7+1
        ldx #3
@sr:    cmp #$80
        ror a
        ror sy
        dex
        bne @sr
        sta sy+1
        ldy row
        beq @first
        lda sy                      ; a new screen row: the one before out
        cmp ly
        bne @flush
        lda sy+1
        cmp ly+1
        beq @first
@flush: jsr out
@first: lda sy
        sta ly
        lda sy+1
        sta ly+1
        ldy row
        jsr get
        ora _bm_l0
        sta _bm_l0
        jsr get
        ora _bm_l1
        sta _bm_l1
        sty row
        lda y7
        clc
        adc #7
        sta y7
        bcc @n
        inc y7+1
@n:     cpy #16
        bne @row
; the rows ORed (bm_l0 left, bm_l1) out on screen row ly, then none
out:    lda slow
        bne @clip
        lda ly
        sta _bm_dy
        jsr _bm_xor_core
        jmp @z
@clip:  lda _ic_x
        ldx _ic_x+1
        jsr pushax
        lda ly
        ldx ly+1
        jsr pushax
        lda _bm_l1
        ldx _bm_l0
        jsr _bm_xor_row
@z:     lda #0
        sta _bm_l0
        sta _bm_l1
        rts

get:    lda $FFFF,y                 ; (ic_p)
        iny
        rts

; ---------------------------------------------------------------------------
; ssr64.c's star background: v % d for a divisor d (ssr_mod_d) of
; 128 .. 255, the quotient below 512 (cc65's 16-bit division is slower):
; d << k taken off for k = 8 .. 0.
;
;  ph_u16 __fastcall__ ssr_mod (ph_u16 v);
        .export _ssr_mod, _ssr_mod_d

        .segment "TOPBSS"
_ssr_mod_d:
        .res 1
dk:     .res 2                      ; d << k

        .code
_ssr_mod:
        ldy _ssr_mod_d              ; d << 8
        sty dk+1
        ldy #0
        sty dk
        ldy #9
@k:     cpx dk+1                    ; v >= d << k?
        bcc @n
        bne @s
        cmp dk
        bcc @n
@s:     sbc dk                      ; (C set)
        pha
        txa
        sbc dk+1
        tax
        pla
@n:     lsr dk+1
        ror dk
        dey
        bne @k
        rts
