;
;  bm_c64.s - the hires bitmap's inner loops (bitmap64.h, starmap64.c):
;  the C64's versions of bitmap64.c's and starmap64.c's "cores", which
;  take their arguments in globals.  The host runs the C versions; the
;  render check (make vice-starmap) shows both draw the same bytes.
;
;  The bitmap is at $E000, its colours at $C000 (bitmap64.h); a cell's
;  colour is set only over a lower or equal priority (bm_prio).  The
;  map's coordinates fit a byte (x 0..255, y 0..199), so a 16-bit
;  coordinate is on the map when its high byte is 0 (and y < 200).
;
;  Zero page: cc65's ptr1..ptr3, tmp1..tmp4, and $E0..$EB (free: the
;  KERNAL is banked out).
;
        .include "zeropage.inc"

        .export _bm_oval_core, _bm_hline_core, _bm_vline_core
        .export _bm_text_core, _bm_star_dot_core, _bm_odot_core
.ifdef BM_XOR                           ; (SOLARSYS: the IP groups' icons)
        .export _bm_xor_core, row_bm_lo, row_bm_hi
.endif
.ifndef NO_STARMAP
        .export _sm_stars_core
        .export _sm_disp_x, _sm_disp_y, _sm_origin, _sm_scan
.endif

        .import _bm_prio
        .import _bm_fgs, _bm_pr, _bm_cx, _bm_cy, _bm_rx, _bm_frac
        .import _bm_lx, _bm_ly, _bm_l0, _bm_l1
        .import _bm_gx, _bm_gy, _bm_tx, _bm_ts, _bm_dx, _bm_dy
        .import _bm_x0, _bm_x1, _tiny64
.ifndef NO_STARMAP
        .import _sm_st_bx, _sm_st_by, _sm_st_x, _sm_st_y
        .import _sm_box, _sm_boy, _sm_n, _sm_tab, _sm_types, _sm_zoom
        .import _sm_ox, _sm_oy, _sm_sx, _sm_sy
.endif

BM_BITMAP = $E000
BM_SCREEN = $C000
MAP_H     = 200
PRIO_STAR = 2                   ; SM_PRIO_STAR (starmap64.h)
BIAS_X    = 127 * 256 + 128     ; SM_CX: starmap64.c's BIAS_X
BIAS_Y    = 99 * 256 + 128      ; SM_CY
TINY_FIRST  = 32                ; data/tiny64.h
TINY_LAST   = 126
TINY_HEIGHT = 8

pbx = $E0                       ; sm_stars_core's pointers
pby = $E2
pty = $E4
psx = $E6
psy = $E8
pts = $EA                       ; bm_text_core's string

        .code

; --- a cell and a pixel ---------------------------------------------

; the colour of cell A (column 0..39) of row X (0..24), unless its
; priority is above bm_pr: C set if it was set.  Keeps X.
cell:   tay
        lda row_pri_lo,x
        sta ptr1
        lda row_pri_hi,x
        sta ptr1+1
        lda _bm_pr
        cmp (ptr1),y            ; C: bm_pr >= the cell's
        bcc @no
        sta (ptr1),y
        lda row_scr_lo,x
        sta ptr2
        lda row_scr_hi,x
        sta ptr2+1
        lda (ptr2),y
        and #$0F
        ora _bm_fgs
        sta (ptr2),y
        sec
@no:    rts

; the pixel bm_dx, bm_dy
plot:   lda _bm_dy
        lsr
        lsr
        lsr
        tax
        lda _bm_dy
        and #7
        clc
        adc row_bm_lo,x
        sta ptr3
        lda row_bm_hi,x
        adc #0
        sta ptr3+1
        lda _bm_dx
        and #7
        tax
        lda _bm_dx
        and #$F8
        tay
        lda (ptr3),y
        ora bitt,x
        sta (ptr3),y
        rts

; the cell of bm_dx, bm_dy (C set if its colour was set)
dcell:  lda _bm_dy
        lsr
        lsr
        lsr
        tax
        lda _bm_dx
        lsr
        lsr
        lsr
        jmp cell

; an oval's point: nothing in a cell of a higher priority (bitmap64.h's
; bm_odot_core: the point bm_dx, bm_dy)
_bm_odot_core:
odot:   jsr dcell
        bcs plot
        rts

; a star's point: the pixel always
_bm_star_dot_core:
        jsr dcell
        jmp plot

.ifdef BM_XOR
; bitmap64.c's bm_xor_core: bm_l0 (left), bm_l1 XORed into row bm_dy
; from x bm_dx on (shifted right by x & 7 into 3 bytes; the bytes that
; get none are left alone: they may be past the row's end)
_bm_xor_core:
        lda _bm_dy
        lsr
        lsr
        lsr
        tax
        lda _bm_dy
        and #7
        clc
        adc row_bm_lo,x
        sta ptr3
        lda row_bm_hi,x
        adc #0
        sta ptr3+1
        lda _bm_dx
        and #$F8
        clc
        adc ptr3
        sta ptr3
        bcc @p
        inc ptr3+1
@p:     lda _bm_l0
        sta tmp2
        lda _bm_l1
        sta tmp3
        lda #0
        sta tmp1
        lda _bm_dx
        and #7
        tax
        beq @x0
@sh:    lsr tmp2
        ror tmp3
        ror tmp1
        dex
        bne @sh
@x0:    ldy #0
        lda (ptr3),y
        eor tmp2
        sta (ptr3),y
        lda tmp3
        beq @x1
        ldy #8
        eor (ptr3),y
        sta (ptr3),y
@x1:    lda tmp1
        beq @x2
        ldy #16
        eor (ptr3),y
        sta (ptr3),y
@x2:    rts
.endif

; --- the oval ---------------------------------------------------------

; bitmap64.c's bm_oval_core: the midpoint circle of radius bm_rx, x and
; y scaled by bm_frac / 256 kept as running sums (oax, oay: 24 bits)
_bm_oval_core:
        lda #0
        sta ox
        sta ox+1
        sta oax
        sta oax+1
        sta oax+2
        lda _bm_rx
        sta oy
        lda _bm_rx+1
        sta oy+1
        lda #1                  ; d = 1 - rx
        sec
        sbc _bm_rx
        sta od
        lda #0
        sbc _bm_rx+1
        sta od+1
        lda #0                  ; oay = rx * frac
        sta oay
        sta oay+1
        sta oay+2
        sta mul+2
        lda _bm_rx
        sta mul
        lda _bm_rx+1
        sta mul+1
        lda _bm_frac
        sta tmp4
        ldx #8
@mul:   lsr tmp4
        bcc @mnext
        clc
        lda oay
        adc mul
        sta oay
        lda oay+1
        adc mul+1
        sta oay+1
        lda oay+2
        adc mul+2
        sta oay+2
@mnext: asl mul
        rol mul+1
        rol mul+2
        dex
        bne @mul

@loop:  lda oy                  ; while x <= y
        cmp ox
        lda oy+1
        sbc ox+1
        bcs @go
        rts
@go:    lda ox                  ; (cx +- x, cy +- sy)
        sta qa
        lda ox+1
        sta qa+1
        lda oay+1
        sta qb
        lda oay+2
        sta qb+1
        jsr quad
        lda oy                  ; (cx +- y, cy +- sx)
        sta qa
        lda oy+1
        sta qa+1
        lda oax+1
        sta qb
        lda oax+2
        sta qb+1
        jsr quad

        lda od+1
        bpl @dpos
        lda ox                  ; d < 0: d += 2x + 3
        asl
        sta mul
        lda ox+1
        rol
        sta mul+1
        lda mul
        clc
        adc #3
        sta mul
        bcc @dadd
        inc mul+1
        bcs @dadd               ; (always)
@dpos:  lda ox                  ; d += 2 (x - y) + 5, y--, ay -= frac
        sec
        sbc oy
        sta mul
        lda ox+1
        sbc oy+1
        sta mul+1
        asl mul
        rol mul+1
        lda mul
        clc
        adc #5
        sta mul
        bcc :+
        inc mul+1
:       lda oy
        bne :+
        dec oy+1
:       dec oy
        lda oay
        sec
        sbc _bm_frac
        sta oay
        bcs @dadd
        lda oay+1
        bne :+
        dec oay+2
:       dec oay+1
@dadd:  lda od
        clc
        adc mul
        sta od
        lda od+1
        adc mul+1
        sta od+1
        inc ox                  ; x++, ax += frac
        bne :+
        inc ox+1
:       lda oax
        clc
        adc _bm_frac
        sta oax
        bcc :+
        inc oax+1
        bne :+
        inc oax+2
:       jmp @loop

; the 4 points (cx +- qa, cy +- qb) in bitmap64.c's order
quad:   clc
        lda _bm_cx
        adc qa
        sta xa
        lda _bm_cx+1
        adc qa+1
        sta xa+1
        sec
        lda _bm_cx
        sbc qa
        sta xb
        lda _bm_cx+1
        sbc qa+1
        sta xb+1
        clc
        lda _bm_cy
        adc qb
        sta ya
        lda _bm_cy+1
        adc qb+1
        sta ya+1
        sec
        lda _bm_cy
        sbc qb
        sta yb
        lda _bm_cy+1
        sbc qb+1
        sta yb+1

        lda ya+1                ; y + qb on the map?
        bne @yb
        lda ya
        cmp #MAP_H
        bcs @yb
        sta _bm_dy
        lda xa+1
        bne :+
        lda xa
        sta _bm_dx
        jsr odot
:       lda xb+1
        bne @yb
        lda xb
        sta _bm_dx
        jsr odot
@yb:    lda yb+1                ; y - qb
        bne @r
        lda yb
        cmp #MAP_H
        bcs @r
        sta _bm_dy
        lda xa+1
        bne :+
        lda xa
        sta _bm_dx
        jsr odot
:       lda xb+1
        bne @r
        lda xb
        sta _bm_dx
        jmp odot
@r:     rts

; --- the dotted lines -------------------------------------------------

; the even pixels of each cell of priority 0 on row bm_ly, x bm_l0..bm_l1
_bm_hline_core:
        lda _bm_ly
        lsr
        lsr
        lsr
        tax
        lda row_pri_lo,x
        sta ptr1
        lda row_pri_hi,x
        sta ptr1+1
        lda _bm_ly
        and #7
        clc
        adc row_bm_lo,x
        sta ptr3
        lda row_bm_hi,x
        adc #0
        sta ptr3+1
        lda _bm_l0
        sta tmp2                ; x
@loop:  lda tmp2                ; the cell's last pixel: 7, or bm_l1's
        ora #7
        cmp _bm_l1
        bcc @full
        lda _bm_l1
        and #7
        tax
        lda rmask,x
        bne @have               ; (never 0)
@full:  lda #$FF
@have:  sta tmp3
        lda tmp2
        and #7
        tax
        lda lmask,x
        and tmp3
        and #$AA
        sta tmp3
        lda tmp2
        lsr
        lsr
        lsr
        tay
        lda (ptr1),y
        bne @next
        lda tmp2
        and #$F8
        tay
        lda (ptr3),y
        ora tmp3
        sta (ptr3),y
@next:  lda tmp2                ; the next cell, if bm_l1 is beyond
        ora #7
        cmp _bm_l1
        bcs @done
        adc #1                  ; (C clear)
        sta tmp2
        bcc @loop               ; (always)
@done:  rts

; the pixels bm_lx, y bm_l0, bm_l0 + 2 .. bm_l1, in cells of priority 0
_bm_vline_core:
        lda _bm_lx
        lsr
        lsr
        lsr
        sta tmp1                ; the column
        lda _bm_lx
        and #7
        tax
        lda bitt,x
        sta tmp3
        lda _bm_lx
        and #$F8
        sta tmp4                ; its byte in the row
        lda _bm_l0
        sta tmp2                ; y
@loop:  lda _bm_l1
        cmp tmp2
        bcc @done
        lda tmp2
        lsr
        lsr
        lsr
        tax
        lda row_pri_lo,x
        sta ptr1
        lda row_pri_hi,x
        sta ptr1+1
        ldy tmp1
        lda (ptr1),y
        bne @next
        lda tmp2
        and #7
        clc
        adc row_bm_lo,x
        sta ptr3
        lda row_bm_hi,x
        adc #0
        sta ptr3+1
        ldy tmp4
        lda (ptr3),y
        ora tmp3
        sta (ptr3),y
@next:  lda tmp2
        clc
        adc #2
        sta tmp2
        bcc @loop               ; (y stays below 202)
@done:  rts

;-- the text -----------------------------------------------------------

; bitmap64.c's bm_text_core: the string bm_ts from bm_tx on row bm_gy,
; each glyph wholly in the clip rectangle (bm_x0..bm_x1) drawn, then the
; cells of what was drawn coloured; bm_tx left after the last glyph
_bm_text_core:
        lda _bm_ts
        sta pts
        lda _bm_ts+1
        sta pts+1
        lda _bm_tx
        sta tx
        lda _bm_tx+1
        sta tx+1
        lda #0
        sta tdrawn
@char:  ldy #0
        lda (pts),y
        bne :+
        jmp @end
:       inc pts
        bne :+
        inc pts+1
:       cmp #TINY_FIRST
        bcc @q
        cmp #TINY_LAST + 1
        bcc @ok
@q:     lda #$3F                ; '?'
@ok:    sec
        sbc #TINY_FIRST
        tax
        lda glyph_lo,x
        sta ptr2
        lda glyph_hi,x
        sta ptr2+1
        ldy #0
        lda (ptr2),y
        sta gw
        beq @adv                ; (width 0: nothing)
        lda tx                  ; x >= bm_x0 (signed)?
        cmp _bm_x0
        lda tx+1
        sbc _bm_x0+1
        bvc :+
        eor #$80
:       bmi @adv
        lda tx                  ; x + w <= bm_x1?
        clc
        adc gw
        sta tend
        lda tx+1
        adc #0
        sta tend+1
        lda _bm_x1
        cmp tend
        lda _bm_x1+1
        sbc tend+1
        bvc :+
        eor #$80
:       bmi @adv
        lda tx
        sta _bm_gx
        lda tx+1
        sta _bm_gx+1
        jsr glyph_rows
        lda tdrawn
        bne :+
        lda tx
        sta tfirst
        lda tx+1
        sta tfirst+1
        inc tdrawn
:       lda tend                 ; the end so far: x + w
        sta tlast
        lda tend+1
        sta tlast+1
@adv:   lda tx                  ; x += w + 1
        sec
        adc gw
        sta tx
        bcc :+
        inc tx+1
:       jmp @char

@end:   lda tx
        sta _bm_tx
        lda tx+1
        sta _bm_tx+1
        lda tdrawn
        bne :+
        rts
:       lda tfirst+1               ; the cells: columns xs >> 3 ..
        lsr
        lda tfirst
        ror
        lsr
        lsr
        sta gc0
        lda tlast                 ; .. (xe - 1) >> 3
        bne :+
        dec tlast+1
:       dec tlast
        lsr tlast+1
        lda tlast
        ror
        lsr
        lsr
        sta gc1
        lda _bm_gy              ; rows y >> 3 .. (y + 7) >> 3
        lsr
        lsr
        lsr
        sta gr0
        lda _bm_gy
        clc
        adc #TINY_HEIGHT - 1
        lsr
        lsr
        lsr
        sta gr1
        ldx gr0
@crow:  lda gc0
        sta tmp4
@ccol:  lda tmp4
        jsr cell                ; (keeps X)
        lda tmp4
        cmp gc1
        beq :+
        inc tmp4
        bne @ccol               ; (always)
:       cpx gr1
        beq :+
        inx
        bne @crow               ; (always)
:       rts

; the pixels of glyph ptr2 (width, 8 rows) at bm_gx, bm_gy: each row
; shifted right by x & 7 over two bytes (5..7: left, by 8 - that)
glyph_rows:
        ldy #TINY_HEIGHT
@copy:  lda (ptr2),y
        sta gbuf-1,y
        dey
        bne @copy
        lda _bm_gy
        lsr
        lsr
        lsr
        tax
        lda _bm_gx
        and #$F8
        clc
        adc row_bm_lo,x
        sta ptr3
        lda _bm_gx+1
        adc row_bm_hi,x
        sta ptr3+1
        lda _bm_gx
        and #7
        sta tmp1                ; the shift
        lda _bm_gy
        and #7
        tay                     ; the byte in the cell
        lda #0
        sta grow
@row:   ldx grow
        lda gbuf,x
        beq @next
        ldx #0
        stx gb0
        stx gb8
        ldx tmp1
        beq @put
        cpx #5
        bcs @left
@right: lsr                     ; A: the left byte, gb8 the right
        ror gb8
        dex
        bne @right
        beq @put                ; (always)
@left:  asl                     ; A: the right byte, gb0 the left
        rol gb0
        inx
        cpx #8
        bne @left
        sta gb8
        lda gb0
@put:   ora (ptr3),y
        sta (ptr3),y
        lda gb8
        beq @next
        sty gys
        tya
        ora #8                  ; the next cell's byte
        tay
        lda (ptr3),y
        ora gb8
        sta (ptr3),y
        ldy gys
@next:  iny
        cpy #8
        bne :+
        lda ptr3                ; on into the next cell row
        clc
        adc #<320
        sta ptr3
        lda ptr3+1
        adc #>320
        sta ptr3+1
        ldy #0
:       inc grow
        lda grow
        cmp #TINY_HEIGHT
        bne @row
        rts

.ifndef NO_STARMAP                  ; (the other bitmap programs: no map)
; --- the stars --------------------------------------------------------

; starmap64.c's sm_stars_core: each star's place on the map from its
; base coordinates (x: bias + (bx - box) << zoom, / 256), and with
; sm_types the star drawn
_sm_stars_core:
        lda #<_sm_st_bx
        sta pbx
        lda #>_sm_st_bx
        sta pbx+1
        lda #<_sm_st_by
        sta pby
        lda #>_sm_st_by
        sta pby+1
        lda _sm_tab             ; the type bytes: star64's 5th
        clc
        adc #4
        sta pty
        lda _sm_tab+1
        adc #0
        sta pty+1
        lda #<_sm_st_x
        sta psx
        lda #>_sm_st_x
        sta psx+1
        lda #<_sm_st_y
        sta psy
        lda #>_sm_st_y
        sta psy+1
        lda _sm_n
        sta cnt
        lda _sm_n+1
        sta cnt+1
        ora cnt
        bne @loop
        rts

@loop:  ldy #0                  ; e = bx - box, 24 bits
        lda (pbx),y
        sec
        sbc _sm_box
        sta e
        iny
        lda (pbx),y
        sbc _sm_box+1
        sta e+1
        lda #0
        sbc #0
        sta e+2
        jsr ezoom
        lda e                   ; + BIAS_X: 0..65535, its high byte x
        clc
        adc #<BIAS_X
        lda e+1
        adc #>BIAS_X
        sta sx
        lda e+2
        adc #0
        bne @off
        ldy #0                  ; e = boy - by
        lda _sm_boy
        sec
        sbc (pby),y
        sta e
        iny
        lda _sm_boy+1
        sbc (pby),y
        sta e+1
        lda #0
        sbc #0
        sta e+2
        jsr ezoom
        lda e
        clc
        adc #<BIAS_Y
        lda e+1
        adc #>BIAS_Y
        sta sy
        lda e+2
        adc #0
        bne @off
        lda sy
        cmp #MAP_H
        bcs @off
        ldy #0
        lda sx
        sta (psx),y
        lda sy
        sta (psy),y
        lda _sm_types
        beq @next
        jsr star
        jmp @next
@off:   ldy #0
        lda #$FF
        sta (psy),y

@next:  lda pbx
        clc
        adc #2
        sta pbx
        bcc :+
        inc pbx+1
:       lda pby
        clc
        adc #2
        sta pby
        bcc :+
        inc pby+1
:       lda pty
        clc
        adc #8                  ; sizeof (star64)
        sta pty
        bcc :+
        inc pty+1
:       inc psx
        bne :+
        inc psx+1
:       inc psy
        bne :+
        inc psy+1
:       lda cnt
        bne :+
        dec cnt+1
:       dec cnt
        lda cnt
        ora cnt+1
        beq :+
        jmp @loop
:       rts

; ph_i16 sm_disp_x (ph_i16 u): a universe coordinate (A/X) to the map's
; x, starmap64.c's: the centre's base pixels kept (sm_origin), then
; base (u, KX0) and to_map
_sm_disp_x:
        sta tmp3
        stx tmp4
        jsr _sm_origin
        lda tmp3
        ldx tmp4
        jsr basex
        lda mp+1
        ldx mp+2
        jmp map_x

; ph_i16 sm_disp_y (ph_i16 u)
_sm_disp_y:
        sta tmp3
        stx tmp4
        jsr _sm_origin
        lda tmp3
        ldx tmp4
        jsr basey
        lda mp+1
        ldx mp+2
        jmp map_y

; void sm_origin (void): sm_box, sm_boy: the base pixels of the map's
; centre sm_ox, sm_oy (again only when it moved; zeroed at the start, as
; base (0) is)
_sm_origin:
        lda _sm_ox
        cmp ocx
        bne @x
        lda _sm_ox+1
        cmp ocx+1
        beq @y
@x:     lda _sm_ox
        sta ocx
        ldx _sm_ox+1
        stx ocx+1
        jsr basex
        lda mp+1
        sta _sm_box
        lda mp+2
        sta _sm_box+1
@y:     lda _sm_oy
        cmp ocy
        bne @y2
        lda _sm_oy+1
        cmp ocy+1
        beq @r
@y2:    lda _sm_oy
        sta ocy
        ldx _sm_oy+1
        stx ocy+1
        jsr basey
        lda mp+1
        sta _sm_boy
        lda mp+2
        sta _sm_boy+1
@r:     rts

; base pixels of A/X (clamped to 0..10000) in mp+1, mp+2: starmap64.c's
; base (u, KX0), (u * 1671 + 128) >> 8, the product made of shifts (24
; bits, modulo: the result fits): 1671 = 2048 - 512 + 128 + 8 - 1
basex:  jsr clampu
        lda mu                  ; t = u << 3
        sta mt
        lda mu+1
        sta mt+1
        lda #0
        sta mt+2
        asl mt
        rol mt+1
        rol mt+2
        asl mt
        rol mt+1
        rol mt+2
        asl mt
        rol mt+1
        rol mt+2
        lda #0                  ; P = t << 8 (u << 11)
        sta mp
        lda mt
        sta mp+1
        lda mt+1
        sta mp+2
        lda mu                  ; P -= u << 9: (u << 1) << 8
        asl
        sta ms
        lda mu+1
        rol
        sta ms+1
        sec
        lda mp+1
        sbc ms
        sta mp+1
        lda mp+2
        sbc ms+1
        sta mp+2
        lda mu+1                ; P += u << 7: (u << 8) >> 1
        lsr
        sta ms+1
        lda mu
        ror
        sta ms
        lda #0
        ror
        clc
        adc mp
        sta mp
        lda ms
        adc mp+1
        sta mp+1
        lda ms+1
        adc mp+2
        sta mp+2
        clc                     ; P += t (u << 3)
        lda mp
        adc mt
        sta mp
        lda mp+1
        adc mt+1
        sta mp+1
        lda mp+2
        adc mt+2
        sta mp+2
        jmp psubu               ; P -= u, P += 128

; the same with KY0: (u * 1311 + 128) >> 8, 1311 = 1024 + 256 + 32 - 1
basey:  jsr clampu
        lda mu                  ; P = (u << 2) << 8 (u << 10)
        sta ms
        lda mu+1
        sta ms+1
        asl ms
        rol ms+1
        asl ms
        rol ms+1
        lda #0
        sta mp
        lda ms
        sta mp+1
        lda ms+1
        sta mp+2
        clc                     ; P += u << 8
        lda mp+1
        adc mu
        sta mp+1
        lda mp+2
        adc mu+1
        sta mp+2
        lda mu+1                ; P += u << 5: (u << 8) >> 3
        sta ms+1
        lda mu
        sta ms
        lda #0
        sta mt
        lsr ms+1
        ror ms
        ror mt
        lsr ms+1
        ror ms
        ror mt
        lsr ms+1
        ror ms
        ror mt
        clc
        lda mp
        adc mt
        sta mp
        lda mp+1
        adc ms
        sta mp+1
        lda mp+2
        adc ms+1
        sta mp+2
        jmp psubu               ; P -= u, P += 128

; mu = A/X clamped to 0..10000 (MAX_X_UNIVERSE + 1)
clampu: cpx #$80
        bcc :+
        lda #0                  ; (negative)
        tax
:       sta mu
        stx mu+1
        cmp #<10001             ; mu > 10000?
        txa
        sbc #>10001
        bcc :+
        lda #<10000
        sta mu
        lda #>10000
        sta mu+1
:       rts

; P = P - u + 128
psubu:  sec
        lda mp
        sbc mu
        sta mp
        lda mp+1
        sbc mu+1
        sta mp+1
        lda mp+2
        sbc #0
        sta mp+2
        clc
        lda mp
        adc #128
        sta mp
        bcc :+
        inc mp+1
        bne :+
        inc mp+2
:       rts

; base pixels A/X to the map: (BIAS_X + (b - sm_box) << zoom) / 256
; rounded down, starmap64.c's to_map in 24 bits
map_x:  sec
        sbc _sm_box
        sta e
        txa
        sbc _sm_box+1
        sta e+1
        lda #0
        sbc #0
        sta e+2
        jsr ezoom
        lda e
        clc
        adc #<BIAS_X
        lda e+1
        adc #>BIAS_X
        tay
        lda e+2
        adc #0
        tax
        tya
        rts

; (BIAS_Y + (sm_boy - b) << zoom) / 256
map_y:  sta tmp1
        stx tmp2
        lda _sm_boy
        sec
        sbc tmp1
        sta e
        lda _sm_boy+1
        sbc tmp2
        sta e+1
        lda #0
        sbc #0
        sta e+2
        jsr ezoom
        lda e
        clc
        adc #<BIAS_Y
        lda e+1
        adc #>BIAS_Y
        tay
        lda e+2
        adc #0
        tax
        tya
        rts

; ph_i16 sm_scan (ph_u16 i): the next star from index i (A/X) on at
; sm_sx, sm_sy, or -1: starmap64.c's.  sm_st_x / sm_st_y are read a page
; at a time (sm_n is at most 2 pages)
_sm_scan:
        sta tmp1
        cpx #0
        bne @page1
        lda _sm_n+1             ; page 0: to 256 (0), or to sm_n
        beq @short
        lda #0
        beq @lim                ; (always)
@short: lda _sm_n
        cmp tmp1
        beq @none
        bcc @none
@lim:   sta tmp2
        ldx tmp1
        lda _sm_sx
@l0:    cmp _sm_st_x,x
        beq @h0
@n0:    inx
        cpx tmp2
        bne @l0
        lda tmp2                ; the end of page 0: on to page 1?
        bne @none
        lda #0
        sta tmp1
        beq @p1                 ; (always)
@h0:    ldy _sm_st_y,x
        cpy _sm_sy
        bne @n0
        txa
        ldx #0
        rts
@page1: cpx #1
        bne @none
@p1:    lda _sm_n+1             ; page 1: to sm_n's low byte
        beq @none
        ldx _sm_n
        cpx tmp1
        beq @none
        bcc @none
        stx tmp2
        ldx tmp1
        lda _sm_sx
@l1:    cmp _sm_st_x+256,x
        beq @h1
@n1:    inx
        cpx tmp2
        bne @l1
@none:  lda #$FF
        tax
        rts
@h1:    ldy _sm_st_y+256,x
        cpy _sm_sy
        bne @n1
        txa
        ldx #1
        rts

; e <<= sm_zoom
ezoom:  ldx _sm_zoom
        beq @r
@z:     asl e
        rol e+1
        rol e+2
        dex
        bne @z
@r:     rts

; the star at sx, sy by its type byte: starmap64.c's draw_star
star:   ldy #0
        lda (pty),y
        tay
        lsr                     ; the colour: type >> 5
        lsr
        lsr
        lsr
        lsr
        tax
        lda star_fgs,x
        sta _bm_fgs
        tya                     ; the type: type >> 3 & 3
        lsr
        lsr
        lsr
        and #3
        sta stype
        clc
        adc #PRIO_STAR
        sta _bm_pr
        lda sx
        sta _bm_dx
        lda sy
        sta _bm_dy
        jsr _bm_star_dot_core
        lda stype
        cmp #1                  ; GIANT_STAR: x+1; y+1; x+1, y+1
        bne @super
        ldx sx
        inx
        beq :+
        stx _bm_dx
        jsr _bm_star_dot_core
:       ldy sy
        iny
        cpy #MAP_H
        bcs @r
        sty _bm_dy
        lda sx
        sta _bm_dx
        jsr _bm_star_dot_core
        ldx sx
        inx
        beq @r
        stx _bm_dx
        jmp _bm_star_dot_core
@super: cmp #2                  ; SUPER_GIANT_STAR: x-1; x+1; y-1; y+1
        bne @r
        ldx sx
        beq :+
        dex
        stx _bm_dx
        jsr _bm_star_dot_core
:       ldx sx
        inx
        beq :+
        stx _bm_dx
        jsr _bm_star_dot_core
:       lda sx
        sta _bm_dx
        ldy sy
        beq :+
        dey
        sty _bm_dy
        jsr _bm_star_dot_core
:       ldy sy
        iny
        cpy #MAP_H
        bcs @r
        sty _bm_dy
        jmp _bm_star_dot_core
@r:     rts
.endif ; NO_STARMAP

        .rodata

; each cell row's first byte: in bm_prio, the screen matrix, the bitmap
row_pri_lo:
        .repeat 25, I
        .byte <(_bm_prio + 40 * I)
        .endrep
row_pri_hi:
        .repeat 25, I
        .byte >(_bm_prio + 40 * I)
        .endrep
row_scr_lo:
        .repeat 25, I
        .byte <(BM_SCREEN + 40 * I)
        .endrep
row_scr_hi:
        .repeat 25, I
        .byte >(BM_SCREEN + 40 * I)
        .endrep
row_bm_lo:
        .repeat 25, I
        .byte <(BM_BITMAP + 320 * I)
        .endrep
row_bm_hi:
        .repeat 25, I
        .byte >(BM_BITMAP + 320 * I)
        .endrep

; each glyph of tiny64 (95 of 9 bytes)
glyph_lo:
        .repeat TINY_LAST - TINY_FIRST + 1, I
        .byte <(_tiny64 + 9 * I)
        .endrep
glyph_hi:
        .repeat TINY_LAST - TINY_FIRST + 1, I
        .byte >(_tiny64 + 9 * I)
        .endrep

bitt:   .byte $80, $40, $20, $10, $08, $04, $02, $01
lmask:  .byte $FF, $7F, $3F, $1F, $0F, $07, $03, $01  ; from pixel n on
rmask:  .byte $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF  ; up to pixel n

.ifndef NO_STARMAP
; starmap64.c's star_color, << 4: C_LTBLUE, C_LTGREEN, C_ORANGE,
; C_LTRED, C_WHITE, C_YELLOW
star_fgs:
        .byte 14 << 4, 13 << 4, 8 << 4, 10 << 4, 1 << 4, 7 << 4, 0, 0
.endif
        .bss

ox:     .res 2                  ; the oval
oy:     .res 2
od:     .res 2
oax:    .res 3
oay:    .res 3
mul:    .res 3
qa:     .res 2
qb:     .res 2
xa:     .res 2
xb:     .res 2
ya:     .res 2
yb:     .res 2

tx:     .res 2                  ; the text
tfirst:    .res 2                  ; the first glyph drawn
tend:    .res 2                  ; this glyph's end
tlast:    .res 2                  ; the last drawn's
tdrawn: .res 1
gw:     .res 1                  ; the glyph
gbuf:   .res TINY_HEIGHT
grow:   .res 1
gys:    .res 1
gb0:    .res 1
gb8:    .res 1
gc0:    .res 1
gc1:    .res 1
gr0:    .res 1
gr1:    .res 1

ocx:    .res 2                  ; sm_origin: the centre it has
ocy:    .res 2
mu:     .res 2                  ; basex/y: u,
mp:     .res 3                  ;   the product,
mt:     .res 3                  ;   parts of it
ms:     .res 2
cnt:    .res 2                  ; the stars
e:      .res 3
sx:     .res 1
sy:     .res 1
stype:  .res 1
