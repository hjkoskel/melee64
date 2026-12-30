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

.ifndef NO_LINES                    ; (SOLARSYS draws none)
        .export _bm_hline_core, _bm_vline_core
.endif
.ifndef NO_OVAL                     ; (ORBIT draws none)
        .export _bm_oval_core, _bm_oval_run, _bm_oval_large, _bm_osmax
        .export _bm_ostop
        .export bm_orow, bm_opt, bm_spt, bitt
        .import _square_root, umul16x16r32, udiv32by16r16m
.endif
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

.ifndef NO_OVAL
.macro  STAX v
        sta v
        stx v+1
.endmacro
.macro  LDAX v
        lda v
        ldx v+1
.endmacro

; bitmap64.c's bm_oval_core: the midpoint circle of radius bm_rx, x and
; y scaled by bm_frac / 256 kept as running sums (oax, oay: 24 bits);
; its state at x 0 (bm_oval_run walks it)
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
        jmp oay_set             ; oay = rx * frac

; the walk from its state (bm_ox ...) while x <= y and x <= bm_ostop
_bm_oval_run:
@loop:  lda oy                  ; while x <= y
        cmp ox
        lda oy+1
        sbc ox+1
        bcc @done
        lda _bm_ostop           ; and x <= bm_ostop
        cmp ox
        lda _bm_ostop+1
        sbc ox+1
        bcs @go
@done:  rts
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

        lda ya                  ; y + qb
        ldx ya+1
        jsr oline
        lda yb                  ; y - qb
        ldx yb+1

; the points xa, xb of row A (X its high byte), those on the map
oline:  cpx #0
        bne @r
        cmp #MAP_H
        bcs @r
        ldx xa+1
        bne @b
        jsr orow
        lda xa
        jsr opt
        lda xb+1
        bne @r
        lda xb
        jmp opt
@b:     ldx xb+1                ; (xa off the map)
        bne @r
        jsr orow
        lda xb
        jmp opt
@r:     rts

; the row A of a point on the map: its cells' priorities and colours
; (ptr1, ptr2) and its line of the bitmap (ptr3) for opt
bm_orow:
orow:   tay
        and #7
        sta ol_y
        tya
        lsr
        lsr
        lsr
        tax
        lda row_pri_lo,x
        sta ptr1
        lda row_pri_hi,x
        sta ptr1+1
        lda row_scr_lo,x
        sta ptr2
        lda row_scr_hi,x
        sta ptr2+1
        lda row_bm_lo,x         ; (a multiple of 8: the bitmap's rows
        ora ol_y                ;   are 320 bytes from an 8K boundary)
        sta ptr3
        lda row_bm_hi,x
        sta ptr3+1
        rts

; an oval's point at x A on orow's row: odot's (cell, then plot), with
; the row's pointers made once; bm_spt: bm_star_dot_core's (the pixel
; always).  (Also SOLARSYS's stamps, game/ssr_c64.s: bm_orow, bm_opt.)
bm_opt:
opt:    tax
        lsr
        lsr
        lsr
        tay
        lda _bm_pr
        cmp (ptr1),y            ; C: bm_pr >= the cell's
        bcc oret
        sta (ptr1),y
        lda (ptr2),y
        and #$0F
        ora _bm_fgs
        sta (ptr2),y
oplot:  txa
        and #$F8
        tay
        txa
        and #7
        tax
        lda (ptr3),y
        ora bitt,x
        sta (ptr3),y
oret:   rts

bm_spt: tax
        lsr
        lsr
        lsr
        tay
        lda _bm_pr
        cmp (ptr1),y
        bcc oplot
        sta (ptr1),y
        lda (ptr2),y
        and #$0F
        ora _bm_fgs
        sta (ptr2),y
        jmp oplot

; bitmap64.c's bm_oval_large (its C is the host's): a large oval's walk,
; only the steps of each half of its points that may be on the map.
; The walk's state at a step x: y the largest with y^2 - y < r^2 - x^2,
; d = (x + 1)^2 + y^2 - y - r^2 (the steps between draw nothing).
; bm_oval_core has set it at x 0; _bm_osmax is r * frac / 256.  The
; points (cx +- x, cy +- y scaled) show for x in XL..XH (the columns)
; and y in SA..SB (the rows, unscaled); the points (cx +- y, cy +- x
; scaled) for x in SA..SB and y in XL..XH.

; the variables: ov + these (words, signed)
OV_R2   = 0                         ; r^2 (4 bytes)
OV_XL   = 4
OV_XH   = 6
OV_SA   = 8                         ; then the second half's steps,
OV_SB   = 10
OV_A1   = 12                        ;   the first's (after them)
OV_B1   = 14
OV_T    = 16
OV_RX   = 20
OV_SM   = 22                        ; _bm_osmax
OV_C    = 24                        ; span's c, n
OV_N    = 26
OV_Q    = 28                        ; (4 bytes)
OV_RA   = 32
OV_RB   = 34
OV_SIZE = 36

; N: ov,y < ov,x (signed)
slt:    lda ov,y
        cmp ov,x
        lda ov+1,y
        sbc ov+1,x
        bvc ret
        eor #$80
ret:    rts

; ov,x = min (ov,x, ov,y); max
smin:   jsr slt
        bpl ret
copy:   lda ov,y
        sta ov,x
        lda ov+1,y
        sta ov+1,x
        rts
smax:   lda ov,x
        cmp ov,y
        lda ov+1,x
        sbc ov+1,y
        bvc :+
        eor #$80
:       bmi copy
        rts

_bm_oval_large:
        lda _bm_rx+1                ; below 128, or frac 0: the whole walk
        bne :+
        lda _bm_rx
        bmi :+
@all:   lda #$FF
        sta _bm_ostop
        sta _bm_ostop+1
        jmp _bm_oval_run
:       lda _bm_frac
        beq @all
        LDAX _bm_rx                 ; r^2
        STAX ov+OV_RX
        STAX ptr1
        jsr umul16x16r32
        STAX ov+OV_R2
        lda sreg
        sta ov+OV_R2+2
        lda sreg+1
        sta ov+OV_R2+3
        lda #0                      ; XL..XH: the columns
        ldx #1
        STAX ov+OV_N
        LDAX _bm_cx
        ldy #OV_XL
        jsr span
        lda #MAP_H                  ; SA..SB: the rows (scaled)
        ldx #0
        STAX ov+OV_N
        LDAX _bm_cy
        ldy #OV_SA
        jsr span
        ldx #OV_SB                  ; (none scaled above bm_osmax)
        ldy #OV_SM
        jsr smin
        ldx #OV_XH
        ldy #OV_RX
        jsr smin
        ldx #OV_SA                  ; none: done (bm_oval's test has it)
        ldy #OV_SB
        jsr slt
        bmi @r
        ldx #OV_XL
        ldy #OV_RX
        jsr slt
        bpl :+
@r:     rts
:
        ldx _bm_frac                ; SA * 256 / frac, rounded up
        dex
        ldy #OV_SA
        jsr unscale
        ldx #$FF                    ; (SB * 256 + 255) / frac
        ldy #OV_SB
        jsr unscale
        ldx #OV_SB
        ldy #OV_RX
        jsr smin
        ldx #3                      ; the first half: XL..XH,
:       lda ov+OV_XL,x
        sta ov+OV_A1,x
        dex
        bpl :-
        ldx #OV_A1                  ;   its y in SA..SB
        ldy #OV_SA
        jsr yinv
        ldx #OV_SA                  ; the second: SA..SB, its y in XL..XH
        ldy #OV_XL
        jsr yinv
        ldx #OV_SA                  ; the first first
        ldy #OV_A1
        jsr slt
        bpl :++
        ldx #3
:       lda ov+OV_SA,x
        ldy ov+OV_A1,x
        sta ov+OV_A1,x
        tya
        sta ov+OV_SA,x
        dex
        bpl :-
:       ldx #OV_SA
        jsr steps
        ldx #OV_A1
        ; (falls through)

; the walk's steps ov,x .. ov+2,x (from where it is, if past the first)
steps:  stx ol_d
        inx
        inx
        ldy #OV_RX
        jsr smin                    ; (to r: past the walk's end a jump
                                    ; finds y < x, and it stops)
        txa
        tay
        ldx ol_d
        jsr slt                     ; none
        bmi @r
        LDAX ox
        STAX ov+OV_T
        ldx #OV_T
        jsr slt                     ; all walked
        bpl :+
@r:     rts
:
        ldx ol_d                    ; the first ahead: the jump
        ldy #OV_T
        jsr slt
        bpl :+
        lda ov,x
        pha
        lda ov+1,x
        tax
        pla
        jsr jump
:       ldx ol_d
        lda ov+2,x
        sta _bm_ostop
        lda ov+3,x
        sta _bm_ostop+1
        jmp _bm_oval_run

; ov,y = (ov,y * 256 + X) / frac
unscale:
        stx ptr1
        sty ol_d
        lda ov,y
        sta ptr1+1
        lda ov+1,y
        sta ptr2
        lda #0
        sta ptr2+1
        sta ptr3+1
        lda _bm_frac
        sta ptr3
        jsr udiv32by16r16m
        ldy ol_d
        sta ov,y
        txa
        sta ov+1,y
        rts

; the steps ov,x .. ov+2,x limited to those whose y is in ov,y .. ov+2,y:
; from the first whose y is at most the last, to the last whose y is at
; least the first
yinv:   stx ol_d
        sty ol_s
        lda ov+2,y
        ldx ov+3,y
        STAX ov+OV_RA               ; root_below (b, b + 1) + 1
        clc
        adc #1
        bcc :+
        inx
:       STAX ov+OV_RB
        jsr root_below
        clc
        adc #1
        bcc :+
        inx
:       STAX ov+OV_T
        ldx ol_d
        ldy #OV_T
        jsr smax
        ldy ol_s                    ; root_below (a, a - 1) (a 0, 1:
        lda ov,y                    ; r - 1, after the walk's end)
        ldx ov+1,y
        STAX ov+OV_RA
        sec
        sbc #1
        bcs :+
        dex
:       STAX ov+OV_RB
        jsr root_below
        STAX ov+OV_T
        ldx ol_d
        inx
        inx
        ldy #OV_T
        jmp smin

; isqrt (r^2 - ra rb - 1); -1 if ra rb >= r^2
root_below:
        LDAX ov+OV_RB
        STAX ptr1
        LDAX ov+OV_RA
        jsr umul16x16r32
        clc                         ; r^2 + ~t = r^2 - t - 1, carry if >= 0
        eor #$FF
        adc ov+OV_R2
        sta ov+OV_Q
        txa
        eor #$FF
        adc ov+OV_R2+1
        tax
        lda sreg
        eor #$FF
        adc ov+OV_R2+2
        sta sreg
        lda sreg+1
        eor #$FF
        adc ov+OV_R2+3
        sta sreg+1
        bcc :+
        lda ov+OV_Q
        jmp _square_root
:       lda #$FF
        tax
        rts

; the walk's state at step A/X (<= r): y = (m >> 1) + (m & 1), m = isqrt (4
; (r^2 - x^2)); d = x^2 + 2x + 1 + y (y - 1) - r^2 (16 bits)
jump:   STAX ox
        STAX ptr1
        jsr umul16x16r32
        STAX ov+OV_RA               ; (x^2's low word)
        sec
        lda ov+OV_R2
        sbc ov+OV_RA
        sta ov+OV_Q
        lda ov+OV_R2+1
        sbc ov+OV_RA+1
        sta ov+OV_Q+1
        lda ov+OV_R2+2
        sbc sreg
        sta ov+OV_Q+2
        lda ov+OV_R2+3
        sbc sreg+1
        ldy #2
:       asl ov+OV_Q
        rol ov+OV_Q+1
        rol ov+OV_Q+2
        rol a
        dey
        bne :-
        sta sreg+1
        lda ov+OV_Q+2
        sta sreg
        LDAX ov+OV_Q
        jsr _square_root
        stx oy+1
        lsr oy+1
        ror a
        sta oy
        bcc :+
        inc oy
        bne :+
        inc oy+1
:       LDAX oy                     ; y (y - 1)
        STAX ptr1
        sec
        sbc #1
        bcs :+
        dex
:       jsr umul16x16r32
        clc                         ; + x^2
        adc ov+OV_RA
        sta od
        txa
        adc ov+OV_RA+1
        sta od+1
        lda ox                      ; + 2x + 1
        asl
        tax
        lda ox+1
        rol
        tay
        sec
        txa
        adc od
        sta od
        tya
        adc od+1
        sta od+1
        sec                         ; - r^2
        lda od
        sbc ov+OV_R2
        sta od
        lda od+1
        sbc ov+OV_R2+1
        sta od+1
        LDAX ox                     ; x * frac, y * frac
        jsr mulf
        STAX oax
        lda sreg
        sta oax+2
oay_set:
        LDAX oy
        jsr mulf
        STAX oay
        lda sreg
        sta oay+2
        rts

; A/X * frac: A/X, sreg
mulf:   ldy _bm_frac
        sty ptr1
        ldy #0
        sty ptr1+1
        jmp umul16x16r32

; ov,y .. ov+2,y: the t >= 0 with c + t or c - t in 0..n-1 (c: A/X):
; with v = n - 1 - c, max (0, -min (c, v)) .. max (c, v)
span:   STAX ov+OV_C
        clc                         ; v = n + ~c
        eor #$FF
        adc ov+OV_N
        sta ov+OV_T
        txa
        eor #$FF
        adc ov+OV_N+1
        sta ov+OV_T+1
        lda ov+OV_C
        sta ov,y
        sta ov+2,y
        lda ov+OV_C+1
        sta ov+1,y
        sta ov+3,y
        tya
        tax
        ldy #OV_T
        jsr smin
        inx
        inx
        jsr smax
        dex
        dex
        lda #0
        ldy ov+1,x
        bmi :+
        sta ov,x                    ; (min >= 0: 0)
        sta ov+1,x
        rts
:       sec                         ; -min
        sbc ov,x
        sta ov,x
        lda #0
        sbc ov+1,x
        sta ov+1,x
        rts
.endif ; NO_OVAL

.ifndef NO_LINES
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
.endif ; NO_LINES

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
.ifndef NO_OVAL
_bm_ostop:
        .res 2
ov:     .res OV_SIZE            ; (bm_oval_large's)
_bm_osmax = ov + OV_SM
ol_d:   .res 1
ol_s:   .res 1
ol_y:   .res 1                      ; (orow)
.endif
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
