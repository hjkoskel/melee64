;
;  hyr_c64.s - the hyperspace view's pixel work (game/hyrender64.c, which
;  has the same in C for the host): the radar's lines and blips, the
;  starfield's dots.  Parameters in variables (rad_*, hr_dd), so the C
;  calls cost little.
;
;  The radar: 7 x 7 multicolour characters, 28 x 53 pixels; pixel (x, y)
;  is bits 6 - 2 (x & 3) of byte (y >> 3) * 56 + (x >> 2) * 8 + (y & 7)
;  of the set being drawn (rad_buf).
;

        .exportzp _rad_buf, _rad_x, _rad_y, _rad_w, _rad_h, _rad_v
        .export _rad_begin, _rad_blip
        .exportzp _hr_dd, _hr_m
        .importzp _far_d
        .export _hr_dots, _hr_scroll
        .import _hr_dot_xl, _hr_dot_xh, _hr_dot_yl, _hr_dot_yh
        .import _hr_dot_cl, _hr_dot_ch
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

RW      = 28                        ; HR_RADAR_W * 4
RH      = 53                        ; RADAR_HEIGHT
RR      = 56                        ; its rows: 7 characters (the last 3 not drawn)
NDOTS   = 36                        ; hyrender64.c
NEAR    = 8
MID     = 20
DOT_WH  = 240                       ; the playfield, pixels (the high byte)
DOT_HH  = 200
HR_DOT  = 1                         ; hyrender64.h
HR_RADAR_COL = 31
HR_RADAR_ROW = 17
HR_RADAR_WC = 7
HR_RADAR_HC = 7
SCREEN  = $C000
COLOR   = $D800

        .zeropage                   ; (hyper.cfg: $1C..; disk_c64.s
                                    ; saves it over a load)
_rad_buf:   .res 2
_rad_x:     .res 1
_rad_y:     .res 1
_rad_w:     .res 1
_rad_h:     .res 1
_rad_v:     .res 1
pixv:       .res 1                  ; the pixel in its place
pixm:       .res 1                  ; and its bits out
_hr_dd:     .res 12                 ; the planes' moves: near x, y, mid
                                    ; x, y, far x, y (1/256 pixels)
_hr_m:      .res 4                  ; hr_dots: the view's move x, y
dm0:        .res 1                  ; its m * 7
dm1:        .res 1
pln:        .res 1                  ; hr_dots: the plane
dend:       .res 1                  ; its dots end
ddxl:       .res 1                  ; its move
ddxh:       .res 1
ddyl:       .res 1
ddyh:       .res 1
dcol:       .res 1

        .segment "C6BSS"            ; (hyper.cfg: not zeroed)
rowl:       .res RR                 ; rad_buf + row y's offset
rowh:       .res RR

        .rodata
rowlo:
        .repeat RR, I
        .byte <((I / 8) * 56 + (I .mod 8))
        .endrep
rowhi:
        .repeat RR, I
        .byte >((I / 8) * 56 + (I .mod 8))
        .endrep
colb:
        .repeat RW, I
        .byte (I / 4) * 8
        .endrep
andm:   .byte $3F, $CF, $F3, $FC    ; x & 3: its bits out
pixt:                               ; v * 4 + (x & 3): v in its place
        .repeat 16, I
        .byte (I / 4) << (6 - 2 * (I .mod 4))
        .endrep
row40l:
        .repeat 25, I
        .byte <(SCREEN + I * 40)
        .endrep
row40h:
        .repeat 25, I
        .byte >(SCREEN + I * 40)
        .endrep
dotcol: .byte 1, 3, 4               ; near, mid, far
dfirst: .byte 0, NEAR, MID          ; the planes' dots
dlast:  .byte NEAR, MID, NDOTS

        .code

; --- the radar ---------------------------------------------------------

; rad_begin: the tables for the set at rad_buf
_rad_begin:
        ldy #RR - 1
@rows:  lda rowlo,y
        clc
        adc _rad_buf
        sta rowl,y
        lda rowhi,y
        adc _rad_buf + 1
        sta rowh,y
        dey
        bpl @rows
        rts

; pixv, pixm for x (X), rad_v; X = x & 3 after
pixel:  txa
        and #3
        tax
        lda andm,x
        sta pixm
        lda _rad_v
        asl a
        asl a
        stx tmp1
        ora tmp1
        tay
        lda pixt,y
        sta pixv
        rts

; rad_grid: all the radar's rows (DrawHyperGrid, hyrender64.c): the
; background ($55) with, in rows rad_y .. rad_h (none if rad_y > rad_h),
; the vertical lines' pixels at rad_gv[0 .. rad_gvn - 1], and in the rows
; rad_gh[0 .. rad_ghn - 1] (down) a horizontal line from rad_x to rad_w,
; all of value 2: the 4 kinds of row (rad_pat: 0 neither, 1 the
; vertical, 2 the horizontal, 3 both), a byte for each character column
        .export _rad_grid, _rad_pat, _rad_gvn, _rad_gv, _rad_ghn, _rad_gh

        .segment "CEBSS"            ; (hyper.cfg: written before read)
_rad_pat:   .res 4 * 8
        .bss
_rad_gvn:   .res 1
_rad_gv:    .res 6
_rad_ghn:   .res 1
_rad_gh:    .res 6

        .rodata
pix2:   .byte $80, $20, $08, $02    ; x & 3: 2 in its place
hlm:    .byte $FF, $3F, $0F, $03    ; x & 3: its pixels .. 3
hrm:    .byte $C0, $F0, $FC, $FF    ; x & 3: 0 .. its pixels

        .code
_rad_grid:
        ldx #HR_RADAR_WC - 1        ; patterns 0, 1: the background
        lda #$55
@bg:    sta _rad_pat,x
        sta _rad_pat + 8,x
        dex
        bpl @bg
        ldy _rad_gvn                ; 1: the vertical lines' pixels
        beq @h
@v:     lda _rad_gv - 1,y
        and #3
        tax
        lda andm,x
        sta tmp1
        lda pix2,x
        sta tmp2
        lda _rad_gv - 1,y
        lsr a
        lsr a
        tax
        lda _rad_pat + 8,x
        and tmp1
        ora tmp2
        sta _rad_pat + 8,x
        dey
        bne @v
@h:     lda _rad_ghn                ; 2, 3: with x0 .. x1 of value 2
        beq @rows
        lda _rad_x
        lsr a
        lsr a
        sta tmp1                    ; x0's byte
        lda _rad_w
        lsr a
        lsr a
        sta tmp2                    ; x1's
        ldx #HR_RADAR_WC - 1
@hm:    lda #0                      ; the pixels of byte X on: tmp3
        cpx tmp1
        bcc @hset
        cpx tmp2
        beq @in
        bcs @hset
@in:    lda #$FF
        sta tmp3
        cpx tmp1
        bne @n1
        lda _rad_x
        and #3
        tay
        lda hlm,y
        and tmp3
        sta tmp3
@n1:    cpx tmp2
        bne @n2
        lda _rad_w
        and #3
        tay
        lda hrm,y
        and tmp3
        sta tmp3
@n2:    lda tmp3
@hset:  sta tmp3
        eor #$55                    ; $55 there $AA
        sta _rad_pat + 16,x
        lda _rad_pat + 8,x          ; v there $AA
        eor #$AA
        and tmp3
        eor _rad_pat + 8,x
        sta _rad_pat + 24,x
        dex
        bpl @hm

@rows:  lda _rad_ghn                ; the next horizontal: rad_gh[tmp4 - 1]
        sta tmp4
        lda #0
        sta tmp1                    ; the row
@row:   ldx #0                      ; its pattern * 8
        lda tmp1
        cmp _rad_y
        bcc @nv
        lda _rad_h
        cmp tmp1
        bcc @nv
        ldx #8
@nv:    ldy tmp4
        beq @nh
        lda _rad_gh - 1,y
        cmp tmp1
        bne @nh
        dec tmp4
        txa
        ora #16
        tax
@nh:    ldy tmp1
        lda rowl,y
        sta ptr1
        lda rowh,y
        sta ptr1 + 1
        .repeat HR_RADAR_WC, C
        ldy #C * 8
        lda _rad_pat + C,x
        sta (ptr1),y
        .endrep
        inc tmp1
        lda tmp1
        cmp #RR
        bne @row
        rts

; rad_cells (A: the first character): the radar's 7 x 7 cells on the
; screen, row by row
        .export _rad_cells
_rad_cells:
        sta tmp1
        ldx #HR_RADAR_ROW
@r:     lda row40l,x
        clc
        adc #HR_RADAR_COL
        sta ptr1
        lda row40h,x
        adc #0
        sta ptr1 + 1
        ldy #0
        lda tmp1
@c:     sta (ptr1),y
        clc
        adc #1
        iny
        cpy #HR_RADAR_WC
        bne @c
        sta tmp1
        inx
        cpx #HR_RADAR_ROW + HR_RADAR_HC
        bne @r
        rts

; rad_blip: rad_w x rad_h (1 ..) pixels of rad_v from (rad_x, rad_y),
; both signed; what is outside the radar is left out
_rad_blip:
        lda _rad_y
        sta tmp3
        lda _rad_h
        sta tmp4
@row:   lda tmp3
        cmp #RH
        bcs @nextr                  ; (also y < 0)
        lda _rad_x
        sta ptr2
        lda _rad_w
        sta ptr2 + 1
@col:   ldx ptr2
        cpx #RW
        bcs @nextc
        lda colb,x
        sta tmp2
        jsr pixel
        ldy tmp3
        lda rowl,y
        clc
        adc tmp2
        sta ptr1
        lda rowh,y
        adc #0
        sta ptr1 + 1
        ldy #0
        lda (ptr1),y
        and pixm
        ora pixv
        sta (ptr1),y
@nextc: inc ptr2
        dec ptr2 + 1
        bne @col
@nextr: inc tmp3
        dec tmp4
        bne @row
        rts

; --- the starfield -----------------------------------------------------

;  hr_dots: each dot moved by its plane's move (hr_dd) within the
; playfield (one wrap at most: |move| < the playfield), the old dots off
; the screen, the new on (in order: a later dot in the same cell wins).
; A dot is pixel.fraction: hr_dot_xh the pixel x (0 .. 239), xl 1/256s;
; its cell hr_dot_ch:cl, the screen address (ch 0: none).
        .bss
_hr_scroll: .res 12                 ; the planes' scrolls (as a dot's
hr_sxl  = _hr_scroll                ; place): x lo, hi, y lo, hi, 3 each
hr_sxh  = _hr_scroll + 3
hr_syl  = _hr_scroll + 6
hr_syh  = _hr_scroll + 9

        .code
_hr_dots:
        ldx #0                      ; the planes' moves: x, then y
@dd:    lda _hr_m,x                 ; t = m * 8 - m
        asl a
        sta dm0
        lda _hr_m + 1,x
        rol a
        sta dm1
        asl dm0
        rol dm1
        asl dm0
        rol dm1
        sec
        lda dm0
        sbc _hr_m,x
        sta dm0
        lda dm1
        sbc _hr_m + 1,x
        sta dm1
        clc                         ; far += t
        lda _far_d,x
        adc dm0
        sta _far_d,x
        tay
        lda _far_d + 1,x
        adc dm1
        sta _far_d + 1,x
        sta _hr_dd + 9,x            ; far's: (far >> 1) * 8 = (far & ~1) * 4
        tya
        and #$FE
        asl a
        rol _hr_dd + 9,x
        asl a
        rol _hr_dd + 9,x
        sta _hr_dd + 8,x
        tya                         ; far &= 1
        and #1
        sta _far_d,x
        lda #0
        sta _far_d + 1,x
        asl dm0                     ; mid's: t * 8
        rol dm1
        asl dm0
        rol dm1
        asl dm0
        rol dm1
        lda dm0
        sta _hr_dd + 4,x
        asl a                       ; near's: t * 16
        sta _hr_dd,x
        lda dm1
        sta _hr_dd + 5,x
        rol a
        sta _hr_dd + 1,x
        inx
        inx
        cpx #4
        bne @dd
        ldx #2                      ; the planes' scrolls += their moves,
@ps:    txa                         ; within the field (as each dot's
        asl a                       ; were: hr_dot_* + the scroll is it)
        asl a
        tay                         ; (hr_dd: the plane's x, y)
        clc                         ; x
        lda hr_sxl,x
        adc _hr_dd,y
        sta hr_sxl,x
        lda _hr_dd + 1,y
        sta ddxh                    ; (its sign)
        lda hr_sxh,x
        adc ddxh
        bit ddxh                    ; (C and A kept)
        bmi @xn
        bcs @xc
        cmp #DOT_WH                 ; up: past the right edge?
        bcc @xs
        sbc #DOT_WH
        bcs @xs                     ; (always)
@xn:    bcs @xs                     ; down: no borrow, in place
        sbc #256 - DOT_WH - 1       ; (C clear: - (256 - DOT_WH))
        bcs @xs                     ; (always)
@xc:    adc #256 - DOT_WH - 1       ; (C set: + (256 - DOT_WH))
@xs:    sta hr_sxh,x
        clc                         ; y
        lda hr_syl,x
        adc _hr_dd + 2,y
        sta hr_syl,x
        lda _hr_dd + 3,y
        sta ddyh
        lda hr_syh,x
        adc ddyh
        bit ddyh
        bmi @yn
        bcs @yc
        cmp #DOT_HH
        bcc @ys
        sbc #DOT_HH
        bcs @ys
@yn:    bcs @ys
        sbc #256 - DOT_HH - 1
        bcs @ys
@yc:    adc #256 - DOT_HH - 1
@ys:    sta hr_syh,x
        dex
        bpl @ps

        ; the old dots off
        ldx #NDOTS - 1
        ldy #0
@off:   lda _hr_dot_ch,x
        beq @offn
        sta ptr1 + 1
        lda _hr_dot_cl,x
        sta ptr1
        tya
        sta (ptr1),y
@offn:  dex
        bpl @off

        ; the new: x, y = the dot's start + its plane's scroll, within the
        ; field; the character HR_DOT + (y & 7) * 8 + (x & 7) in the cell
        ; row40[y >> 3] + (x >> 3), in the plane's colour
        ldx #0
        ldy #0
@dp:    sty pln
        lda dotcol,y
        sta dcol
        lda dlast,y
        sta dend
        lda hr_sxl,y                ; (ddx*, ddy*: the plane's scroll)
        sta ddxl
        lda hr_sxh,y
        sta ddxh
        lda hr_syl,y
        sta ddyl
        lda hr_syh,y
        sta ddyh
@on:    lda _hr_dot_yl,x            ; y
        clc
        adc ddyl
        lda _hr_dot_yh,x
        adc ddyh
        bcs @yw
        cmp #DOT_HH
        bcc @yk
@yw:    sbc #DOT_HH                 ; (C set)
@yk:    tay
        and #7
        asl a
        asl a
        asl a
        sta tmp3
        lda _hr_dot_xl,x            ; x
        clc
        adc ddxl
        lda _hr_dot_xh,x
        adc ddxh
        bcs @xw
        cmp #DOT_WH
        bcc @xk
@xw:    sbc #DOT_WH
@xk:    sta tmp1
        and #7
        ora tmp3
        clc
        adc #HR_DOT
        sta tmp3                    ; the character
        tya
        lsr a
        lsr a
        lsr a
        tay
        lda tmp1
        lsr a
        lsr a
        lsr a
        clc
        adc row40l,y
        sta ptr1
        sta _hr_dot_cl,x
        lda row40h,y
        adc #0
        sta ptr1 + 1
        sta _hr_dot_ch,x
        ldy #0
        lda tmp3
        sta (ptr1),y
        lda ptr1 + 1
        clc
        adc #>(COLOR - SCREEN)
        sta ptr1 + 1
        lda dcol
        sta (ptr1),y
        inx
        cpx dend
        beq :+
        jmp @on
:       ldy pln
        iny
        cpy #3
        beq :+
        jmp @dp
:       rts

; ---------------------------------------------------------------------------
; hr_vic_put: hr_shadow (hyrender64.h hr_vic) to the VIC and the sprite
; pointers; the screen on (text, 25 rows)
        .export _hr_vic_put
        .import _hr_shadow

HV_MSB  = 16                        ; offsetof (hr_vic, msb) ..
HV_ON   = 17
HV_PTR  = 18
HV_COL  = 26
HV_EXPX = 34
HV_EXPY = 35
HV_MC   = 36
HV_PRIO = 37
HV_BG   = 38
SPR_PTRS = SCREEN + $3F8

_hr_vic_put:
        ldx #15
@xy:    lda _hr_shadow,x
        sta $D000,x
        dex
        bpl @xy
        ldx #7
@sp:    lda _hr_shadow + HV_COL,x
        sta $D027,x
        lda _hr_shadow + HV_PTR,x
        sta SPR_PTRS,x
        dex
        bpl @sp
        lda _hr_shadow + HV_MSB
        sta $D010
        lda _hr_shadow + HV_EXPY
        sta $D017
        lda _hr_shadow + HV_EXPX
        sta $D01D
        lda _hr_shadow + HV_MC
        sta $D01C
        lda _hr_shadow + HV_PRIO
        sta $D01B
        lda _hr_shadow + HV_BG
        sta $D021
        lda _hr_shadow + HV_ON
        sta $D015
        lda #$1B
        sta $D011
        rts

; ---------------------------------------------------------------------------
; void __fastcall__ hr_spr (const ph_i32 *l): hyrender64.c spr_put of the
; place l[0], l[1] (logical) with sp_blk, sp_big (0, 1), sp_col: the next
; sprite (n_spr) in hr_shadow when it is on the play area
        .export _hr_spr, _sp_blk, _sp_big, _sp_col
        .importzp _n_spr, sreg, ptr3
        .import _hr_scrx, _hr_scry

HR_PLAY_WC = 30                     ; HR_PLAY_COLS
PLAY_CX = HR_PLAY_WC * 4            ; HR_PLAY_W / 2
PLAY_CY = 100                       ; HR_PLAY_H / 2

        .bss
_sp_blk:    .res 1
_sp_big:    .res 1
_sp_col:    .res 1
spx:        .res 2
spy:        .res 2
spb:        .res 1

        .rodata
sp_cx:  .byte PLAY_CX - 12, PLAY_CX - 24    ; the hot spot: big 0, 1
sp_cy:  .byte PLAY_CY - 10, PLAY_CY - 20
sp_w:   .byte 24, 48                        ; the size
sp_h:   .byte 21, 42
sp_bit: .byte 1, 2, 4, 8, 16, 32, 64, 128

        .code
; l[k] (Y: 3 or 7, its top byte) to A/X/sreg
sp_l:   lda (ptr3),y
        sta sreg + 1
        dey
        lda (ptr3),y
        sta sreg
        dey
        lda (ptr3),y
        tax
        dey
        lda (ptr3),y
        rts

_hr_spr:
        ldy _n_spr
        cpy #8
        bcc :+
        rts
:       sta ptr3
        stx ptr3 + 1
        ldy #3                      ; x = PLAY_CX + hr_scrx - (12, 24)
        jsr sp_l
        jsr _hr_scrx
        ldy _sp_big
        clc
        adc sp_cx,y
        sta spx
        txa
        adc #0
        sta spx + 1
        ldy #7                      ; y the same
        jsr sp_l
        jsr _hr_scry
        ldy _sp_big
        clc
        adc sp_cy,y
        sta spy
        txa
        adc #0
        sta spy + 1
        ldy _sp_big                 ; x + w > 0, x < HR_PLAY_W (signed)
        lda spx
        clc
        adc sp_w,y
        tax
        lda spx + 1
        adc #0
        bmi @no
        bne :+
        txa
        beq @no
:       lda spx + 1
        bmi @xin
        bne @no
        lda spx
        cmp #HR_PLAY_WC * 8
        bcs @no
@xin:   lda spy                     ; y + h > 0, y < HR_PLAY_H
        clc
        adc sp_h,y
        tax
        lda spy + 1
        adc #0
        bmi @no
        bne :+
        txa
        beq @no
:       lda spy + 1
        bmi @yin
        bne @no
        lda spy
        cmp #PLAY_CY * 2
        bcc @yin
@no:    rts
@yin:   ldx _n_spr                  ; s: its bit
        inc _n_spr
        lda sp_bit,x
        sta spb
        clc                         ; x + 24, + 504 when < 0 (PAL: left
        lda spx                     ; of the line's start)
        adc #24
        sta spx
        lda spx + 1
        adc #0
        sta spx + 1
        bpl :+
        lda spx
        clc
        adc #<504
        sta spx
        lda spx + 1
        adc #>504
        sta spx + 1
:       txa
        asl a
        tay
        lda spx
        sta _hr_shadow,y
        lda spx + 1                 ; x > 255: its 9th bit
        beq :+
        lda spb
        ora _hr_shadow + HV_MSB
        sta _hr_shadow + HV_MSB
:       lda spy
        clc
        adc #50
        sta _hr_shadow + 1,y
        lda _sp_blk
        sta _hr_shadow + HV_PTR,x
        lda _sp_col
        sta _hr_shadow + HV_COL,x
        lda spb
        ora _hr_shadow + HV_ON
        sta _hr_shadow + HV_ON
        lda spb
        ora _hr_shadow + HV_MC
        sta _hr_shadow + HV_MC
        lda spb
        ora _hr_shadow + HV_PRIO
        sta _hr_shadow + HV_PRIO
        lda _sp_big
        beq @out
        lda spb
        ora _hr_shadow + HV_EXPX
        sta _hr_shadow + HV_EXPX
        lda spb
        ora _hr_shadow + HV_EXPY
        sta _hr_shadow + HV_EXPY
@out:   rts
