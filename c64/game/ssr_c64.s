; ssr_c64.s - SOLARSYS's helpers in assembler: game/ssr64.c's IP groups'
; icons (ssr_icon_xor) and star background's pieces (ssr_stars), and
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
; ipdraw64.c's ip_stamp (its C is the host's): frame f's pixels with its
; hot spot at x, y (the window's), in colour fg at priority prio: each
; row on its screen row (the 7/8: a row drawn once; PRIO_STAR's both of
; two rows on one) in bm_y0..bm_y1 - 1, each pixel in bm_x0..bm_x1 - 1
; and below 256 (the columns c_lo..c_hi - 1, made once; the clip's
; once for all the pieces), a cell's colour
; its priority's (bitmap64.c's bm_odot_core; PRIO_STAR's
; bm_star_dot_core: the pixel always), a row's pointers made once
; (game/bm_c64.s bm_orow).  1-byte rows of up to 16 kept for the frame
; drawn next (the masks under the I/O: io_c64.s).
;
; ssr64.c's star_background's pieces (ssr_stars): the 16 kinds of junk
; (frames IPF_JUNK + k), 5 of each of the first 8 in dark grey, 30 of
; each of the rest in grey, each at (TFB_Random's low word % SS_W, its
; high word % SS_H), stamped at PRIO_STAR.
;
;  void ip_stamp (ph_u8 f, ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio);
;  void ssr_stars (void);
        .export _ip_stamp, _ssr_stars
        .import _TFB_Random, _ip_mask_byte, _ip_mask_row, incsp6
        .import _ip_frame_off, _ip_frame_w, _ip_frame_h
        .import _ip_frame_hx, _ip_frame_hy
        .import _bm_x0, _bm_x1, _bm_y0, _bm_y1, _bm_fgs, _bm_pr
        .import bm_orow, bm_opt, bm_spt, bitt
        .importzp sreg, sp, ptr4

IPF_JUNK = 50                       ; data/ip64.h
SS_H    = 227                       ; game/ss64.h
C_DGREY = 11                        ; game/text64.h
C_GREY  = 12

        .bss
md:     .res 1                      ; (mod) d
ml:     .res 1                      ;   v's low byte, shifted out
st_k:   .res 1                      ; (ssr_stars) the kind (0..15)
st_one: .res 1                      ;   1 pixel: its mask byte | 1; else 0
st_n:   .res 1                      ;   its pieces left
st_hi:  .res 2                      ;   the random number's high word
st_f:   .res 1                      ; the frame
st_x0:  .res 2                      ; its left (the screen's x), top (the
st_y0:  .res 2                      ;   window's y)
st_w:   .res 1                      ; its width, height, bytes a row
st_h:   .res 1
st_bpr: .res 1
st_off: .res 2                      ; the row's mask
st_r:   .res 1                      ; the row
st_t:   .res 2                      ; its screen row
st_py:  .res 2                      ; the last drawn
st_bx0: .res 2                      ; the clip's columns below 256
st_bx1: .res 2
st_lo:  .res 1                      ; the columns drawn: c_lo .. c_hi - 1
st_hi8: .res 1
st_c:   .res 1                      ; the column
st_mb:  .res 8                      ; the row's mask bytes
st_cf:  .res 1                      ; the kept frame + 1 (0: none)
st_cr:  .res 16                     ;   its rows
tmp:    .res 2

        .code
; v % d for v A/X (16 bits), d Y (128..255): A (X 0).  v's high byte
; less d if not below it (below 2d: the remainder), then its low byte's
; 8 bits brought in, d taken off each time it fits (the remainder below
; d, so twice it plus a bit below 2d: once at most; past 8 bits, always)
mod:    sty md
        sta ml
        txa
        cmp md
        bcc :+
        sbc md
:       ldx #8
@bit:   asl ml
        rol a
        bcs @sub
        cmp md
        bcc @next
@sub:   sbc md                      ; (C set)
@next:  dex
        bne @bit
        rts

_ip_stamp:
        sta _bm_pr                  ; prio
        ldy #0
        lda (sp),y                  ; fg
        asl a
        asl a
        asl a
        asl a
        sta _bm_fgs
        ldy #5
        lda (sp),y
        sta st_f
        tax
        ldy #3                      ; x0 = x - hx + SSR_X0
        lda (sp),y
        clc
        adc #SSR_X0
        sta st_x0
        iny
        lda (sp),y
        adc #0
        sta st_x0+1
        lda st_x0
        sec
        sbc _ip_frame_hx,x
        sta st_x0
        bcs :+
        dec st_x0+1
:       ldy #1                      ; y0 = y - hy
        lda (sp),y
        sec
        sbc _ip_frame_hy,x
        sta st_y0
        iny
        lda (sp),y
        sbc #0
        sta st_y0+1
        jsr bounds
        jsr stamp
        jmp incsp6

; the clip's columns below 256: bx0 = max (bm_x0, 0), bx1 = min (bm_x1,
; 256)
bounds: lda _bm_x0+1
        bpl :+
        lda #0
        sta st_bx0
        sta st_bx0+1
        beq @x1                     ; (always)
:       sta st_bx0+1
        lda _bm_x0
        sta st_bx0
@x1:    lda _bm_x1                  ; bm_x1 < 256?
        cmp #<256
        lda _bm_x1+1
        sbc #>256
        bvc :+
        eor #$80
:       bmi :+
        lda #<256
        sta st_bx1
        lda #>256
        sta st_bx1+1
        rts
:       lda _bm_x1
        sta st_bx1
        lda _bm_x1+1
        sta st_bx1+1
        rts

; st_f at st_x0, st_y0 (bm_fgs, bm_pr set)
stamp:  ldx st_f
        lda _ip_frame_w,x
        sta st_w
        clc
        adc #7
        lsr a
        lsr a
        lsr a
        sta st_bpr
        lda _ip_frame_h,x
        sta st_h
        txa
        asl a
        tax
        lda _ip_frame_off,x
        sta st_off
        lda _ip_frame_off+1,x
        sta st_off+1
        ; the columns: c_lo = bx0 - x0, c_hi = bx1 - x0, clamped to 0 .. w
        lda st_bx0
        ldx st_bx0+1
        jsr col
        sta st_lo
        lda st_bx1
        ldx st_bx1+1
        jsr col
        sta st_hi8
        cmp st_lo
        beq @r                      ; (none)
        bcc @r
        lda st_bpr                  ; 1-byte rows kept?
        cmp #1
        bne @rows
        lda st_h
        cmp #17
        bcs @rows
        ldx st_f
        inx
        cpx st_cf
        beq @rows
        stx st_cf
        lda #0
        sta st_r
@keep:  lda st_r
        cmp st_h
        bcs @rows
        lda st_off
        clc
        adc st_r
        tay
        lda st_off+1
        adc #0
        tax
        tya
        jsr _ip_mask_byte
        ldy st_r
        sta st_cr,y
        inc st_r
        bne @keep                   ; (always)
@rows:  lda #$FF
        sta st_py
        sta st_py+1
        lda #0
        sta st_r
@row:   lda st_r
        cmp st_h
        bcc :+
@r:     rts
@skip:  jmp @next
:       clc                         ; its screen row
        adc st_y0
        tay
        lda st_y0+1
        adc #0
        tax
        tya
        jsr srow
        lda _bm_pr                  ; a row drawn once (not PRIO_STAR)
        beq :+
        lda st_t
        cmp st_py
        bne :+
        lda st_t+1
        cmp st_py+1
        beq @skip
:       jsr yin                     ; in bm_y0 .. bm_y1 - 1?
        bcs @skip
        lda st_t
        sta st_py
        lda st_t+1
        sta st_py+1
        lda st_bpr                  ; the row's mask bytes
        cmp #1
        bne @io
        lda st_h
        cmp #17
        bcs @io
        ldy st_r
        lda st_cr,y
        sta st_mb
        jmp @pts
@io:    lda st_off
        ldx st_off+1
        jsr _ip_mask_row
        sta ptr4
        stx ptr4+1
        ldy st_bpr
:       dey
        lda (ptr4),y
        sta st_mb,y
        tya
        bne :-
@pts:   lda st_t
        jsr bm_orow
        ldy st_lo
@pix:   sty st_c
        tya
        lsr a
        lsr a
        lsr a
        tax
        lda st_mb,x
        sta tmp
        tya
        and #7
        tax
        lda bitt,x
        and tmp
        beq @np
        tya
        clc
        adc st_x0                   ; (sx: 0..255)
        ldx _bm_pr
        bne :+
        jsr bm_spt
        jmp @np
:       jsr bm_opt
@np:    ldy st_c
        iny
        cpy st_hi8
        bcc @pix
@next:  lda st_off
        clc
        adc st_bpr
        sta st_off
        bcc :+
        inc st_off+1
:       inc st_r
        jmp @row

; the screen row st_t = (7 v) >> 3 of the window's row v A/X (16 bits,
; signed, as SSR_Y)
srow:   sta st_t
        stx st_t+1
        asl a                       ; 8v - v
        sta ptr4
        txa
        rol a
        asl ptr4
        rol a
        asl ptr4
        rol a
        tax
        lda ptr4
        sec
        sbc st_t
        sta st_t
        txa
        sbc st_t+1
        ldx #3                      ; >> 3, the sign kept
:       cmp #$80
        ror a
        ror st_t
        dex
        bne :-
        sta st_t+1
        rts

; C clear if st_t is in bm_y0 .. bm_y1 - 1
yin:    lda st_t
        cmp _bm_y0
        lda st_t+1
        sbc _bm_y0+1
        bvc :+
        eor #$80
:       bmi @out
        lda st_t
        cmp _bm_y1
        lda st_t+1
        sbc _bm_y1+1
        bvc :+
        eor #$80
:       bpl @out
        clc
        rts
@out:   sec
        rts

; column A/X - x0, clamped to 0 .. w: A
col:    sec
        sbc st_x0
        sta tmp
        txa
        sbc st_x0+1
        tax
        bvc :+
        eor #$80                    ; (the sign past an overflow)
:       bmi @z
        txa
        bne @w                      ; (256 on)
        lda tmp
        cmp st_w
        bcc @r
@w:     lda st_w
@r:     rts
@z:     lda #0
        rts

_ssr_stars:
        jsr bounds
        lda #0                      ; PRIO_STAR
        sta _bm_pr
        sta st_k
@kind:  ldx #C_DGREY << 4           ; the first 8: 5 pieces in dark grey,
        lda #5                      ; the rest 30 in grey
        ldy st_k
        cpy #8
        bcc :+
        ldx #C_GREY << 4
        lda #30
:       sta st_n
        stx _bm_fgs
        tya
        clc
        adc #IPF_JUNK
        sta st_f
        tax                         ; a frame of 1 pixel: its mask's byte
        lda #0
        sta st_one
        lda _ip_frame_w,x
        cmp #1
        bne @piece
        lda _ip_frame_h,x
        cmp #1
        bne @piece
        txa
        asl a
        tax
        ldy _ip_frame_off,x
        lda _ip_frame_off+1,x
        tax
        tya
        jsr _ip_mask_byte
        ora #$01                    ; (st_one: not 0; bit 7 the pixel)
        sta st_one
@piece: jsr _TFB_Random
        ldy sreg
        sty st_hi
        ldy sreg+1
        sty st_hi+1
        ldy #SS_W                   ; x0 = low % SS_W - hx + SSR_X0
        jsr mod
        clc
        adc #SSR_X0
        bcc :+
        inx
:       ldy st_f
        sec
        sbc _ip_frame_hx,y
        bcs :+
        dex
:       sta st_x0
        stx st_x0+1
        ldy #SS_H                   ; y0 = high % SS_H - hy
        lda st_hi
        ldx st_hi+1
        jsr mod
        ldy st_f
        sec
        sbc _ip_frame_hy,y
        bcs :+
        dex
:       sta st_y0
        stx st_y0+1
        lda st_one
        bne @one
        jsr stamp
@done:  dec st_n
        bne @piece
        inc st_k
        lda st_k
        cmp #16
        beq :+
        jmp @kind
:       rts

; a piece of 1 pixel: stamp's, for row 0, column 0 alone
@one:   bpl @done                   ; (not in the mask)
        lda st_y0
        ldx st_y0+1
        jsr srow
        jsr yin
        bcs @done
        lda st_x0                   ; x0 in bx0 .. bx1 - 1?
        cmp st_bx0
        lda st_x0+1
        sbc st_bx0+1
        bvc :+
        eor #$80
:       bmi @done
        lda st_x0
        cmp st_bx1
        lda st_x0+1
        sbc st_bx1+1
        bvc :+
        eor #$80
:       bpl @done
        lda st_t
        jsr bm_orow
        lda st_x0
        jsr bm_spt
        jmp @done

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

.ifdef PN_SIZE
; void ip_landers (void): the landers (sis.c DrawLanders) in the panel's
; row above its picture, on a black strip (UQM's 50 pixels: 48, cells
; 33..38): each 3 x 3 (.#. ### ###), 2 pixels apart, centred in the
; boxes (x 32: the first's left pixel 33 - 5 n / 2, n <= 10: 8..31)
        .export _ip_landers
        .importzp tmp4
RES_GAME    = $B6E0                 ; game/res64.h g_uqm
UG_LANDERS  = 2237                  ; offsetof (uqm_game, landers)
MAX_LANDERS = 10                    ; game/sis64.h
PN_CY       = 9                     ; game/ipdraw64.h
PN_X        = 256
LND_ROW     = $E000 + (PN_CY - 1) * 320 + PN_X + 3  ; its pixel row 3
C_LAND      = $10                   ; C_WHITE << 4 | C_BLACK

_ip_landers:
        ldx #47                     ; the strip
        lda #0
:       sta LND_ROW - 3 + 8,x
        dex
        bpl :-
        ldx #5
        lda #C_LAND
:       sta $C000 + (PN_CY - 1) * 40 + PN_X / 8 + 1,x
        dex
        bpl :-
        lda RES_GAME + UG_LANDERS
        beq @done
        cmp #MAX_LANDERS + 1
        bcc :+
        lda #MAX_LANDERS
:       sta tmp1                    ; the landers left
        asl a
        asl a
        adc tmp1                    ; 5 n (no carry)
        lsr a
        eor #$FF
        sec
        adc #33
        sta tmp2                    ; the column's x
@land:  lda #0
        jsr @col                    ; (rows 1, 2)
        lda #1
        jsr @col                    ; (rows 0..2)
        lda #0
        jsr @col
        inc tmp2
        inc tmp2
        dec tmp1
        bne @land
@done:  rts

; column tmp2 (then the next x): rows 1 and 2, row 0 too if A is not 0
@col:   sta tmp3
        lda tmp2
        and #7
        tay
        lda tmp2
        and #$F8
        tax
        lda lnd_bit,y
        sta tmp4
        ora LND_ROW + 1,x
        sta LND_ROW + 1,x
        lda tmp4
        ora LND_ROW + 2,x
        sta LND_ROW + 2,x
        lda tmp3
        beq :+
        lda tmp4
        ora LND_ROW,x
        sta LND_ROW,x
:       inc tmp2
        rts

lnd_bit:
        .byte $80, $40, $20, $10, $08, $04, $02, $01
.endif
