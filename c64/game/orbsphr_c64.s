;
;  orbsphr_c64.s - ORBIT's overlay orbsph's records (game/orbsph64.c, the
;  host's C loop the model): a sphere row's sprite bytes, each pixel's
;  map column and shade, the bytes not all dark kept.
;
;  void orb_recs_row (void): the row's sph_nb bytes from byte sph_b0 on
;      (orb_rb0, orb_rnb), its pixels' columns from orb_rlon on (on past
;      them after), the records from orb_rn on (on past them after):
;      ORB_P0..P3 the columns (0: none), ORB_MSK the shades (2 bits each,
;      the first pixel highest), ORB_DST orb_rdst + sph_coloff[b].  Each
;      pixel px (b * 4 + k): none if its column is SPH_LON_NONE, else the
;      light d = tx[px] + orb_rty + tz[min (64, (qx[px] + orb_rqy) >> 6)]
;      (16 bits, signed) against its parity's thresholds (orb_thl/thh
;      0..2 the even pixels', 3..5 the odd's): 3 if d >= the third, 2 the
;      second, 1 the first, else orb_trc's (the even pixels': 1 on even
;      rows, the dark side's trace; the odd's 0).
;
;  void __fastcall__ orb_unrow (ph_u8 *row): a map row from orbtopo's
;      packed one at orb_usrc (on past its ORB_HROW bytes after): the
;      ORB_HW cells' colours (each 2 bits + 1, the first highest), then
;      the first ORB_ROW - ORB_HW again.
;
        .export _orb_recs_row, _orb_rb0, _orb_rnb, _orb_rdst, _orb_rn
        .export _orb_rty, _orb_rqy, _orb_rlon, _orb_thl, _orb_thh, _orb_trc
        .export _orb_txl, _orb_txh, _orb_qxl, _orb_qxh, _orb_tzl, _orb_tzh
        .export _orb_unrow, _orb_usrc
        .import _sph_coloff
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

ORB_P0  = $C700                     ; orbsph64.h
ORB_P1  = $C800
ORB_P2  = $C900
ORB_P3  = $CA00
ORB_MSK = $CB00
ORB_DST = $CC00
NONE    = 63                        ; data/sphere64.h SPH_LON_NONE
HW      = 121                       ; orbsph64.h ORB_HW, ORB_ROW, ORB_HROW
ROW     = 158
HROW    = 31

lon     = ptr1                      ; the columns
m       = tmp1                      ; the byte's shades
dl      = tmp2                      ; the light
dh      = tmp3
kk      = tmp4                      ; the pixel in its byte

        .bss
_orb_usrc: .res 2
_orb_rb0:  .res 1
_orb_rnb:  .res 1
_orb_rdst: .res 1
_orb_rn:   .res 1
_orb_rty:  .res 2
_orb_rqy:  .res 2
_orb_rlon: .res 2
_orb_thl:  .res 6
_orb_thh:  .res 6
_orb_trc:  .res 6                   ; (3: 0, the asm's)
_orb_txl:  .res 36
_orb_txh:  .res 36
_orb_qxl:  .res 36
_orb_qxh:  .res 36
_orb_tzl:  .res 65
_orb_tzh:  .res 65
bb:     .res 1                      ; the byte, the bytes left
bn:     .res 1
pix:    .res 4

        .code
_orb_recs_row:
        lda _orb_rlon
        sta lon
        lda _orb_rlon + 1
        sta lon + 1
        lda #0
        sta _orb_trc + 3
        lda _orb_rb0
        sta bb
        lda _orb_rnb
        sta bn
        bne r_byte
        jmp r_done
r_byte: lda bb                      ; px = b * 4
        asl a
        asl a
        tax
        lda #0
        sta m
        sta kk
r_pix:  asl m
        asl m
        ldy kk
        lda (lon),y
        cmp #NONE
        bne :+
        lda #0
        sta pix,y
        jmp r_next
:       sta pix,y
        clc                         ; (qx + qy) >> 6: its 2 bits up, high
        lda _orb_qxl,x
        adc _orb_rqy
        sta dl
        lda _orb_qxh,x
        adc _orb_rqy + 1
        asl dl
        rol a
        asl dl
        rol a
        cmp #65
        bcc :+
        lda #64
:       tay
        clc                         ; d = tx + ty + tz
        lda _orb_txl,x
        adc _orb_rty
        sta dl
        lda _orb_txh,x
        adc _orb_rty + 1
        sta dh
        clc
        lda dl
        adc _orb_tzl,y
        sta dl
        lda dh
        adc _orb_tzh,y
        sta dh
        txa                         ; the parity's thresholds
        and #1
        beq :+
        lda #3
:       tay
        lda dl                      ; (d - t: no overflow, its sign)
        cmp _orb_thl + 2,y
        lda dh
        sbc _orb_thh + 2,y
        bmi :+
        lda #3
        bne r_or
:       lda dl
        cmp _orb_thl + 1,y
        lda dh
        sbc _orb_thh + 1,y
        bmi :+
        lda #2
        bne r_or
:       lda dl
        cmp _orb_thl,y
        lda dh
        sbc _orb_thh,y
        bmi :+
        lda #1
        bne r_or
:       lda _orb_trc,y
r_or:   ora m
        sta m
r_next: inx
        inc kk
        lda kk
        cmp #4
        beq :+
        jmp r_pix
:
        clc                         ; the columns on
        lda lon
        adc #4
        sta lon
        bcc :+
        inc lon + 1
:       lda m                       ; all dark: no record
        beq r_skip
        ldx _orb_rn
        sta ORB_MSK,x
        lda pix
        sta ORB_P0,x
        lda pix + 1
        sta ORB_P1,x
        lda pix + 2
        sta ORB_P2,x
        lda pix + 3
        sta ORB_P3,x
        ldy bb
        lda _sph_coloff,y
        clc
        adc _orb_rdst
        sta ORB_DST,x
        inc _orb_rn
r_skip: inc bb
        dec bn
        beq r_done
        jmp r_byte
r_done: lda lon
        sta _orb_rlon
        lda lon + 1
        sta _orb_rlon + 1
        rts

_orb_unrow:
        sta ptr2
        stx ptr2 + 1
        lda _orb_usrc
        sta ptr1
        lda _orb_usrc + 1
        sta ptr1 + 1
        ldx #0                      ; the packed byte
        ldy #0                      ; the cell
u_byte: sty tmp1
        txa
        tay
        lda (ptr1),y
        ldy tmp1
        sta tmp2
        lda #4
        sta tmp3
u_cell: lda #0
        asl tmp2
        rol a
        asl tmp2
        rol a
        clc
        adc #1
        sta (ptr2),y
        iny
        cpy #HW
        beq u_dup
        dec tmp3
        bne u_cell
        inx
        bne u_byte
u_dup:  clc                         ; its first cells again, after
        lda ptr2
        adc #HW
        sta ptr1
        lda ptr2 + 1
        adc #0
        sta ptr1 + 1
        ldy #ROW - HW - 1
:       lda (ptr2),y
        sta (ptr1),y
        dey
        bpl :-
        clc
        lda _orb_usrc
        adc #HROW
        sta _orb_usrc
        bcc :+
        inc _orb_usrc + 1
:       rts
