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
        .export _ld_ptrs
.ifdef MUS_MODE
        .import _mus_tick           ; music_c64.s
.endif
        .export _ld_sx, _ld_sy, _ld_sc, _ld_sxh, _ld_sen, _ld_sxx, _ld_syx
        .export _ld_cl_lo, _ld_cl_hi, _ld_cl_c, _ld_cl_n, _ld_cc, _ld_cr
        .export _lnd_at, _lnd_at_init, _bm_meets, _bm_set, _bm_near
        .export _lnd_rel_x, _bm_dx, _bm_dy
        .export _node_scan, _ns_lo, _ns_cnt, _ns_node, _obj_step
        .export _rand_mod, _sprites, _ld_rot, _lc_scan
        .export _mm_rows, _mm_dx, _mm_dy
        .export rows_lo, rows_hi    ; (game/lndfind_c64.s)
        .export _bm_x, _bm_y, _bm_l0, _bm_l1, _bm_l2, _bm_l3
        .import _ld_map, _ld_lev, _lnd_obj_pool, _lnd, _lnd_w, _TFB_Random
        .import _lnd_head, _lnd_spr_col, _lnd_life_col, _lnd_life_x2
        .import _lnd_life_anchor, _lnd_spr_box, _lnd_life_box, _lnd_lava_box
        .import _mask_a, _mask_b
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
; sprites (main_lander.c's screen; data/lander64.h's frames)
L_Y        = 4                      ; offsetof (lnd_state, y)
L_OFFSET   = 6                      ; ... offset
L_FACING   = 8                      ; ... facing
L_CREW     = 26                     ; ... crew
L_SHIELD   = 27                     ; ... shield_hit
L_DAMAGE   = 28                     ; ... damage
O_KIND     = 0                      ; offsetof (lnd_obj, kind)
O_FLAGS    = 1
O_NEXT     = 2
O_HP       = 27                     ; ... hit_points
O_FACING   = 29
O_FRAME    = 30
O_FLASH    = 31
O_TYPE     = 33
LND_NONE   = $FF
LF_GONE    = 2
LK_LIFE    = 1
LK_SHOT    = 2
LK_QUAKE   = 3
LK_LAVA    = 4
LK_LIGHTNING = 5
LK_EXPLOSION = 6
LND_EXPL_FRAME = 46
LS_LANDER  = 0
LS_LANDER_AX = 11
LS_LANDER_AY = 10
LS_SHOT    = 16
LS_SHOT_AX = 11
LS_SHOT_AY = 10
LS_EXPL    = 32
LS_EXPL_AX = 10
LS_EXPL_AY = 7
LS_QUAKE   = 42
LS_QUAKE_AX = 11
LS_QUAKE_AY = 10
LS_LIGHT   = 65
LS_LIGHT_AX = -3
LS_LIGHT_AY = 23
LS_CAN     = 75
LS_CAN_AX  = 11
LS_CAN_AY  = 10
LS_COUNT   = 79
SPR_PTR    = 64                     ; main_lander.c's
LANDER_SX  = 160
LANDER_LINE = 135
SP_TOP     = 55                     ; main_lander.c's TOP_LINE
SP_LAST    = 215                    ; ... LAST_LINE

        .bss
_ld_frames: .res 1
_ld_flip:   .res 1                  ; 1: show _ld_show at the next blank
_ld_show:   .res 1
_ld_ptrs:   .res 1                  ; 1: _ld_show is the buffer shown;
                                    ; the sprites' pointers from the other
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
db_ok:      .res 1                  ; ... 1: the stores' addresses set,
db_buf:     .res 1                  ; for this buffer
mv:         .res 4                  ; rand_mod: the random number
sp_back:    .res 1                  ; sprites: the buffer
sp_s:       .res 1                  ; ... the next sprite
sp_skip:    .res 1                  ; ... the elements passed over
_ld_rot:    .res 1                  ; ... their turn (too many)
sp_g:       .res 1                  ; ... a sprite's frame,
sp_col:     .res 1                  ; ... colour,
sp_big:     .res 1                  ; ... doubled,
sp_ax:      .res 1                  ; ... anchor,
sp_ay:      .res 1
sp_xl:      .res 1                  ; ... place (x: the screen's
sp_xh:      .res 1                  ; pixels, y: the raster line)
sp_yl:      .res 1
sp_yh:      .res 1
lc_i:       .res 1                  ; lc_scan: the element
bx_lo:      .res 1                  ; ... its box's index
bx_hi:      .res 1
_mm_dx:     .res 1                  ; mm_rows: mask b's place relative
_mm_dy:     .res 1                  ; to a's (signed)
mm_n:       .res 1                  ; ... the rows left
mm_ia:      .res 1                  ; ... a's row's offset
mm_ib:      .res 1                  ; ... b's
mm_k:       .res 1                  ; ... the window's offset
mm_s:       .res 1                  ; ... the bits to shift
mm_left:    .res 1                  ; ... 1: left (dx < 0)
mm_w:       .res 7                  ; ... 0, 0, b's row, 0, 0
mm_v0:      .res 1                  ; ... b's row shifted
mm_v1:      .res 1
mm_v2:      .res 1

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
tq:         .res 1                  ; ld_row: t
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
        lda _ld_ptrs                ; (main_lander.c draw: the view shown
        beq @spr                    ; again, its sprites drawn into the
        ldx #7                      ; other buffer)
        lda cur
        bne @p1
@p0:    lda $C7F8,x
        sta $C3F8,x
        dex
        bpl @p0
        bmi @pd
@p1:    lda $C3F8,x
        sta $C7F8,x
        dex
        bpl @p1
@pd:    lda #0
        sta _ld_ptrs
@spr:   ldx #7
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
.ifdef RESIDENT
        ; (the start's late part waits in the pool: main_lander.c)
        .import __LNDLATE_RUN__, __LNDLATERO_RUN__, __LNDLATERO_SIZE__
.assert __LNDLATERO_RUN__ + __LNDLATERO_SIZE__ - __LNDLATE_RUN__ <= MAX_OBJ * OBJ_SIZE, lderror, "LNDLATE: over the pool"
.ifdef SFX_HIGH
        ; (the low RAM's: the effects' code after it, Makefile's
        ; __SFX_RUN__; apart memory areas, so ld65 would not see it)
        .import __LOWBSS_RUN__, __LOWBSS_SIZE__, __SFX_RUN__
.assert __LOWBSS_RUN__ + __LOWBSS_SIZE__ <= __SFX_RUN__, lderror, "LOWBSS: over the effects' code"
.endif
        ; (ENTRY's ENTCODE, ENTDATA before it: ld_begin, run before the
        ; map's overlay comes over them, from $E000: lndovl.cfg)
.endif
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
        tay                         ; (the buffer)
        lda db_ok
        bne :+
        jmp @full
:       cpy db_buf
        bne :+
        jmp @dsame
:       sty db_buf                  ; the other buffer: the stores' high
        .repeat VIEW_ROWS, I        ; bytes 4 pages over ($C0.. <-> $C4..)
        lda @blk + 5 + 6 * I
        eor #$04
        sta @blk + 5 + 6 * I
        .endrepeat
        jmp @dsame
@full:  sty db_buf                  ; the first: the stores' addresses
        inc db_ok
        ldx #$C0
        tya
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
@dsame: lda #COLS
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
        cmp #ROWS - VIEW_ROWS + 1   ; all on the map (negative: >= $80)
        bcc :+
        jmp @slow
:       tay
        .repeat VIEW_ROWS, I
        lda rows_lo + I,y
        clc
        adc off_lo
        sta @blk + 1 + 6 * I
        lda rows_hi + I,y
        adc off_hi
        sta @blk + 2 + 6 * I
        .endrepeat
        rts
@slow:  sta row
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
        lsr a                       ; the map's row: into the stores
        tay
        lda rows_lo,y
        sta lr_m0 + 1
        sta lr_m2 + 1
        sta lr_m3 + 1
        lda rows_hi,y
        sta lr_m0 + 2
        sta lr_m2 + 2
        sta lr_m3 + 2
        txa
        ldx #0                      ; X the character, Y the cell
        ldy #0
        lsr a
        bcs lr_bot
        cmp #74 / 2                 ; MAP_HEIGHT - 1
        beq lr_last
        ; (each cell's level: ld_lev page aligned, the cell its low byte)
lr_top: lda (ptr1),y
        sta lr_a0 + 1
        iny
        lda (ptr1),y
        sta lr_b0 + 1
        iny
lr_a0:  lda _ld_lev
        sta tq
        asl a
        adc tq                      ; (C clear: levels 0..2)
lr_b0:  adc _ld_lev
        sta tq                      ; t
        asl a
        asl a
        asl a
        adc tq                      ; 9 t
lr_m0:  sta $FFFF,x
        inx
        cpy #2 * COLS
        bne lr_top
        rts
lr_last:                            ; 10 t: the row's 9 t, then + t
        jsr lr_top
        ldx #0
        ldy #0
        ; (on into lr_bot)
lr_bot: lda (ptr1),y
        sta lr_a2 + 1
        iny
        lda (ptr1),y
        sta lr_b2 + 1
        iny
lr_a2:  lda _ld_lev
        sta tq
        asl a
        adc tq
lr_b2:  adc _ld_lev             ; t (C clear after: 8 at most)
lr_m2:  adc $FFFF,x
lr_m3:  sta $FFFF,x
        inx
        cpy #2 * COLS
        bne lr_bot
        rts
.assert <_ld_lev = 0, lderror, "ld_lev: not page aligned (main_lander.c)"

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

;
; void __fastcall__ sprites (ph_u8 back): the sprites of buffer back
; (main_lander.c's draw; tools/lndcheck.py has its C as a model): the
; registers _ld_sx.._ld_syx, the pointers at the buffer's $3F8 on.
; Sprite 0 the lander (if its crew is left), then the elements in the
; list's order but the lava spots and the gone, from 1 while any is
; left: more than 7 of them take turns (the first rot++ % n passed
; over).  An element's sprite (obj): its frame, colour, anchor (doubled
; with the sprite), at x = lnd_rel_x (o->x) + LANDER_SX - ax, y = o->y -
; lnd.y + LANDER_LINE - ay; none for other kinds or off the screen (x <=
; -48, x >= 344, y <= SP_TOP - 42, y >= SP_LAST).
_sprites:
        sta sp_back
        lda #0
        sta _ld_sxh
        sta _ld_sen
        sta _ld_sxx
        sta _ld_syx
        sta sp_big
        sta sp_s
        lda _lnd + L_CREW
        beq @elems
        ; the lander
        lda _lnd + L_FACING
        clc
        adc #LS_LANDER
        sta sp_g
        lda #<(LANDER_SX - LS_LANDER_AX)
        sta sp_xl
        lda #>(LANDER_SX - LS_LANDER_AX)
        sta sp_xh
        lda _lnd + L_OFFSET
        clc
        adc #<(LANDER_LINE - LS_LANDER_AY)
        sta sp_yl
        lda _lnd + L_DAMAGE
        lsr a
        bcc @lcol
        lda #2
        ldx _lnd + L_SHIELD
        beq :+
        lda #7
:       sta sp_col
        jmp @lput
@lcol:  ldx sp_g
        lda _lnd_spr_col,x
        sta sp_col
@lput:  jsr put
@elems: lda #1
        sta sp_s
        ; n: the elements not lava, not gone
        ldx #0
        ldy _lnd_head
@cnt:   cpy #LND_NONE
        beq @counted
        lda at_lo,y
        sta ptr1
        lda at_hi,y
        sta ptr1 + 1
        ldy #O_KIND
        lda (ptr1),y
        cmp #LK_LAVA
        beq @cn
        iny                         ; O_FLAGS
        lda (ptr1),y
        and #LF_GONE
        bne @cn
        inx
@cn:    ldy #O_NEXT
        lda (ptr1),y
        tay
        jmp @cnt
@counted:
        lda #0
        sta sp_skip
        cpx #8
        bcc @list
        stx tmp1                    ; rot++ % n (n >= 8)
        lda _ld_rot
        inc _ld_rot
@mod:   cmp tmp1
        bcc :+
        sbc tmp1
        jmp @mod
:       sta sp_skip
@list:  ldy _lnd_head
@el:    cpy #LND_NONE
        beq @done
        lda sp_s
        cmp #8
        bcs @done
        lda at_lo,y
        sta ptr1
        lda at_hi,y
        sta ptr1 + 1
        ldy #O_KIND
        lda (ptr1),y
        cmp #LK_LAVA
        beq @next
        iny                         ; O_FLAGS
        lda (ptr1),y
        and #LF_GONE
        bne @next
        lda sp_skip
        beq :+
        dec sp_skip
        jmp @next
:       jsr obj
        clc
        adc sp_s
        sta sp_s
@next:  ldy #O_NEXT
        lda (ptr1),y
        tay
        jmp @el
@done:  rts

; the element at ptr1's sprite sp_s: A 1, or 0 (none)
obj:    lda #0
        sta sp_big
        ldy #O_KIND
        lda (ptr1),y
        cmp #LK_LIFE
        bne @shot
        ldy #O_HP
        lda (ptr1),y
        beq @can
        ldy #O_TYPE
        lda (ptr1),y
        tax
        asl a
        asl a
        sta tmp1
        ldy #O_FRAME
        lda (ptr1),y
        and #3
        clc
        adc tmp1
        clc
        adc #LS_COUNT
        sta sp_g
        lda _lnd_life_col,x
        sta sp_col
        lda _lnd_life_x2,x
        sta sp_big
        txa
        asl a
        tax
        lda _lnd_life_anchor,x
        sta sp_ax
        lda _lnd_life_anchor + 1,x
        sta sp_ay
        ldy #O_FLASH
        lda (ptr1),y
        lsr a
        bcc @place
        lda #1                      ; (stunned: the flash)
        sta sp_col
        jmp @place
@can:   ldy #O_FRAME
        lda (ptr1),y
        and #3
        clc
        adc #LS_CAN
        ldx #LS_CAN_AX
        ldy #LS_CAN_AY
        jmp @col
@shot:  cmp #LK_SHOT
        bne @quake
        ldy #O_FACING
        lda (ptr1),y
        clc
        adc #LS_SHOT
        ldx #LS_SHOT_AX
        ldy #LS_SHOT_AY
        jmp @col
@quake: cmp #LK_QUAKE
        bne @light
        ldy #O_FRAME
        lda (ptr1),y
        clc
        adc #LS_QUAKE
        ldx #LS_QUAKE_AX
        ldy #LS_QUAKE_AY
        jmp @col
@light: cmp #LK_LIGHTNING
        bne @expl
        inc sp_big
        ldy #O_FRAME
        lda (ptr1),y
        clc
        adc #LS_LIGHT
        ldx #<LS_LIGHT_AX
        ldy #LS_LIGHT_AY
        jmp @col
@expl:  cmp #LK_EXPLOSION
        beq :+
        lda #0                      ; (no sprite)
        rts
:       ldy #O_FRAME
        lda (ptr1),y
        clc
        adc #<(LS_EXPL - LND_EXPL_FRAME)
        ldx #LS_EXPL_AX
        ldy #LS_EXPL_AY
@col:   sta sp_g
        stx sp_ax
        sty sp_ay
        tax
        lda _lnd_spr_col,x
        sta sp_col
@place: lda sp_big
        beq :+
        asl sp_ax
        asl sp_ay
        ; x = lnd_rel_x (o->x) + LANDER_SX - ax
:       ldy #O_X
        lda (ptr1),y
        pha
        iny
        lda (ptr1),y
        tax
        pla
        jsr _lnd_rel_x
        clc
        adc #<LANDER_SX
        sta sp_xl
        txa
        adc #>LANDER_SX
        sta sp_xh
        ldx #0
        lda sp_ax
        bpl :+
        dex
:       stx tmp1
        lda sp_xl
        sec
        sbc sp_ax
        sta sp_xl
        lda sp_xh
        sbc tmp1
        sta sp_xh
        ; y = o->y - lnd.y + LANDER_LINE - ay
        ldx #0
        lda sp_ay
        bpl :+
        dex
:       stx tmp1
        ldy #O_Y
        lda (ptr1),y
        sec
        sbc _lnd + L_Y
        sta sp_yl
        iny
        lda (ptr1),y
        sbc _lnd + L_Y + 1
        sta sp_yh
        lda sp_yl
        clc
        adc #<LANDER_LINE
        sta sp_yl
        lda sp_yh
        adc #>LANDER_LINE
        sta sp_yh
        lda sp_yl
        sec
        sbc sp_ay
        sta sp_yl
        lda sp_yh
        sbc tmp1
        sta sp_yh
        ; on the screen (|x|, |y| < $4000: no overflow below)
        lda sp_xl
        clc
        adc #47
        lda sp_xh
        adc #0
        bmi @off                    ; x <= -48
        lda sp_xl
        cmp #<344
        lda sp_xh
        sbc #>344
        bpl @off                    ; x >= 344
        lda sp_yl
        cmp #SP_TOP - 41
        lda sp_yh
        sbc #0
        bmi @off                    ; y <= SP_TOP - 42
        lda sp_yl
        cmp #SP_LAST
        lda sp_yh
        sbc #0
        bpl @off                    ; y >= SP_LAST
        jsr put
        lda #1
        rts
@off:   lda #0
        rts

; sprite sp_s: frame sp_g, its top left at sp_x (+ 24: the register's),
; line sp_yl, colour sp_col, doubled if sp_big
put:    ldx sp_s
        lda sp_xl
        clc
        adc #24
        sta _ld_sx,x
        lda sp_xh
        adc #0
        lsr a                       ; (x & $100)
        bcc :+
        lda _ld_sxh
        ora bits,x
        sta _ld_sxh
:       lda sp_yl
        sta _ld_sy,x
        lda sp_col
        sta _ld_sc,x
        lda _ld_sen
        ora bits,x
        sta _ld_sen
        lda sp_big
        beq :+
        lda _ld_sxx
        ora bits,x
        sta _ld_sxx
        lda _ld_syx
        ora bits,x
        sta _ld_syx
:       lda sp_g
        clc
        adc #SPR_PTR
        ldy sp_back
        bne :+
        sta $C3F8,x
        rts
:       sta $C7F8,x
        rts

; ph_u8 __fastcall__ lc_scan (ph_u8 i): game/lander64.c's (lander_collide,
; after bm_set (the lander's box)): from element i on, the first one
; not a shot, an explosion or gone whose box meets the lander's:
; _bm_dx = lnd_rel_x (o->x), _bm_dy = o->y - lnd.y, bm_near, bm_meets
; (obj_box's box); LND_NONE if none
_lc_scan:
        tay
@el:    cpy #LND_NONE
        beq @none
        sty lc_i
        lda at_lo,y
        sta ptr2
        lda at_hi,y
        sta ptr2 + 1
        ldy #O_KIND
        lda (ptr2),y
        cmp #LK_SHOT
        beq @next
        cmp #LK_EXPLOSION
        beq @next
        iny                         ; O_FLAGS
        lda (ptr2),y
        and #LF_GONE
        bne @next
        ldy #O_X
        lda (ptr2),y
        pha
        iny
        lda (ptr2),y
        tax
        pla
        jsr _lnd_rel_x
        sta _bm_dx
        stx _bm_dx + 1
        ldy #O_Y
        lda (ptr2),y
        sec
        sbc _lnd + L_Y
        sta _bm_dy
        iny
        lda (ptr2),y
        sbc _lnd + L_Y + 1
        sta _bm_dy + 1
        jsr _bm_near
        cmp #0
        beq @next
        jsr box
        jsr _bm_meets
        cmp #0
        beq @next
        lda lc_i
        ldx #0
        rts
@next:  ldy #O_NEXT
        lda (ptr2),y
        tay
        jmp @el
@none:  lda #LND_NONE
        ldx #0
        rts

; the box (A, X) of the element at ptr2 (game/lander64.c obj_box's, but
; a shot's and an explosion's): a creature's (lnd_life_box[type]), a
; canister's (lnd_spr_box[LS_CAN + (frame & 3)]), a quake's
; (lnd_spr_box[LS_QUAKE + frame]), a lava spot's (lnd_lava_box[frame]),
; the rest lightning's (lnd_spr_box[LS_LIGHT + frame])
box:    ldy #O_FRAME
        lda (ptr2),y
        sta bx_lo
        lda #0
        sta bx_hi
        ldy #O_KIND
        lda (ptr2),y
        cmp #LK_LIFE
        bne @quake
        ldy #O_HP
        lda (ptr2),y
        beq @can
        ldy #O_TYPE
        lda (ptr2),y
        sta bx_lo
        lda #<_lnd_life_box
        ldx #>_lnd_life_box
        jmp @at
@can:   lda bx_lo
        and #3
        clc
        adc #LS_CAN
        sta bx_lo                   ; (< 256)
        jmp @spr
@quake: cmp #LK_QUAKE
        bne @lava
        lda #LS_QUAKE
        bne @add                    ; (always)
@lava:  cmp #LK_LAVA
        bne @light
        lda #<_lnd_lava_box
        ldx #>_lnd_lava_box
        jmp @at
@light: lda #LS_LIGHT
@add:   clc                         ; the index + A (16 bits)
        adc bx_lo
        sta bx_lo
        bcc @spr
        inc bx_hi
@spr:   lda #<_lnd_spr_box
        ldx #>_lnd_spr_box
        ; A, X + 4 * the index
@at:    stx tmp1
        asl bx_lo
        rol bx_hi
        asl bx_lo
        rol bx_hi
        clc
        adc bx_lo
        pha
        lda tmp1
        adc bx_hi
        tax
        pla
        rts

; ph_u8 mm_rows (void): game/lander64.c masks_meet's rows: _mask_b's
; rows (24 pixels in 3 bytes, bit 7 of the first the left one) shifted
; by _mm_dx (right if positive, -23..23) against _mask_a's, a's rows y
; from max (dy, 0) below min (21 + dy, 21) with b's y - dy (_mm_dy,
; -20..20): 1 if a pixel is in both.  A shift: whole bytes (the
; window mm_w at mm_k), then 0..7 bits; bits past either end dropped
_mm_rows:
        lda #0
        sta mm_w
        sta mm_w + 1
        sta mm_w + 5
        sta mm_w + 6
        lda _mm_dy
        bmi @up
        sta tmp1                    ; dy >= 0: a's rows from dy, b's
        lda #21                     ; from 0, 21 - dy of them
        sec
        sbc tmp1
        sta mm_n
        lda tmp1
        asl a
        adc tmp1
        sta mm_ia
        lda #0
        sta mm_ib
        jmp @shift
@up:    clc                         ; dy < 0: a's from 0, b's from -dy,
        adc #21                     ; 21 + dy of them
        sta mm_n
        lda #0
        sec
        sbc _mm_dy
        sta tmp1
        asl a
        adc tmp1
        sta mm_ib
        lda #0
        sta mm_ia
@shift: lda _mm_dx
        bmi @left
        tax                         ; right: dx = 8q + s, the window at
        and #7                      ; 2 - q
        sta mm_s
        txa
        lsr a
        lsr a
        lsr a
        sta tmp1
        lda #2
        sec
        sbc tmp1
        sta mm_k
        lda #0
        sta mm_left
        jmp @row
@left:  eor #$FF                    ; left: -dx = 8q + s, at 2 + q
        clc
        adc #1
        tax
        and #7
        sta mm_s
        txa
        lsr a
        lsr a
        lsr a
        clc
        adc #2
        sta mm_k
        lda #1
        sta mm_left
@row:   ldx mm_ib
        lda _mask_b,x
        sta mm_w + 2
        lda _mask_b + 1,x
        sta mm_w + 3
        lda _mask_b + 2,x
        sta mm_w + 4
        ldx mm_k
        lda mm_w,x
        sta mm_v0
        lda mm_w + 1,x
        sta mm_v1
        lda mm_w + 2,x
        sta mm_v2
        ldy mm_s
        beq @and
        lda mm_left
        bne @ls
@rs:    lsr mm_v0
        ror mm_v1
        ror mm_v2
        dey
        bne @rs
        beq @and                    ; (always)
@ls:    asl mm_v2
        rol mm_v1
        rol mm_v0
        dey
        bne @ls
@and:   ldx mm_ia
        lda _mask_a,x
        and mm_v0
        bne @hit
        lda _mask_a + 1,x
        and mm_v1
        bne @hit
        lda _mask_a + 2,x
        and mm_v2
        bne @hit
        inx
        inx
        inx
        stx mm_ia
        lda mm_ib
        clc
        adc #3
        sta mm_ib
        dec mm_n
        bne @row
        lda #0
        tax
        rts
@hit:   lda #1
        ldx #0
        rts

        .rodata
bits:   .byte 1, 2, 4, 8, 16, 32, 64, 128
rows_lo:
        .repeat ROWS, I
        .byte <(_ld_map + I * COLS)
        .endrepeat
rows_hi:
        .repeat ROWS, I
        .byte >(_ld_map + I * COLS)
        .endrepeat

; void __fastcall__ ld_ring (ph_u8 *p): a node's character at p alone in
; it (game/lnddraw64.c ld_nodes): a box of ld_rpat's pixels (a pattern
; in all four: a level's, or "11"), pixels 0..3 (0..2 the smallest's),
; its dot of ld_rdot's in the middle, pixels 1..2 (1), a row less each
; way; ld_rsz the dot's size (0..2).  (In the main RAM: the start's late part, LNDLATE, is
; full.)
        .export _ld_ring, _ld_rsz, _ld_rpat, _ld_rdot
        .bss
_ld_rsz:  .res 1
_ld_rpat: .res 1
_ld_rdot: .res 1
        .code
_ld_ring:
        sta ptr1
        stx ptr1 + 1
        ldx _ld_rsz
        lda rg_b,x                  ; the box's pixels, theirs
        and _ld_rpat
        sta tmp2
        lda rg_b,x
        eor #$FF
        sta tmp1
        ldy rg_y,x
:       lda (ptr1),y
        and tmp1
        ora tmp2
        sta (ptr1),y
        iny
        tya
        cmp rg_y1,x
        bne :-
        ldy rg_y,x                  ; the dot
        iny
        lda rg_d,x
        and _ld_rdot
        sta tmp2
        lda rg_d,x
        eor #$FF
        sta tmp1
:       lda (ptr1),y
        and tmp1
        ora tmp2
        sta (ptr1),y
        iny
        tya
        cmp rg_y1d,x
        bne :-
        rts
rg_b:   .byte $FC, $FF, $FF         ; the box's pixels, size 0..2
rg_y:   .byte 2, 1, 1               ; ... its rows
rg_y1:  .byte 6, 6, 7
rg_d:   .byte $30, $3C, $3C         ; the dot's pixels
rg_y1d: .byte 5, 5, 6               ; ... its rows: rg_y + 1 .. here - 1

; void __fastcall__ ld_fput (ph_u8 *p): a find's symbol into its four
; characters' 32 bytes at p (game/lnddraw64.c ld_finds): ld_fs's box
; (its second 32 bytes) of ld_rpat's pixels, its pixels (its first 32)
; "11"
        .export _ld_fput, _ld_fs
        .bss
_ld_fs: .res 64
        .code
_ld_fput:
        sta ptr1
        stx ptr1 + 1
        ldy #31
:       lda _ld_fs + 32,y
        eor #$FF
        and (ptr1),y
        sta tmp1
        lda _ld_fs + 32,y
        and _ld_rpat
        ora tmp1
        ora _ld_fs,y
        sta (ptr1),y
        dey
        bpl :-
        rts
