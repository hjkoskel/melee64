; ssr_c64.s - SOLARSYS's helpers in assembler: game/ssr64.c's IP groups'
; icons (ssr_icon_xor) and star background's modulo (ssr_mod), and
; game/ss64.c's collision boxes (ss_box), below.
;
; The icon's 8 rows of 2 bytes at ic_p XORed in at x ic_x (its left), on
; the screen rows SSR_Y (ic_y + r) = (7 ic_y + 7 r) >> 3, the rows that
; fall on one screen row ORed together first: with m = (7 ic_y) & 7 the
; rows go on consecutive screen rows from (7 ic_y) >> 3, rows m and m + 1
; on one (m < 7; 7 ic_y does not wrap: the groups' places are within
; about 2,000 of the view).  All of it in the window (x SSR_X0..WIN_X1 -
; 16, ic_y 0..221: the screen rows 0..199): straight into the bitmap,
; its address stepped row by row, each row shifted right by x & 7 (left
; by 8 - (x & 7) past 4); otherwise each row by bm_xor_row, which clips
; (its clip: the window, ssr64.c's groups).  The same pixels either way.

        .export _ssr_icon_xor
        .import _ic_x, _ic_y, _ic_p
        .import _bm_xor_row, row_bm_lo, row_bm_hi
        .import pushax
        .importzp ptr3, tmp1, tmp2, tmp3

SSR_X0  = 3                         ; game/ipdraw64.h
SS_W    = 242                       ; game/ss64.h
BM_HEIGHT = 200                     ; game/bitmap64.h
WIN_X1  = SSR_X0 + SS_W

        .segment "TOPBSS"           ; (no room in BSS: prg.cfg)
y7:     .res 2                      ; 7 ic_y (16 bits, as the C)
sy:     .res 2                      ; the screen row
clip:   .res 1                      ; not all of it in the window
cl:     .res 1                      ; the line in the cell (in the window)
k:      .res 1                      ; x & 7
m2:     .res 1                      ; 2 m (rows m, m + 1 ORed; $FF: none)
xs:     .res 1                      ; the next row's offset

        .code
; the bytes b0 b1 b2 (tmp2 tmp3 tmp1); in the window at ptr3, ptr3 + 8,
; ptr3 + 16
_ssr_icon_xor:
        lda _ic_p                   ; the rows' bytes: fs0, fs2 left,
        sta @fs0+1                  ; fs1, fs3 right
        sta @fs2+1
        ldx _ic_p+1
        stx @fs0+2
        stx @fs2+2
        clc
        adc #1
        sta @fs1+1
        sta @fs3+1
        bcc :+
        inx
:       stx @fs1+2
        stx @fs3+2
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
        sta sy
        lda y7+1
        sbc _ic_y+1
        ldx #3                      ; sy = y7 >> 3 (arithmetic)
@sr:    cmp #$80
        ror a
        ror sy
        dex
        bne @sr
        sta sy+1
        lda y7                      ; m
        and #7
        asl a
        cmp #14
        bne :+
        lda #$FF                    ; (m = 7: none ORed)
:       sta m2
        ldx #1                      ; in the window?
        lda _ic_x+1
        bne @c
        lda _ic_x
        cmp #SSR_X0
        bcc @c
        cmp #WIN_X1 - 15
        bcs @c
        lda _ic_y+1
        bne @c
        lda _ic_y
        cmp #222
        bcs @c
        dex
        lda sy                      ; the address: sy's row, x & $F8 on
        and #7
        sta cl
        lda sy
        lsr a
        lsr a
        lsr a
        tay
        lda cl
        clc
        adc row_bm_lo,y
        sta ptr3
        lda row_bm_hi,y
        adc #0
        sta ptr3+1
        lda _ic_x
        and #7
        sta k
        lda _ic_x
        and #$F8
        clc
        adc ptr3
        sta ptr3
        bcc @c
        inc ptr3+1
@c:     stx clip
        txa
        beq @go
        lda _ic_x+1                 ; all of it out of the clip (groups':
        bmi @xn                     ; SSR_X0, 0, WIN_X1, BM_HEIGHT): none
        bne @none                   ; (x >= WIN_X1)
        lda _ic_x
        cmp #WIN_X1
        bcs @none
        bcc @y
@xn:    lda _ic_x                   ; x + 15 < SSR_X0
        clc
        adc #15 - SSR_X0
        lda _ic_x+1
        adc #0
        bmi @none
@y:     lda sy+1                    ; the 8 rows from sy: sy >= BM_HEIGHT,
        bmi @yn                     ; sy + 7 < 0
        bne @none
        lda sy
        cmp #BM_HEIGHT
        bcs @none
        bcc @go
@yn:    lda sy
        clc
        adc #7
        lda sy+1
        adc #0
        bpl @go
@none:  rts
@go:    ldx #0
@row:
@fs0:   lda $FFFF,x                 ; (ic_p)
        sta tmp2
@fs1:   lda $FFFF,x                 ; (ic_p + 1)
        sta tmp3
        cpx m2
        bne @one
        inx                         ; rows m, m + 1 ORed
        inx
@fs2:   lda $FFFF,x
        ora tmp2
        sta tmp2
@fs3:   lda $FFFF,x
        ora tmp3
        sta tmp3
@one:   inx
        inx
        stx xs
        lda clip
        beq @in
        lda _ic_x                   ; clipped: bm_xor_row (x, sy, b0 b1)
        ldx _ic_x+1
        jsr pushax
        lda sy
        ldx sy+1
        jsr pushax
        lda tmp3
        ldx tmp2
        jsr _bm_xor_row
        inc sy
        bne @nx
        inc sy+1
        jmp @nx
@in:    lda #0
        sta tmp1
        ldy k
        beq @put
        cpy #5
        bcs @left
        lda tmp3                    ; right by k: b0 b1 b2 >>= k
@rs:    lsr tmp2
        ror a
        ror tmp1
        dey
        bne @rs
        sta tmp3
        jmp @put
@left:  lda tmp3                    ; left by 8 - k: 0 b0 b1 <<= 8 - k
        sta tmp1
        lda tmp2
        ldx #0
        stx tmp2
@ls:    asl tmp1
        rol a
        rol tmp2
        iny
        cpy #8
        bne @ls
        sta tmp3
@put:   ldy #0
        lda (ptr3),y
        eor tmp2
        sta (ptr3),y
        lda tmp3
        beq :+
        ldy #8
        eor (ptr3),y
        sta (ptr3),y
:       lda tmp1
        beq :+
        ldy #16
        eor (ptr3),y
        sta (ptr3),y
:       inc cl                      ; the next screen row
        lda cl
        cmp #8
        bne @inc
        lda #0                      ; the next cell row: + 320 - 7
        sta cl
        lda ptr3
        clc
        adc #<313
        sta ptr3
        lda ptr3+1
        adc #>313
        sta ptr3+1
        jmp @nx
@inc:   inc ptr3
        bne @nx
        inc ptr3+1
@nx:    ldx xs
        cpx #16
        bcs @done
        jmp @row
@done:  rts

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

; ---------------------------------------------------------------------------
; ss64.c's ss_box (its C is the host's): frame si_f0 at si_x0, si_y0 and
; si_f1 at si_x1, si_y1 (the hot spots); 0 if their boxes do not overlap
; (first: hot spots more than FAR apart on an axis); else 1, si_x0 ..
; si_y1 the frames' top left corners and si_l <= x < si_r, si_t <= y <
; si_b the overlap.  Signed 16 bits, as the C.  X = 0: x, 2: y (the
; variables interleaved).
;
;  ph_u8 ss_box (void);
        .export _ss_box, _si_f0, _si_f1, _si_x0, _si_y0, _si_x1, _si_y1
        .export _si_l, _si_t, _si_r, _si_b
        .import _ip_frame_hx, _ip_frame_hy, _ip_frame_w, _ip_frame_h
        .importzp ptr1, ptr2, tmp1, tmp2

FAR     = 80                        ; (ss64.c's)

        .segment "TOPBSS"
_si_x0: .res 2
_si_y0: .res 2
_si_x1: .res 2
_si_y1: .res 2
_si_l:  .res 2
_si_t:  .res 2
_si_r:  .res 2
_si_b:  .res 2
_si_f0: .res 1
_si_f1: .res 1

        .rodata
hot:    .addr _ip_frame_hx, _ip_frame_hy
size:   .addr _ip_frame_w, _ip_frame_h

        .code
_ss_box:
        ldx #2
@far:   lda _si_x0,x                ; (u16) (v0 - v1 + FAR) > 2 FAR: 0
        sec
        sbc _si_x1,x
        tay
        lda _si_x0+1,x
        sbc _si_x1+1,x
        sta tmp1
        tya
        clc
        adc #FAR
        tay
        lda tmp1
        adc #0
        bne @far0
        cpy #2 * FAR + 1
        bcs @far0
        dex
        dex
        bpl @far
        ldx #2
        bne @box                    ; (always)
@far0:  lda #0
        tax
        rts
@box:   lda hot,x
        sta ptr1
        lda hot+1,x
        sta ptr1+1
        lda size,x
        sta ptr2
        lda size+1,x
        sta ptr2+1
        ldy _si_f0                  ; v0 -= hot[f0]
        lda _si_x0,x
        sec
        sbc (ptr1),y
        sta _si_x0,x
        bcs :+
        dec _si_x0+1,x
:       ldy _si_f1                  ; v1 -= hot[f1]
        lda _si_x1,x
        sec
        sbc (ptr1),y
        sta _si_x1,x
        bcs :+
        dec _si_x1+1,x
:       lda _si_x0,x                ; lo = max (v0, v1)
        cmp _si_x1,x
        lda _si_x0+1,x
        sbc _si_x1+1,x
        bvc :+
        eor #$80
:       bmi @v1
        lda _si_x0,x
        sta _si_l,x
        lda _si_x0+1,x
        jmp @lo
@v1:    lda _si_x1,x
        sta _si_l,x
        lda _si_x1+1,x
@lo:    sta _si_l+1,x
        ldy _si_f0                  ; hi = v0 + size[f0]
        lda _si_x0,x
        clc
        adc (ptr2),y
        sta _si_r,x
        lda _si_x0+1,x
        adc #0
        sta _si_r+1,x
        ldy _si_f1                  ; e = v1 + size[f1]
        lda _si_x1,x
        clc
        adc (ptr2),y
        sta tmp1
        lda _si_x1+1,x
        adc #0
        sta tmp2
        lda tmp1                    ; e < hi: hi = e
        cmp _si_r,x
        lda tmp2
        sbc _si_r+1,x
        bvc :+
        eor #$80
:       bpl :+
        lda tmp1
        sta _si_r,x
        lda tmp2
        sta _si_r+1,x
:       lda _si_l,x                 ; lo >= hi: 0
        cmp _si_r,x
        lda _si_l+1,x
        sbc _si_r+1,x
        bvc :+
        eor #$80
:       bmi @next
        lda #0
        tax
        rts
@next:  dex
        dex
        bmi @yes
        jmp @box
@yes:   lda #1
        ldx #0
        rts
