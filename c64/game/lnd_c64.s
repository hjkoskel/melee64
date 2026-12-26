;
;  lnd_c64.s - the LANDER program's screen (game/main_lander.c): its
;  raster interrupt and the playfield's copy from the map
;  (game/lnddraw64.h).
;
;  The VIC bank is $C000-$FFFF: screens $C000 (buffer 0) and $C400
;  (buffer 1), the characters $C800, the sprites from $D000 (pointer
;  64).  Multicolour characters, 24 rows, 38 columns.  The screen's rows
;  0..20 are the playfield, scrolled by the hardware both ways; rows 21
;  and 22 the panel, which stays put: under the playfield the VIC is
;  held off its next rows (its bad lines put off a line at a time, FLD)
;  until line PANEL_LINE, whatever the playfield's vertical scroll, the
;  gap black (the background, the idle state's pixels black).
;
;  Two raster interrupts a frame:
;    - TOP_LINE (the lower border): the frame counted; a buffer waiting
;      (ld_flip) shown: the screen, the scroll, the sprites' registers,
;      the colour RAM's changes (each buffer has its list of cells
;      whose colour is not the default, LD_CL_DEF: the shown one's
;      cleared, the new one's set); the playfield's registers;
;    - 214 + its vertical scroll (the playfield's last row): the FLD
;      down to the panel.
;

        .export _ld_irq_on, _ld_copy, _lnd_under_io, _ld_row
        .export _ld_frames, _ld_flip, _ld_show, _ld_ys, _ld_xs, _ld_bg
.ifdef MUS_MODE
        .import _mus_tick           ; music_c64.s
.endif
        .export _ld_sx, _ld_sy, _ld_sc, _ld_sxh, _ld_sen, _ld_sxx, _ld_syx
        .export _ld_cl_lo, _ld_cl_hi, _ld_cl_c, _ld_cl_n, _ld_cc, _ld_cr
        .export _lnd_at, _lnd_at_init, _bm_meets, _bm_set, _bm_near
        .export _lnd_rel_x, _bm_dx, _bm_dy
        .export _node_scan, _ns_lo, _ns_cnt, _ns_node, _obj_step
        .export _rand_mod
        .export _bm_x, _bm_y, _bm_l0, _bm_l1, _bm_l2, _bm_l3
        .import _ld_map, _ld_lev, _lnd_obj_pool, _lnd, _lnd_w, _TFB_Random
        .import popax, popa
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4, sreg

TOP_LINE   = 251
SPLIT_LINE = 214                    ; + the vertical scroll
PANEL_LINE = 231                    ; its first bad line (231 & 7 = 7)
LD_CL_N    = 64                     ; a buffer's colour cells (lnddraw64.h)
LD_CL_DEF  = 8                      ; the default: multicolour, black 11
COLS       = 121                    ; LD_COLS
OBJ_SIZE   = 34                     ; sizeof (lnd_obj)
MAX_OBJ    = 96                     ; LND_MAX_OBJ
MAX_NODES  = 96                     ; LND_MAX_NODES
LND_X      = 2                      ; offsetof (lnd_state, x)
LND_W      = 968                    ; LND_W (lander64.h)
L_GONE     = 75                     ; offsetof (lnd_state, node_gone)
W_N_NODES  = 20                     ; offsetof (lnd_world, n_nodes)
W_NODE     = 21                     ; offsetof (lnd_world, node)
N_SIZE     = 6                      ; sizeof (lnd_node)
N_SCAN     = 0                      ; offsetof (lnd_node, scan_n)
N_X        = 1                      ; offsetof (lnd_node, x)
MAP_WIDTH  = 242
O_X        = 3                      ; offsetof (lnd_obj, x)
O_Y        = 5                      ; offsetof (lnd_obj, y)
O_VEL      = 7                      ; offsetof (lnd_obj, vel)
V_VEC_W    = 1                      ; ph_velocity's (the h ones 2 on)
V_VEC_H    = 3
V_FRACT_W  = 5
V_ERR_W    = 9
V_INCR_W   = 13
VELOCITY_SCALE = 32
BIOLOGICAL_SCAN = 2
ROWS       = 38                     ; LD_ROWS
VIEW_ROWS  = 21

        .bss
_ld_frames: .res 1
_ld_flip:   .res 1                  ; 1: show _ld_show at the next blank
_ld_show:   .res 1
_ld_ys:     .res 1                  ; its scroll (0..7)
_ld_xs:     .res 1
_ld_bg:     .res 3                  ; $D021, $D022, $D023
_ld_sx:     .res 8                  ; the sprites' registers
_ld_sy:     .res 8
_ld_sc:     .res 8
_ld_sxh:    .res 1
_ld_sen:    .res 1
_ld_sxx:    .res 1
_ld_syx:    .res 1
_ld_cl_n:   .res 2
_ld_cc:     .res 1                  ; ld_copy: the map's column, row
_ld_cr:     .res 1                  ; (signed) at the screen's 0, 0
_ns_lo:     .res 1                  ; node_scan (game/lander64.c)
_ns_cnt:    .res 1
_ns_node:   .res 2
_bm_dx:     .res 2                  ; bm_near
_bm_dy:     .res 2
_bm_x:      .res 1                  ; bm_meets
_bm_y:      .res 1
_bm_l0:     .res 1
_bm_l1:     .res 1
_bm_l2:     .res 1
_bm_l3:     .res 1
cur:        .res 1                  ; the buffer shown
zero40:     .res 40                 ; ld_copy: the rows off the map's
t_lo:       .res 1                  ; ... the stores' address
t_hi:       .res 1
off_lo:     .res 1                  ; ... the sources' offset
off_hi:     .res 1
mv:         .res 4                  ; rand_mod: the random number

; (not zeroed: the IRQ reads the first _ld_cl_n; lnd_at's table, made
; by lnd_at_init)
        .segment "LOWBSS"
_ld_cl_lo:  .res 2 * LD_CL_N        ; the buffers' colour cells: $D800 +
_ld_cl_hi:  .res 2 * LD_CL_N        ; offset, the colour
_ld_cl_c:   .res 2 * LD_CL_N
at_lo:      .res MAX_OBJ            ; &lnd_obj_pool[i]
at_hi:      .res MAX_OBJ
        .bss
ys:         .res 1                  ; the frame's scroll
xs:         .res 1
black_at:   .res 1
half:       .res 1                  ; ld_row: the bottom half
last:       .res 1                  ; ... the map's last row
outx:       .res 1                  ; ... the character
cy:         .res 1                  ; ... the cell
tq:         .res 1
cl_end:     .res 1
row:        .res 1
wrap:       .res 1

        .code

; void ld_irq_on (void): the raster interrupts (the machine set up by
; irq_c64.s's irq_install: the ROMs out, the CIAs quiet)
_ld_irq_on:
        sei
        lda #<irq_top
        sta $FFFE
        lda #>irq_top
        sta $FFFF
        lda #TOP_LINE
        sta $D012
        lda $D011
        and #$7F
        sta $D011
        lda #1
        sta $D01A
        sta $D019
        lda #0
        sta cur
        sta _ld_flip
        cli
        rts

irq_top:
        pha
        txa
        pha
        tya
        pha
        lda #$FF
        sta $D019
        inc _ld_frames
        lda _ld_flip
        bne :+
        jmp @regs
:
        ; the shown buffer's colour cells back to the default
        lda cur
        beq :+
        lda #LD_CL_N
:       tay
        clc
        ldx cur
        adc _ld_cl_n,x
        sta cl_end
        jmp @c0t
@c0:    lda _ld_cl_hi,y
        sta @c0s + 2
        lda _ld_cl_lo,y
        sta @c0s + 1
        lda #LD_CL_DEF
@c0s:   sta $FFFF
        iny
@c0t:   cpy cl_end
        bne @c0
        ; the new one's set
        lda _ld_show
        sta cur
        beq :+
        lda #LD_CL_N
:       tay
        clc
        ldx cur
        adc _ld_cl_n,x
        sta cl_end
        jmp @c1t
@c1:    lda _ld_cl_hi,y
        sta @c1s + 2
        lda _ld_cl_lo,y
        sta @c1s + 1
        lda _ld_cl_c,y
@c1s:   sta $FFFF
        iny
@c1t:   cpy cl_end
        bne @c1
        ; the screen: $C000 or $C400, the characters $C800
        lda cur
        asl a
        asl a
        asl a
        asl a
        ora #$02
        sta $D018
        ldx #7
        ldy #14
:       lda _ld_sx,x
        sta $D000,y
        lda _ld_sy,x
        sta $D001,y
        lda _ld_sc,x
        sta $D027,x
        dey
        dey
        dex
        bpl :-
        lda _ld_sxh
        sta $D010
        lda _ld_sxx
        sta $D01D
        lda _ld_syx
        sta $D017
        lda _ld_sen
        sta $D015
        lda _ld_ys
        sta ys
        lda _ld_xs
        sta xs
        lda #0
        sta _ld_flip
@regs:
        ; the playfield: 24 rows, the screen on, its scroll
        lda ys
        ora #$10
        sta $D011
        lda xs
        ora #$10
        sta $D016
        lda _ld_bg
        sta $D021
        lda _ld_bg + 1
        sta $D022
        lda _ld_bg + 2
        sta $D023
        lda ys
        clc
        adc #SPLIT_LINE
        sta $D012
        adc #1                      ; 215 + ys: the playfield's last
        sta black_at                ; line (black from its right border)
        lda #<irq_split
        sta $FFFE
        lda #>irq_split
        sta $FFFF
        pla
        tay
        pla
        tax
        pla
        rti

; the playfield's last row: each line's vertical scroll two lines on, so
; that no line is a bad line, down to line PANEL_LINE - 2 (the scroll
; then PANEL_LINE's: the panel's first row starts there)
irq_split:
        pha
        txa
        pha
        lda #$FF
        sta $D019
@line:  ldx $D012
        txa
        clc
        adc #2
        and #7
        ora #$10
        sta $D011
        cpx black_at
        bcc :+
        ; black, once (each colour register's write a grey dot on the
        ; VIC-II 8565), the multicolours too (the idle byte, $FFFF's,
        ; below the playfield black): written in the right border.  Here
        ; the line's cycle 29..35 (its start seen at 0..6, the scroll's
        ; 23 cycles); 23 more: $D021 at 58..64, the others into the next
        ; line's left border
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        bit $00
        lda #0
        sta $D021
        sta $D022
        sta $D023
        lda #$FF
        sta black_at
:       cpx #PANEL_LINE - 2
        bcs @done
:       cpx $D012
        beq :-
        bne @line
@done:  lda #$10                    ; the panel: not scrolled
        sta $D016
        lda #TOP_LINE
        sta $D012
        lda #<irq_top
        sta $FFFE
        lda #>irq_top
        sta $FFFF
.ifdef MUS_MODE
        tya                         ; the music (no line timed after it
        pha                         ; until irq_top's)
        jsr _mus_tick
        pla
        tay
.endif
        pla
        tax
        pla
        rti

; lnd_obj *__fastcall__ lnd_at (ph_u8 i): &lnd_obj_pool[i] (i <
; MAX_OBJ), from the table lnd_at_init makes
_lnd_at:
        tay
        lda at_lo,y
        ldx at_hi,y
        rts

; void lnd_at_init (void): lnd_at's table
.assert MAX_OBJ * OBJ_SIZE < $10000, error, "lnd_at: the pool"
_lnd_at_init:
        lda #<_lnd_obj_pool
        ldx #>_lnd_obj_pool
        ldy #0
:       sta at_lo,y
        pha
        txa
        sta at_hi,y
        pla
        clc
        adc #OBJ_SIZE
        bcc :+
        inx
:       iny
        cpy #MAX_OBJ
        bne :--
        rts

; ph_i16 __fastcall__ lnd_rel_x (ph_i16 x): x - lnd.x, wrapped into
; -LND_W / 2 .. LND_W / 2 - 1 (game/lander64.c's; |x - lnd.x| < LND_W)
H = LND_W / 2
.assert LND_W = 2 * H, error, "lnd_rel_x: LND_W even"
_lnd_rel_x:
        sec
        sbc _lnd + LND_X
        tay
        txa
        sbc _lnd + LND_X + 1
        tax
        tya
        clc
        adc #<H
        txa
        adc #>H
        bpl @lo_ok                  ; x >= -H
        tya
        clc
        adc #<LND_W
        tay
        txa
        adc #>LND_W
        tax
        tya
        rts
@lo_ok: tya
        sec
        sbc #<H
        txa
        sbc #>H
        bmi @ok                     ; x < H
        tya
        sec
        sbc #<LND_W
        tay
        txa
        sbc #>LND_W
        tax
@ok:    tya
        rts

; ph_u8 __fastcall__ node_scan (ph_u8 k): game/lander64.c's: from node
; k on, the first not gone, its cell in the window (d = x - _ns_lo, +
; MAP_WIDTH if below, under _ns_cnt) and not biological, its address in
; _ns_node; lnd_w.n_nodes if none
.assert MAX_NODES * N_SIZE < $10000 && MAX_NODES < 128, error, "node_scan"
_node_scan:
        tax
        asl a                       ; 2 k (k < 128: the carry clear)
        sta tmp1
        lda #0
        sta ptr1 + 1
        lda tmp1
        asl a                       ; 4 k
        rol ptr1 + 1                ; (the carry clear)
        adc tmp1                    ; 6 k
        bcc :+
        inc ptr1 + 1
        clc
:       adc #<(_lnd_w + W_NODE)
        sta ptr1
        lda ptr1 + 1
        adc #>(_lnd_w + W_NODE)
        sta ptr1 + 1
@node:  cpx _lnd_w + W_N_NODES
        bcs @end
        lda _lnd + L_GONE,x
        bne @next
        ldy #N_X
        lda (ptr1),y
        sec
        sbc _ns_lo
        bcs :+
        adc #MAP_WIDTH              ; (below: the carry clear)
:       cmp _ns_cnt
        bcs @next
        ldy #N_SCAN
        lda (ptr1),y
        and #$E0
        cmp #BIOLOGICAL_SCAN << 5
        bne @found
@next:  lda ptr1
        clc
        adc #N_SIZE
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       inx
        bne @node                   ; (always)
@found: lda ptr1
        sta _ns_node
        lda ptr1 + 1
        sta _ns_node + 1
@end:   txa
        ldx #0
        rts

; ph_u8 __fastcall__ obj_step (lnd_obj *o): game/lander64.c's: its
; velocity's next step (ph_velocity_get_next: phys_c64.s's gncomp)
; added to o->x, o->y; 1 if it moved.  The w part and x, then the same
; 2 bytes on: the h part and y
.assert O_Y = O_X + 2 && V_VEC_H = V_VEC_W + 2, error, "obj_step: h 2 on"
_obj_step:
        sta ptr1
        stx ptr1 + 1
        jsr step_c
        sta mv
        lda ptr1
        clc
        adc #2
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       jsr step_c
        ora mv
        beq :+
        lda #1
:       ldx #0
        rts

; a component (ptr1: o, or o + 2): e = error + fract (a byte); d =
; vector, + (signed) incr's low byte and e - 32 if e >= 32; error = e;
; the place + d; A: d's bytes ORed
step_c:
        ldy #O_VEL + V_FRACT_W
        lda (ptr1),y
        ldy #O_VEL + V_ERR_W
        clc
        adc (ptr1),y
        ldx #0                      ; (the step: none)
        stx tmp2
        cmp #VELOCITY_SCALE
        bcc :++
        sbc #VELOCITY_SCALE
        sta tmp1
        ldy #O_VEL + V_INCR_W
        lda (ptr1),y
        sta tmp2
        bpl :+
        dex
:       lda tmp1
:       ldy #O_VEL + V_ERR_W
        sta (ptr1),y
        iny
        lda #0
        sta (ptr1),y
        ldy #O_VEL + V_VEC_W
        lda (ptr1),y
        clc
        adc tmp2
        sta tmp3
        iny
        txa
        adc (ptr1),y
        sta tmp4
        ldy #O_X
        lda (ptr1),y
        clc
        adc tmp3
        sta (ptr1),y
        iny
        lda (ptr1),y
        adc tmp4
        sta (ptr1),y
        lda tmp3
        ora tmp4
        rts

; ph_u8 bm_near (void): _bm_dx, _bm_dy in -128..127 (a high byte its
; low byte's sign: high + bit 7 wraps to 0): then _bm_x, _bm_y them +
; 128, and 1; else 0
_bm_near:
        lda _bm_dx
        asl a
        lda _bm_dx + 1
        adc #0
        bne @no
        lda _bm_dy
        asl a
        lda _bm_dy + 1
        adc #0
        bne @no
        lda _bm_dx
        eor #$80
        sta _bm_x
        lda _bm_dy
        eor #$80
        sta _bm_y
        ldx #0
        lda #1
        rts
@no:    lda #0
        tax
        rts

; void __fastcall__ bm_set (const ph_s8 *a): bm_meets' box, its values
; + 128
_bm_set:
        sta ptr1
        stx ptr1 + 1
        ldy #3
:       lda (ptr1),y
        eor #$80
        sta _bm_l0,y
        dey
        bpl :-
        rts

; ph_u8 __fastcall__ rand_mod (ph_u8 d): TFB_Random () % d (1 <= d <=
; 128): its 32 bits' remainder, the top bit first (the remainder below
; d: twice it and a bit below 256)
_rand_mod:
        sta tmp3
        jsr _TFB_Random
        sta mv
        stx mv + 1
        lda sreg
        sta mv + 2
        lda sreg + 1
        sta mv + 3
        lda #0
        ldx #3
@byte:  pha
        lda mv,x
        sta tmp1
        pla
        ldy #8
@bit:   asl tmp1
        rol a
        cmp tmp3
        bcc :+
        sbc tmp3
:       dey
        bne @bit
        dex
        bpl @byte
        ldx #0
        rts

; ph_u8 __fastcall__ bm_meets (const ph_s8 *b): game/lander64.c's (box
; b, the other's values + 128 in _bm_l0.._bm_l3, b's place relative to
; it + 128 in _bm_x, _bm_y): b's x span not empty (b[2] >= b[0],
; signed), L0 - b[2] <= X <= L2 - b[0], L1 - b[3] <= Y <= L3 - b[1]
_bm_meets:
        sta ptr1
        stx ptr1 + 1
        ldy #0
        lda (ptr1),y
        sta tmp1                    ; b[0]
        ldy #2
        lda (ptr1),y                ; b[2]
        sec
        sbc tmp1
        bvc :+
        eor #$80
:       bmi @no                     ; b[2] < b[0]
        lda _bm_l0
        sec
        sbc (ptr1),y                ; - b[2]
        sta tmp2
        lda _bm_x
        cmp tmp2
        bcc @no
        lda _bm_l2
        sec
        sbc tmp1                    ; - b[0]
        cmp _bm_x
        bcc @no
        ldy #3
        lda _bm_l1
        sec
        sbc (ptr1),y                ; - b[3]
        sta tmp2
        lda _bm_y
        cmp tmp2
        bcc @no
        ldy #1
        lda _bm_l3
        sec
        sbc (ptr1),y                ; - b[1]
        cmp _bm_y
        bcc @no
        ldx #0
        lda #1
        rts
@no:    ldx #0
        txa
        rts

; void __fastcall__ ld_copy (unsigned char buf): the playfield's rows of
; buffer buf from the map, the screen's 0, 0 the map's _ld_cc, _ld_cr
; (the rows above and below the map: character 0).  Column by column,
; from 39 down: @blk's VIEW_ROWS lda abs,y / sta abs,y, their addresses
; set first: the stores' the buffer's rows, the loads' the map's rows
; at _ld_cc; past the map's edge (wrap = COLS - _ld_cc < 40) the loads'
; set again for the columns wrap..39, from the rows' starts
_ld_copy:
        ldx #$C0
        cmp #0
        beq :+
        ldx #$C4
:       stx t_hi
        lda #0
        sta t_lo
        tax
@dst:   lda t_lo
        sta @blk + 4,x
        clc
        adc #40
        sta t_lo
        lda t_hi
        sta @blk + 5,x
        adc #0
        sta t_hi
        txa
        clc
        adc #6
        tax
        cpx #VIEW_ROWS * 6
        bne @dst
        lda #COLS
        sec
        sbc _ld_cc
        sta wrap                    ; the columns before the map wraps
        cmp #40
        bcs @one
        ; the columns wrap..39: the rows' starts (_ld_cc - COLS)
        lda _ld_cc
        sec
        sbc #COLS
        sta off_lo
        lda #$FF
        sta off_hi
        jsr @src
        ldy wrap
        dey
        sty @lim + 1                ; down to wrap
        ldy #39
        jsr @copy
        lda wrap
        bne @first                  ; (wrap >= 1: _ld_cc < COLS)
@one:   lda #40
@first: tay
        dey                         ; min (wrap, 40) - 1 down to 0
        lda #$FF
        sta @lim + 1
        lda _ld_cc
        sta off_lo
        lda #0
        sta off_hi
        tya
        pha
        jsr @src
        pla
        tay
        ; (fall through: the last pass)
@copy:
@blk:
        .repeat VIEW_ROWS
        lda $FFFF,y
        sta $FFFF,y
        .endrepeat
        dey
@lim:   cpy #$FF
        beq :+
        jmp @copy
:       rts

; the loads' addresses: row r's the map's row _ld_cr + r (signed) +
; off_hi:off_lo, or zero40 off the map
@src:   lda _ld_cr
        sta row
        ldx #0
@s:     lda row
        cmp #ROWS                   ; (negative: >= $80, off too)
        bcs @z
        tay
        lda rows_lo,y
        clc
        adc off_lo
        sta @blk + 1,x
        lda rows_hi,y
        adc off_hi
        sta @blk + 2,x
        jmp @n
@z:     lda #<zero40
        sta @blk + 1,x
        lda #>zero40
        sta @blk + 2,x
@n:     inc row
        txa
        clc
        adc #6
        tax
        cpx #VIEW_ROWS * 6
        bne @s
        rts

.ifdef LND_RCHK
; the check's cycle counts (main_lander.c, tools/vicelander.py): CIA 2's
; timers A and B as one 32-bit down counter
        .export _lnd_cyc_start, _lnd_cyc, _g_lnd_cyc
        .bss
_g_lnd_cyc: .res 16                 ; 4 counters (unsigned long)
cyc_now:    .res 4
cyc_last:   .res 4
        .code

; void lnd_cyc_start (void): the timers from $FFFFFFFF, cyc_last now
_lnd_cyc_start:
        lda #0
        sta $DD0F
        sta $DD0E
        lda #$FF
        sta $DD04
        sta $DD05
        sta $DD06
        sta $DD07
        lda #$51                    ; B: A's underflows, loaded, on
        sta $DD0F
        lda #$11                    ; A: the cycles, loaded, on
        sta $DD0E
        jsr cyc_read
        ldx #3
:       lda cyc_now,x
        sta cyc_last,x
        dex
        bpl :-
        rts

; the timers into cyc_now (B read again: A underflowed meanwhile)
cyc_read:
        lda $DD06
        sta cyc_now + 2
        lda $DD07
        sta cyc_now + 3
        lda $DD05
        sta cyc_now + 1
        lda $DD04
        sta cyc_now
        lda $DD06
        cmp cyc_now + 2
        bne cyc_read
        lda $DD07
        cmp cyc_now + 3
        bne cyc_read
        rts

; void __fastcall__ lnd_cyc (ph_u8 k): the cycles since the last call
; (cyc_last - cyc_now) added to counter k
_lnd_cyc:
        asl a
        asl a
        pha
        jsr cyc_read
        pla
        tax
        ldy #0
        sec
:       lda cyc_last,y              ; cyc_last - cyc_now (iny, tya,
        sbc cyc_now,y               ; eor: the carry kept)
        sta cyc_last,y
        iny
        tya
        eor #4
        bne :-
        ldy #0
        clc
:       lda _g_lnd_cyc,x
        adc cyc_last,y
        sta _g_lnd_cyc,x
        inx
        iny
        tya
        eor #4
        bne :-
        ldx #3
:       lda cyc_now,x
        sta cyc_last,x
        dex
        bpl :-
        rts
.endif

; void __fastcall__ ld_row (ph_u8 y, const ph_s8 *cells): the
; elevation map's row y into the map's row y / 2 (game/lnddraw64.c's,
; the host's): two cells a character's half, t = 3 level (the left) +
; level (the right); the top half 9 t (the last row, with none below:
; 10 t), the bottom half + t
_ld_row:
        sta ptr1
        stx ptr1 + 1
        jsr popa
        tax
        and #1
        sta half
        lda #0
        cpx #74                     ; MAP_HEIGHT - 1
        bne :+
        lda #1
:       sta last
        txa
        lsr a
        tax
        lda rows_lo,x
        sta ptr2
        lda rows_hi,x
        sta ptr2 + 1
        lda #0
        sta outx
        tay
@cell:  lda (ptr1),y                ; t
        tax
        lda _ld_lev,x
        sta tq
        asl a
        adc tq                      ; (C clear: levels 0..2)
        sta tq
        iny
        lda (ptr1),y
        tax
        lda _ld_lev,x
        adc tq
        sta tq
        iny
        sty cy
        ldy outx
        ldx half
        bne @bot
        asl a                       ; 9 t
        asl a
        asl a
        adc tq
        ldx last
        beq :+
        adc tq
:       sta (ptr2),y
        jmp @next
@bot:   clc
        adc (ptr2),y
        sta (ptr2),y
@next:  inc outx
        ldy cy
        cpy #2 * COLS
        bne @cell
        rts

; void __fastcall__ lnd_under_io (ph_u8 *dst, const ph_u8 *src): a
; sprite's 63 bytes, with the I/O out (game/lander64.c: the collisions'
; masks, the frames under it)
_lnd_under_io:
        sta ptr1
        stx ptr1 + 1
        jsr popax
        sta ptr2
        stx ptr2 + 1
        ldy #62
        php
        sei
        lda #$34
        sta $01
:       lda (ptr1),y
        sta (ptr2),y
        dey
        bpl :-
        lda #$35
        sta $01
        plp
        rts

        .rodata
rows_lo:
        .repeat ROWS, I
        .byte <(_ld_map + I * COLS)
        .endrepeat
rows_hi:
        .repeat ROWS, I
        .byte >(_ld_map + I * COLS)
        .endrepeat
