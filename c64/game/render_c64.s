;
;  render_c64.s - MELEE64 soft-sprite kernel (6502, C64 build only).
;
;  Same algorithm and data as the C reference in render64.c (used by the
;  host build and its tests): OR a 1..8-row mask, up to 8 px wide, into
;  the hidden screen buffer.  Each touched 8x8 playfield cell gets a
;  dynamic character: on first use in a frame the cell's background glyph
;  (star / planet / blank) is copied into it, the cell is pointed at it
;  and recorded in the dirty list, so rk_restore can put the background
;  back two frames later (double buffering).
;
;  Interface (all absolute variables, set from C before the call):
;    rk_x, rk_y   top-left pixel (x 0-255, y 0-199)
;    rk_mask      pointer to the mask rows (MSB = leftmost pixel)
;    rk_n         row count, rk_col colour
;  rk_plot patches its own code (glyph addresses, shift entry): the CODE
;  segment is RAM on the C64.
;
;  Uses the cc65 scratch zero page (ptr1-4, tmp1) plus $FB-$FE, which
;  the cc65 runtime doesn't use (the KERNAL is banked out, irq_c64.s).
;
        .export _rk_plot, _rk_restore, _rk_forget
        .export _rk_x, _rk_y, _rk_n, _rk_col, _rk_mask
        .import _g_cellcode, _g_bgchar, _g_bgcol, _g_screen
        .import _g_next_code, _g_code_end, _g_ndirty, _g_hidden
        .import _g_dcl, _g_dch, _g_dsl, _g_dsh
        .importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4

CHARSET  = $C800
COLRAM   = $D800
DYN_PER_BUFFER = 80
DYN_FIRST      = 96                 ; render64.c: first dynamic char code
ARENA_H  = 200

zdst     = $FB              ; glyph being written
zsrc     = $FD              ; background glyph source

        .bss
_rk_x:   .res 1
_rk_y:   .res 1
_rk_n:   .res 1
_rk_col: .res 1
_rk_mask: .res 2
pl_buf:  .res 16                    ; rk_plot: shifted rows, left / right
sc_lo:  .res 1                      ; rk_plot segment: cy * 32
sc_hi:  .res 1
so_lo:  .res 1                      ; cy * 40
so_hi:  .res 1
segok:  .res 1                      ; so_lo/hi and the stores set up
cx:      .res 1
cx2:     .res 1
cy:      .res 1
line:    .res 1
row:     .res 1
yy:      .res 1
right:   .res 1
lend:    .res 1                    ; rk_plot: segment's last line + 1
ccx:     .res 1
code:    .res 1
dbase:   .res 1
count:   .res 1
cnt:     .res 1
rp_x:    .res 1
rp_y:    .res 1

        .rodata
shent_lo:
        .byte <sh0, <sh1, <sh2, <sh3, <sh4, <sh5, <sh6, <sh7
shent_hi:
        .byte >sh0, >sh1, >sh2, >sh3, >sh4, >sh5, >sh6, >sh7
ghi:                                ; glyph of code I: high byte
        .repeat 256, I
        .byte >(CHARSET + I * 8)
        .endrep
r40lo:
        .repeat 25, I
        .byte <(I * 40)
        .endrep
r40hi:
        .repeat 25, I
        .byte >(I * 40)
        .endrep

        .code

; dbase = first dirty-list slot of the hidden buffer (0 or 80)
set_dbase:
        lda #0
        ldx _g_hidden
        beq :+
        lda #DYN_PER_BUFFER
:       sta dbase
        rts

; A = cell row (0-24) -> ptr1 = g_cellcode row, ptr2 = g_bgchar row
; (cell = row * 32 + column); tmp1/X = row * 32 (hi/lo) for set_bgcol_row
set_cell_rows:
        tax
        lsr a
        lsr a
        lsr a
        sta tmp1                ; high byte of row * 32
        txa
        asl a
        asl a
        asl a
        asl a
        asl a                   ; low byte of row * 32
        tax
        clc
        adc #<_g_cellcode
        sta ptr1
        lda tmp1
        adc #>_g_cellcode
        sta ptr1+1
        txa
        clc
        adc #<_g_bgchar
        sta ptr2
        lda tmp1
        adc #>_g_bgchar
        sta ptr2+1
        rts


; ---------------------------------------------------------------------------
; void rk_plot (void)
;
; Works one character row (segment) at a time: first the left cell's
; rows, then the right cell's (rp_pass), each cell looked up (cell_glyph)
; at its first non-empty row.  The rows come pre-shifted: per row the
; left and right byte (rk_draw_elements has tables for the fixed shapes;
; rk_plot shifts rk_mask into pl_buf).
_rk_plot:
        lda _rk_mask                ; shift the mask rows into pl_buf
        sta ptr4
        lda _rk_mask+1
        sta ptr4+1
        lda _rk_x                   ; shift: patch the entry into shifter
        and #7
        tax
        lda shent_lo,x
        sta rp_dosh+1
        lda shent_hi,x
        sta rp_dosh+2
        ldy #0
:       lda (ptr4),y
        ldx #0
        stx right
rp_dosh: jsr sh0                    ; A = left part, right = right part
        pha
        tya
        asl a
        tax
        pla
        sta pl_buf,x
        lda right
        sta pl_buf+1,x
        iny
        cpy _rk_n
        bcc :-
        lda #<pl_buf
        sta ptr4
        lda #>pl_buf
        sta ptr4+1
; rk_plot with ptr4 = the rows already shifted by rk_x & 7: per row its
; left and right byte
rk_plot_pre:
        lda ptr4                    ; the rows: patched into the passes
        sta rp_m1+1
        sta rp_m2+1
        lda ptr4+1
        sta rp_m1+2
        sta rp_m2+2
        lda _rk_x
        lsr a
        lsr a
        lsr a
        sta cx
        clc
        adc #1
        and #31
        sta cx2
        lda _rk_y
        sta yy
        lda #0
        sta row

rp_seg:   lda row                     ; next character-row segment
        cmp _rk_n
        bcc :+
        rts
:       lda yy
        cmp #ARENA_H                ; wrap (200 is a multiple of 8, so
        bcc :+                      ; only at a segment start)
        sbc #ARENA_H
        sta yy
:       and #7
        sta line
        lda yy
        lsr a
        lsr a
        lsr a
        sta cy
        jsr set_cell_rows
        stx sc_lo                   ; dirty-list cell of column 0
        lda tmp1
        sta sc_hi
        lda #0                      ; screen / colour rows: on first use
        sta segok
        lda #8                      ; rows here: min (8 - line, n - row)
        sec
        sbc line
        sta cnt
        lda _rk_n
        sec
        sbc row
        cmp cnt
        bcs :+
        sta cnt
:       lda line
        clc
        adc cnt
        sta lend
        lda cx                      ; left cell: the even bytes
        sta ccx
        lda row
        asl a
        tax
        jsr rp_pass
        lda _rk_x                   ; right cell: the odd ones (none
        and #7                      ; when not shifted)
        beq :+
        lda cx2
        sta ccx
        lda row
        sec
        rol a
        tax
        jsr rp_pass
:       lda row
        clc
        adc cnt
        sta row
        lda yy
        clc
        adc cnt
        sta yy
        jmp rp_seg

; OR this segment's rows (X = first byte, every 2nd) into cell ccx, glyph
; lines line..lend-1; the cell is looked up at its first non-empty row
rp_pass:
        ldy line
rp_m1:  lda $FFFF,x
        bne rp_hit
        inx
        inx
        iny
        cpy lend
        bne rp_m1
        rts
rp_hit: stx rp_x
        sty rp_y
        jsr cell_glyph              ; -> zdst
        bcs rp_out                   ; out of dynamic chars
        ldx rp_x
        ldy rp_y
rp_m2:  lda $FFFF,x
        beq :+
        ora (zdst),y
        sta (zdst),y
:       inx
        inx
        iny
        cpy lend
        bne rp_m2
rp_out: rts

; A = mask row >> shift, right = the bits shifted out (MSB first)
sh7:    lsr a
        ror right
sh6:    lsr a
        ror right
sh5:    lsr a
        ror right
sh4:    lsr a
        ror right
sh3:    lsr a
        ror right
sh2:    lsr a
        ror right
sh1:    lsr a
        ror right
sh0:    rts

; glyph of cell (ccx, cy) for this frame -> zdst, carry clear; on first
; use the cell gets a dynamic char (background glyph copied in, screen +
; colour set, dirty list entry).  Carry set: out of dynamic chars.
; ptr1/ptr2 = rows (set_cell_rows).
cell_glyph:
        ldy ccx
        lda (ptr1),y                ; dynamic char already on this cell?
        beq :+
        jsr glyph_dst
        clc
        rts
:       lda _g_next_code
        cmp _g_code_end
        bcc :+
        rts                         ; carry set: out of dynamic chars
:       sbc #DYN_FIRST - 1          ; (carry clear) the dirty-list entry:
        tax                         ; code - DYN_FIRST (buffer 1: + 80).
                                    ; rk_forget sets g_ndirty from the
                                    ; codes taken, and as codes < code_end
                                    ; it stays < DYN_PER_BUFFER.
                                    ; cell = cy * 32 + ccx
        lda segok                   ; and screen offset = cy * 40 + ccx
        bne :+
        jsr seg_prep
:       lda sc_lo
        ora ccx
        sta _g_dcl,x
        lda sc_hi
        sta _g_dch,x
        lda so_lo
        clc
        adc ccx
        sta _g_dsl,x
        lda so_hi
        adc #0
        sta _g_dsh,x
        ldy ccx
        lda _g_next_code
        inc _g_next_code
        sta (ptr1),y                ; g_cellcode[cell] = code
        sta code
        jsr glyph_dst
        lda (ptr2),y                ; background char
        cmp #32                     ; blank (most cells): clear the glyph
        bne @bgcopy
        lda #0
        ldy #0
        .repeat 8
        sta (zdst),y
        iny
        .endrep
        jmp @bgdone
@bgcopy:
        tax                         ; -> zsrc = CHARSET + char * 8
        asl a
        asl a
        asl a
        sta zsrc
        lda ghi,x
        sta zsrc+1
        ldy #0
        .repeat 8
        lda (zsrc),y
        sta (zdst),y
        iny
        .endrep
@bgdone:
        ldy ccx                     ; screen[off] = code, colour = rk_col
        lda code
p_scr:  sta $FFFF,y                 ; (seg_prep patches the row)
        lda _rk_col
p_col:  sta $FFFF,y
        clc
        rts

; this segment's screen offset (so_lo/hi) and the screen and colour RAM
; rows patched into the stores above (X kept)
seg_prep:
        ldy cy
        lda r40lo,y
        sta so_lo
        sta p_col+1
        clc
        adc _g_screen
        sta p_scr+1
        lda r40hi,y
        sta so_hi
        adc _g_screen+1
        sta p_scr+2
        lda so_hi
        clc
        adc #>COLRAM
        sta p_col+2
        lda #1
        sta segok
        rts

; A = char code -> zdst = CHARSET + code * 8
glyph_dst:
        tax
        asl a
        asl a
        asl a
        sta zdst
        lda ghi,x
        sta zdst+1
        rts

; ---------------------------------------------------------------------------
; void rk_restore (void): put the background back on every cell the hidden
; buffer used last time, and empty its dirty list
_rk_restore:
        jsr set_dbase
        ldx _g_hidden
        lda _g_ndirty,x
        beq @done
        sta count
        lda #0
        sta _g_ndirty,x
@loop:
        ldx dbase
        clc
        lda _g_dcl,x
        adc #<_g_bgchar
        sta zsrc
        lda _g_dch,x
        adc #>_g_bgchar
        sta zsrc+1
        clc
        lda _g_dcl,x
        adc #<_g_bgcol
        sta ptr4
        lda _g_dch,x
        adc #>_g_bgcol
        sta ptr4+1
        clc
        lda _g_dsl,x
        adc _g_screen
        sta ptr3
        lda _g_dsh,x
        adc _g_screen+1
        sta ptr3+1
        lda _g_dsl,x
        sta zdst
        lda _g_dsh,x
        clc
        adc #>COLRAM
        sta zdst+1
        ldy #0
        lda (zsrc),y
        sta (ptr3),y
        lda (ptr4),y
        sta (zdst),y
        inc dbase
        dec count
        bne @loop
@done:
        rts

; ---------------------------------------------------------------------------
; void rk_forget (void): clear this frame's cell -> dynamic char mapping
_rk_forget:
        jsr set_dbase
        ldx _g_hidden
        lda _g_next_code            ; dirty entries = the codes taken
        sec
        sbc #DYN_FIRST
        sec
        sbc dbase
        sta _g_ndirty,x
        beq @done
        sta count
        ldy #0
@loop:
        ldx dbase
        clc
        lda _g_dcl,x
        adc #<_g_cellcode
        sta ptr1
        lda _g_dch,x
        adc #>_g_cellcode
        sta ptr1+1
        tya
        sta (ptr1),y
        inc dbase
        dec count
        bne @loop
@done:
        rts

; ---------------------------------------------------------------------------
; void rk_draw_elements (void): every asteroid, weapon, fighter and spark of
; g_battle as a soft sprite (same as the C reference in render64.c)
        .export _rk_draw_elements
        .import _g_battle, _rk_astmasks
        .import el_scan, el_lo, el_hi       ; move_c64.s
        .import _g_spr_x, _g_spr_y, _g_spr_col, _g_spr_en, _g_spr_msb

EL_SIZE     = 42
MAX_EL      = 32
E_TYPE      = 0
E_SHAPE     = 10
E_COLOR     = 11
E_AUX       = 12
E_PX        = 13
E_PY        = 14
EL_ASTEROID = 3
SH_ASTEROID = 5
NUM_SHAPES  = 7

        .bss
de_idx: .res 1
de_slot: .res 1

AST_BLOCK   = 96 + 9                ; render64.c SPR_AST_BLOCK
AST_FIRST   = 2                     ; hardware sprites 2..6
AST_END     = 7
DRAW_MASK   = $78                   ; types: asteroid, weapon, fighter, blast

        .rodata
; per shape (SH_DOT, SMALL, BIG, PLASMA, FIGHTER, ASTEROID, BLAST)
sh_n:   .byte 2, 1, 3, 4, 3, 8, 4
sh_off: .byte 1, 0, 1, 2, 1, 3, 2
; the fixed masks (as in render64.c) pre-shifted: per shift k = 0..7, per
; row: mask >> k, then the bits shifted out (mask << (8 - k))
.macro preshift r0, r1, r2, r3
        .repeat 8, k
        .byte (r0) >> k, <((r0) << (8 - k))
        .ifnblank r1
        .byte (r1) >> k, <((r1) << (8 - k))
        .endif
        .ifnblank r2
        .byte (r2) >> k, <((r2) << (8 - k))
        .endif
        .ifnblank r3
        .byte (r3) >> k, <((r3) << (8 - k))
        .endif
        .endrep
.endmacro
p_dot:     preshift $C0, $C0
p_px:      preshift $80
p_big:     preshift $40, $E0, $40
p_plasma:  preshift $60, $F0, $F0, $60
p_fighter: preshift $A0, $40, $A0
p_blast:   preshift $90, $60, $60, $90
; per shape * 8 + shift (the asteroid shape 5 is shifted at run time)
.macro preptr part, lab, n
        .repeat 8, k
        .byte part (lab + k * 2 * n)
        .endrep
.endmacro
pre_lo: preptr <, p_dot, 2
        preptr <, p_px, 1
        preptr <, p_big, 3
        preptr <, p_plasma, 4
        preptr <, p_fighter, 3
        preptr <, p_dot, 2
        preptr <, p_blast, 4
pre_hi: preptr >, p_dot, 2
        preptr >, p_px, 1
        preptr >, p_big, 3
        preptr >, p_plasma, 4
        preptr >, p_fighter, 3
        preptr >, p_dot, 2
        preptr >, p_blast, 4

        .code
_rk_draw_elements:
        lda #AST_FIRST
        sta de_slot
        ldx #0
@de_loop:
        lda #DRAW_MASK
        jsr el_scan
        cpx #MAX_EL
        bcc :+
        rts
:       stx de_idx
        lda el_lo,x
        sta ptr1
        lda el_hi,x
        sta ptr1+1
        ldy #E_TYPE
        lda (ptr1),y
        cmp #EL_ASTEROID            ; asteroids: hardware sprites;
        bne @de_soft                ; weapons, fighters, sparks: soft ones
        jsr de_asteroid
        jmp @de_next
@de_soft:
        ldy #E_SHAPE
        lda (ptr1),y
        cmp #NUM_SHAPES
        bcs @de_next
        tax
        lda sh_n,x
        sta _rk_n
        cmp #8
        bne @de_fixed
        ldy #E_AUX                  ; asteroid frame: masks + (aux & $FE) * 4
        lda (ptr1),y
        and #$FE
        asl a
        asl a
        clc
        adc _rk_astmasks
        sta _rk_mask
        lda _rk_astmasks+1
        adc #0
        sta _rk_mask+1
        jmp @de_pos
@de_fixed:
        jsr de_place
        txa                         ; pre-shifted rows: shape * 8 + shift
        asl a
        asl a
        asl a
        sta tmp1
        lda _rk_x
        and #7
        ora tmp1
        tay
        lda pre_lo,y
        sta ptr4
        lda pre_hi,y
        sta ptr4+1
        jsr rk_plot_pre
        jmp @de_next
@de_pos:
        jsr de_place
        jsr _rk_plot
@de_next:
        ldx de_idx
        inx
        jmp @de_loop

; element (ptr1), shape X -> rk_x, rk_y, rk_col (X kept)
de_place:
        ldy #E_PX
        lda (ptr1),y
        sec
        sbc sh_off,x
        sta _rk_x
        iny                         ; E_PY - off, wrapped into 0..199
        lda (ptr1),y
        sec
        sbc sh_off,x
        bcs :+
        adc #ARENA_H
:       sta _rk_y
        ldy #E_COLOR
        lda (ptr1),y
        sta _rk_col
        rts

; asteroid (ptr1) -> the next free hardware sprite of 2..6: pointer in
; the hidden screen, shadow x / y / colour, enable and x-msb bits
; (8x8 mask at the sprite's top-left: centre - 3 px, so x + 24 - 3, y +
; 50 - 3).  Same as the C reference in render64.c.
de_asteroid:
        ldx de_slot
        cpx #AST_END
        bcs @full
        lda _g_screen               ; sprite pointers: screen + $3F8
        sta ptr3
        lda _g_screen+1
        clc
        adc #3
        sta ptr3+1
        ldy #E_AUX
        lda (ptr1),y
        lsr a
        clc
        adc #AST_BLOCK
        pha
        txa
        clc
        adc #$F8
        tay
        pla
        sta (ptr3),y
        ldy #E_PX
        lda (ptr1),y
        clc
        adc #21
        sta _g_spr_x,x
        bcc :+
        lda spr_bit,x
        ora _g_spr_msb
        sta _g_spr_msb
:       iny
        lda (ptr1),y
        clc
        adc #47
        sta _g_spr_y,x
        ldy #E_COLOR
        lda (ptr1),y
        sta _g_spr_col,x
        lda spr_bit,x
        ora _g_spr_en
        sta _g_spr_en
        inc de_slot
@full:  rts

spr_bit: .byte 1, 2, 4, 8, 16, 32, 64, 128


; ---------------------------------------------------------------------------
; void r64_battle_flip (void): show the buffer just drawn and apply the
; sprite shadow registers (called right after the frame sync, in the
; lower border).  Same as the C reference in render64.c.
        .export _r64_battle_flip

NUM_SPR = 7

_r64_battle_flip:
        lda #$02                    ; screen A ($C000) + charset $C800
        ldx _g_hidden
        beq :+
        lda #$12                    ; screen B ($C400)
:       sta $D018
        ldx #NUM_SPR - 1
        ldy #(NUM_SPR - 1) * 2
@spr:   lda _g_spr_x,x
        sta $D000,y
        lda _g_spr_y,x
        sta $D001,y
        lda _g_spr_col,x
        sta $D027,x
        dey
        dey
        dex
        bpl @spr
        lda _g_spr_msb
        sta $D010
        lda _g_spr_en
        sta $D015
        lda _g_hidden
        eor #1
        sta _g_hidden
        rts

; ---------------------------------------------------------------------------
; void hud_field (void): one HUD field in the hidden screen: the number
; hf_v (0..99, right-aligned in 2 cells) at row hf_row, column HUD_COL + 6,
; and, if hf_recip != 0, the 64-px bar of hf_v * hf_recip >> 7 (rounded)
; in row hf_row + 1.  Same as the C reference in render64.c.
        .export _hud_field, _hf_row, _hf_v, _hf_recip

HUD_COL = 32                        ; render64.c
CH_BAR0 = 72                        ; data/font64.h: bar 0/8 .. 8/8

        .bss
_hf_row:        .res 1
_hf_v:          .res 1
_hf_recip:      .res 2
hf_m:           .res 1
hf_fill:        .res 1

        .code
_hud_field:
        ldx _hf_row
        lda _g_screen
        clc
        adc r40lo,x
        sta ptr3
        lda _g_screen+1
        adc r40hi,x
        sta ptr3+1
        lda _hf_v                   ; tens / units
        ldx #0
@tens:  cmp #10
        bcc @units
        sbc #10
        inx
        bne @tens
@units: clc
        adc #$30                    ; screen code of '0'
        ldy #HUD_COL + 7
        sta (ptr3),y
        dey
        lda #$20                    ; ' '
        cpx #0
        beq :+
        txa
        clc
        adc #$30
:       sta (ptr3),y

        lda _hf_recip
        ora _hf_recip+1
        beq @done
        lda #0                      ; tmp1/2 = v * recip (16 bits)
        sta tmp1
        sta tmp2
        lda _hf_recip
        sta tmp3
        lda _hf_recip+1
        sta tmp4
        lda _hf_v
        sta hf_m
        ldx #8
@mul:   lsr hf_m
        bcc @mnext
        lda tmp1
        clc
        adc tmp3
        sta tmp1
        lda tmp2
        adc tmp4
        sta tmp2
@mnext: asl tmp3
        rol tmp4
        dex
        bne @mul
        lda tmp1                    ; fill = (p + 127) >> 7, 8 bits
        clc
        adc #127
        sta tmp1
        lda tmp2
        adc #0
        asl tmp1
        rol a
        sta hf_fill
        lda ptr3                    ; bar row
        clc
        adc #40
        sta ptr3
        bcc :+
        inc ptr3+1
:       ldy #HUD_COL
@cell:  lda hf_fill
        cmp #8
        bcc @part
        sbc #8
        sta hf_fill
        lda #CH_BAR0 + 8
        bne @put
@part:  adc #CH_BAR0                ; carry is clear
        ldx #0
        stx hf_fill
@put:   sta (ptr3),y
        iny
        cpy #HUD_COL + 8
        bne @cell
@done:  rts

; ---------------------------------------------------------------------------
; void __fastcall__ rk_line (const b64_line *l): Bresenham line of single
; pixels (ln_plot: as rk_plot would draw them), same pixels and order as draw_line in render64.c
; (x wraps at 256, y at ARENA_H; the y delta takes the short way round)
        .export _rk_line

        .bss
ln_x:   .res 1
ln_y:   .res 1
ln_sx:  .res 1
ln_sy:  .res 1
ln_dx:  .res 1                  ; |dx| <= 128
ln_dy:  .res 1                  ; |dy| <= 100
ln_err: .res 2
ln_n:   .res 1
lc_fail: .res 1

        .code
_rk_line:
        sta ptr1
        stx ptr1+1
        lda #$FF                    ; ln_plot: no cell yet
        sta ccx
        ldy #4
        lda (ptr1),y
        sta _rk_col
        ldy #0
        lda (ptr1),y            ; x0
        sta ln_x
        ldy #2
        lda (ptr1),y            ; dx = (s8) (x1 - x0)
        sec
        sbc ln_x
        ldx #1
        cmp #$80
        bcc @dxp
        eor #$FF                ; |dx|
        adc #0                  ; carry set: +1
        ldx #$FF
@dxp:   sta ln_dx
        stx ln_sx
        ldy #1
        lda (ptr1),y            ; y0
        sta ln_y
        ldy #3
        lda (ptr1),y            ; dy = y1 - y0 (-199..199)
        sec
        sbc ln_y
        tax                     ; low byte
        lda #0
        sbc #0                  ; high byte: $00 or $FF
        bne @dyneg
        cpx #101                ; dy > 100: dy -= 200, |dy| = 200 - dy
        bcc @dypos
        stx ln_dy
        lda #200
        sec
        sbc ln_dy
        jmp @dyn2
@dypos: stx ln_dy
        lda #1
        sta ln_sy
        jmp @go
@dyneg: cpx #<-100              ; dy < -100: dy += 200 (positive)
        bcs @dyn1
        txa
        clc
        adc #200
        sta ln_dy
        lda #1
        sta ln_sy
        jmp @go
@dyn1:  txa                     ; -100..-1 -> |dy|
        eor #$FF
        clc
        adc #1
@dyn2:  sta ln_dy
        lda #$FF
        sta ln_sy
@go:    lda ln_dx
        cmp ln_dy
        bcc @ymaj
; |dx| >= |dy|: one pixel per x
        lsr a
        sta ln_err
        lda #0
        sta ln_err+1
        ldx ln_dx
        inx                     ; n = |dx| + 1 (1..129)
        stx ln_n
@xl:    jsr ln_plot
        lda ln_x
        clc
        adc ln_sx
        sta ln_x
        lda ln_err              ; err -= dy
        sec
        sbc ln_dy
        sta ln_err
        bcs :+
        dec ln_err+1
:       bit ln_err+1
        bpl @xn
        jsr ln_stepy
        lda ln_err              ; err += dx
        clc
        adc ln_dx
        sta ln_err
        bcc @xn
        inc ln_err+1
@xn:    dec ln_n
        bne @xl
        rts
; |dy| > |dx|: one pixel per y
@ymaj:  lda ln_dy
        lsr a
        sta ln_err
        lda #0
        sta ln_err+1
        ldx ln_dy
        inx
        stx ln_n
@yl:    jsr ln_plot
        jsr ln_stepy
        lda ln_err              ; err -= dx
        sec
        sbc ln_dx
        sta ln_err
        bcs :+
        dec ln_err+1
:       bit ln_err+1
        bpl @yn
        lda ln_x
        clc
        adc ln_sx
        sta ln_x
        lda ln_err              ; err += dy
        clc
        adc ln_dy
        sta ln_err
        bcc @yn
        inc ln_err+1
@yn:    dec ln_n
        bne @yl
        rts

ln_stepy:
        lda ln_y
        clc
        adc ln_sy
        cmp #ARENA_H
        bcc @ok
        ldx ln_sy               ; 200 -> 0 going down, 255 -> 199 going up
        bmi :+
        lda #0
        beq @ok
:       lda #ARENA_H - 1
@ok:    sta ln_y
        rts

; one pixel (ln_x, ln_y): what rk_plot does for the 1-pixel mask $80
; (only ever in the left cell), but the cell is looked up (cell_glyph)
; only when the line enters a new one: ccx/cy the cell of zdst (no
; rk_plot runs during a line; rk_line sets ccx = $FF), lc_fail set when
; it got no dynamic char
ln_plot:
        lda ln_y
        lsr a
        lsr a
        lsr a
        tay                         ; cell row
        lda ln_x
        lsr a
        lsr a
        lsr a                       ; cell column
        cmp ccx
        bne @new
        cpy cy
        beq @have
@new:   sta ccx
        sty cy
        tya
        jsr set_cell_rows
        stx sc_lo
        lda tmp1
        sta sc_hi
        lda #0
        sta segok
        jsr cell_glyph
        lda #0
        rol a                       ; carry: out of dynamic chars
        sta lc_fail
@have:  lda lc_fail
        bne @out
        lda ln_x
        and #7
        asl a
        tax
        lda ln_y
        and #7
        tay
        lda p_px,x                  ; $80 >> (x & 7)
        ora (zdst),y
        sta (zdst),y
@out:   rts

; ---------------------------------------------------------------------------
; void rk_draw_ships (void): the ships of g_battle as hardware sprites 0
; and 1 (pointer in the hidden screen, shadow x/y/colour/enable/msb).
; Same as the C reference in render64.c.
        .export _rk_draw_ships
        .import _rk_ship_colour, _r64_spr_base

SHIP0       = _g_battle + 1344      ; b64_battle.ship[0] (checked in C)
SHIP_SIZE   = 30
S_TYPE      = 2
S_ELEM      = 3
S_ACTIVE    = 4
S_FACING    = 7
S_SHIELD    = 15
S_CLOAKED   = 16
S_HYPER     = 18
S_BOOM      = 19
B_FRAME     = 1438
SPR_BOOM_BLOCK = 96                 ; render64.c
COL_WHITE   = 1
COL_YELLOW  = 7
COL_ORANGE  = 8
COL_BLACK   = 0
COL_LTBLUE  = 14

        .bss
ds_k:   .res 1
ds_ptr: .res 1
ds_col: .res 1

        .code
_rk_draw_ships:
        lda _g_screen               ; ptr2 = screen + $3F8
        clc
        adc #<$03F8
        sta ptr2
        lda _g_screen+1
        adc #>$03F8
        sta ptr2+1
        lda _rk_ship_colour
        sta ptr3
        lda _rk_ship_colour+1
        sta ptr3+1
        ldx #0
        jsr ds_one
        ldx #SHIP_SIZE
; X = ship offset (0 or SHIP_SIZE)
ds_one:
        lda SHIP0 + S_ACTIVE,x
        beq @none
        lda SHIP0 + S_HYPER,x
        beq :+
@none:  rts
:       lda SHIP0 + S_BOOM,x
        beq @alive
        sta tmp1                    ; ptr = BOOM + (18 - boom) / 2
        lda #18
        sec
        sbc tmp1
        lsr a
        clc
        adc #SPR_BOOM_BLOCK
        sta ds_ptr
        lda tmp1
        and #2
        beq :+
        lda #COL_YELLOW
        bne @col
:       lda #COL_ORANGE
        bne @col
@alive: lda SHIP0 + S_TYPE,x        ; ptr = the side's facing 0 + facing
        tay
        lda _r64_spr_base
        cpx #0
        beq :+
        lda _r64_spr_base+1
:       clc
        adc SHIP0 + S_FACING,x
        sta ds_ptr
        lda (ptr3),y                ; colour of the type
        cpx #0
        beq @fx
        ldy SHIP0 + S_ACTIVE        ; side 1, same type as side 0 in play
        beq @fx
        ldy SHIP0 + S_TYPE
        cpy SHIP0 + SHIP_SIZE + S_TYPE
        bne @fx
        lda #COL_LTBLUE
@fx:    ldy SHIP0 + S_SHIELD,x
        beq @nosh
        lda _g_battle + B_FRAME
        and #1
        beq :+
        lda #COL_WHITE
        bne @col
:       lda #COL_YELLOW
        bne @col
@nosh:  ldy SHIP0 + S_CLOAKED,x
        beq @col
        lda #COL_BLACK              ; cloaked: a black shape
@col:   sta ds_col
        ldy SHIP0 + S_ELEM,x        ; element -> ptr1
        lda el_lo,y
        sta ptr1
        lda el_hi,y
        sta ptr1+1
        txa                         ; k = 0 or 1
        beq :+
        lda #1
:       sta ds_k
        tax
        ldy #0
        lda ds_ptr
        cpx #0
        beq :+
        iny
:       sta (ptr2),y
        ldy #13                     ; E_PX: x = px + 12 (9 bits)
        lda (ptr1),y
        clc
        adc #12
        sta _g_spr_x,x
        bcc :+
        lda ds_bit,x
        ora _g_spr_msb
        sta _g_spr_msb
:       iny                         ; E_PY: y = py + 40
        lda (ptr1),y
        clc
        adc #40
        sta _g_spr_y,x
        lda ds_col
        sta _g_spr_col,x
        lda ds_bit,x
        ora _g_spr_en
        sta _g_spr_en
        rts

        .rodata
ds_bit: .byte 1, 2

; ---------------------------------------------------------------------------
; void __fastcall__ rk_hud (ph_u8 side): status panel of one side into the
; hidden screen; only what changed since this buffer showed it (g_hud).
; Same as the C reference in render64.c; a new ship (hud_newship) and the
; status word (hud_status) are drawn by C.
        .export _rk_hud
        .import _g_hud, _g_recip, _hud_newship, _hud_status

S_CREW      = 5
S_ENERGY    = 6
S_GLORY     = 17
S_FLEETCNT  = 28
S_FLEETNXT  = 29

        .bss
hd_side: .res 1
hd_s:   .res 1                      ; ship offset from SHIP0
hd_c:   .res 1                      ; offset in g_hud
hd_r0:  .res 1

        .code
_rk_hud:
        sta hd_side
        tay
        lda hd_soff,y
        sta hd_s
        tax
        lda SHIP0,x                 ; no ship description yet: nothing
        ora SHIP0+1,x
        bne :+
        rts
:       lda hd_r0tab,y
        sta hd_r0
        lda _g_hidden               ; g_hud[hidden][side]
        beq :+
        lda #10
:       clc
        adc hd_ctab,y
        sta hd_c
        tay
        lda SHIP0 + S_TYPE,x        ; a new ship: name, bar scales
        clc
        adc #1
        cmp _g_hud+4,y
        beq @crew
        lda hd_side
        jsr _hud_newship
        ldx hd_s
        ldy hd_c
@crew:  lda SHIP0 + S_CREW,x
        cmp _g_hud,y
        beq @energy
        sta _g_hud,y
        sta _hf_v
        lda #2
        ldy #0
        jsr hd_field
@energy:
        ldy hd_c
        lda SHIP0 + S_ENERGY,x
        cmp _g_hud+1,y
        beq @ships
        sta _g_hud+1,y
        sta _hf_v
        lda #4
        ldy #2
        jsr hd_field
@ships: ldy hd_c                    ; every 8th frame, or after a new ship
        lda _g_battle + B_FRAME
        and #7
        beq :+
        lda _g_hud+2,y
        cmp #$FF
        bne @status
:       lda SHIP0 + S_FLEETCNT,x    ; b64_ships_remaining
        sec
        sbc SHIP0 + S_FLEETNXT,x
        sta tmp1
        lda SHIP0 + S_ACTIVE,x
        beq :+
        inc tmp1
:       lda tmp1
        cmp _g_hud+2,y
        beq @status
        sta _g_hud+2,y
        sta _hf_v
        lda #6
        ldy #$FF                    ; no bar
        jsr hd_field
@status:
        lda SHIP0 + S_SHIELD,x
        beq :+
        lda #1
        bne @st
:       lda SHIP0 + S_CLOAKED,x
        beq :+
        lda #2
        bne @st
:       lda SHIP0 + S_HYPER,x
        beq :+
        lda #3
        bne @st
:       lda SHIP0 + S_GLORY,x
        beq @st
        clc
        adc #3
@st:    ldy hd_c
        cmp _g_hud+3,y
        beq @done
        sta _g_hud+3,y
        lda hd_side
        jmp _hud_status
@done:  rts

; hud_field with row hd_r0 + A, recip g_recip[side][Y / 2] (Y = $FF: 0);
; X = hd_s again after it
hd_field:
        clc
        adc hd_r0
        sta _hf_row
        cpy #$FF
        bne :+
        lda #0
        sta _hf_recip
        sta _hf_recip+1
        beq @go
:       lda hd_side
        asl a
        asl a
        sta tmp1
        tya
        clc
        adc tmp1
        tay
        lda _g_recip,y
        sta _hf_recip
        lda _g_recip+1,y
        sta _hf_recip+1
@go:    jsr _hud_field
        ldx hd_s
        rts

        .rodata
hd_soff:  .byte 0, SHIP_SIZE
hd_r0tab: .byte 1, 13
hd_ctab:  .byte 0, 5

; ---------------------------------------------------------------------------
; void r64_put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
;         ph_u8 color): s at (cx, cy) of the screen, up to column 39, with
; its colour.  Same as the C reference in render64.c (screen_code: cc65
; PETSCII literals to our charset).  The menus and the status panel.
        .export _r64_put_text, _r64_fill_screen, _r64_print, _r64_print_num
        .importzp sp
        .import incsp1, incsp3, incsp4, incsp6

        .bss
pt_scr: .res 2                      ; screen

        .code
; void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color): on
; screen A (render64.c)
_r64_print:
        ldx #<$C000                 ; R64_SCREEN_A (render64.h)
        stx pt_scr
        ldx #>$C000
        stx pt_scr+1
        ldx #<incsp4
        stx pt_end
        ldx #>incsp4
        stx pt_end+1
        bne pt_go

_r64_put_text:
        tax
        ldy #4
        lda (sp),y
        sta pt_scr
        iny
        lda (sp),y
        sta pt_scr+1
        lda #<incsp6
        sta pt_end
        lda #>incsp6
        sta pt_end+1
        txa
pt_go:  sta tmp1                    ; colour
        ldy #0
        lda (sp),y                  ; s
        sta ptr3
        iny
        lda (sp),y
        sta ptr3+1
        iny
        lda (sp),y                  ; cy
        tax
        iny
        lda (sp),y                  ; cx
        sta tmp2
        clc                         ; ptr2 = $D800 + cy * 40 + cx
        adc r40lo,x
        sta ptr2
        lda r40hi,x
        adc #>COLRAM
        sta ptr2+1
        lda pt_scr                  ; ptr1 = screen + cy * 40 + cx
        clc
        adc ptr2
        sta ptr1
        lda pt_scr+1
        adc ptr2+1
        sec
        sbc #>COLRAM
        sta ptr1+1
        lda #40                     ; columns left
        sec
        sbc tmp2
        sta tmp2
        ldy #0
@ch:    cpy tmp2
        bcs @out
        lda (ptr3),y
        beq @out
        cmp #$C1                    ; 'A'..'Z' of cc65 (PETSCII $C1-$DA)
        bcc @lo
        cmp #$DB
        bcs @blank
        sbc #$C0 - 1                ; (carry clear)
        bne @put
@lo:    cmp #64                     ; 64..95: - 64
        bcc @sym
        cmp #96
        bcs @lc
        sbc #64 - 1                 ; (carry clear)
        bcs @put
@lc:    cmp #97                     ; 97..122: - 96
        bcc @blank
        cmp #123
        bcs @blank
        sbc #96 - 1                 ; (carry clear)
        bcs @put
@sym:   cmp #32                     ; 32..63 as they are
        bcs @put
@blank: lda #32
@put:   sta (ptr1),y
        lda tmp1
        sta (ptr2),y
        iny
        bne @ch
@out:
pt_end = * + 1                      ; incsp4 or incsp6 (self-modified: a
        jmp $FFFF                   ; JMP (abs) vector may cross a page)

; void r64_fill_screen (ph_u16 screen, ph_u8 code, ph_u8 color): the
; whole screen and colour RAM (render64.c fill_screen)
_r64_fill_screen:
        ldx #0
:       sta COLRAM,x
        sta COLRAM + 250,x
        sta COLRAM + 500,x
        sta COLRAM + 750,x
        inx
        cpx #250
        bne :-
        ldy #1
        lda (sp),y
        sta ptr1
        iny
        lda (sp),y
        sta ptr1+1
        ldy #0
        lda (sp),y                  ; code
        ldx #4                      ; 4 x 250 bytes
@blk:   ldy #249
:       sta (ptr1),y
        dey
        bne :-
        sta (ptr1),y
        pha
        lda ptr1
        clc
        adc #250
        sta ptr1
        bcc :+
        inc ptr1+1
:       pla
        dex
        bne @blk
        jmp incsp3

; void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 width,
;         ph_u8 color): n in decimal, right-aligned in width (at most 5)
; columns, as the C reference in render64.c (num_to_str)
        .bss
nb:     .res 6                      ; 5 places, leading zeros as spaces
nb_w:   .res 1
nb_col: .res 1

        .rodata
p10lo:  .byte <10000, <1000, <100, <10, <1
p10hi:  .byte >10000, >1000, >100, >10, >1

        .code
_r64_print_num:
        sta nb_col
        ldy #0
        lda (sp),y
        sta nb_w
        iny
        lda (sp),y
        sta ptr1
        iny
        lda (sp),y
        sta ptr1+1
        jsr incsp1                  ; leaves cx, cy, and n's place for s
        ldx #0
        stx tmp2                    ; digits so far
        stx nb + 5
@k:     ldy #'0'
@sub:   lda ptr1                    ; n >= 10^k: subtract it
        cmp p10lo,x
        lda ptr1+1
        sbc p10hi,x
        bcc @dig
        lda ptr1
        sbc p10lo,x                 ; (carry set)
        sta ptr1
        lda ptr1+1
        sbc p10hi,x
        sta ptr1+1
        iny
        bne @sub
@dig:   cpy #'0'                    ; a leading zero (not the last) is a
        bne @nz                     ; space
        lda tmp2
        bne @nz
        cpx #4
        beq @nz
        ldy #' '
        bne @st
@nz:    inc tmp2
@st:    tya
        sta nb,x
        inx
        cpx #5
        bne @k
        lda nb_w                    ; s = nb + 5 - max (width, digits)
        cmp tmp2
        bcs :+
        lda tmp2
:       sta tmp3
        lda #<(nb + 5)
        sec
        sbc tmp3
        ldy #0
        sta (sp),y
        lda #>(nb + 5)
        sbc #0
        iny
        sta (sp),y
        lda nb_col
        jmp _r64_print

; ---------------------------------------------------------------------------
; The races' draw hooks (race64.h; render64.c has the C references)
;
; void race_plot (ph_u8 x, ph_i16 y, const ph_u8 *mask, ph_u8 n,
;         ph_u8 color): mask centred on (x, y), y wrapping round the arena
        .export _race_plot, _race_line_from, _race_ldx, _race_ldy
        .import incsp2

B_LINE   = $057C                    ; b64_battle.line (checked in C)
B_NLINES = $059A                    ;            .num_lines
EL_PX    = 13                       ; b64_element.px, .py

        .bss
_race_ldx: .res 2
_race_ldy: .res 2

        .code
_race_plot:
        sta _rk_col
        ldy #0
        lda (sp),y                  ; n
        sta _rk_n
        lsr a
        sta tmp1                    ; n / 2
        iny
        lda (sp),y
        sta _rk_mask
        iny
        lda (sp),y
        sta _rk_mask+1
        iny
        lda (sp),y                  ; y - n / 2, wrapped
        sec
        sbc tmp1
        tax
        iny
        lda (sp),y
        sbc #0
        bmi @neg
        bne @sub                    ; 256..
        cpx #ARENA_H
        bcc @ok
@sub:   txa
        sec
        sbc #ARENA_H
        tax
        jmp @ok
@neg:   txa
        clc
        adc #ARENA_H
        tax
@ok:    stx _rk_y
        iny
        lda (sp),y                  ; x - n / 2 (wraps at 256)
        sec
        sbc tmp1
        sta _rk_x
        jsr _rk_plot
        jmp incsp6

; const b64_line *race_line_from (const b64_element *e, ph_u8 color):
; this frame's line from e of that colour, or NULL; race_ldx / race_ldy
; its end relative to its start (the short way round)
_race_line_from:
        sta tmp1                    ; colour
        ldy #0
        lda (sp),y
        sta ptr1
        iny
        lda (sp),y
        sta ptr1+1
        ldy #EL_PX
        lda (ptr1),y
        sta tmp2                    ; px
        iny
        lda (ptr1),y
        sta tmp3                    ; py
        jsr incsp2
        ldx #0
        ldy #0
@lp:    cpx _g_battle + B_NLINES
        bcs @none
        lda _g_battle + B_LINE + 4,y
        cmp tmp1
        bne @nx
        lda _g_battle + B_LINE,y
        cmp tmp2
        bne @nx
        lda _g_battle + B_LINE + 1,y
        cmp tmp3
        beq @hit
@nx:    tya
        clc
        adc #5
        tay
        inx
        bne @lp
@none:  lda #0
        tax
        rts
@hit:   lda _g_battle + B_LINE + 2,y    ; dx = (s8) (x1 - x0)
        sec
        sbc tmp2
        sta _race_ldx
        ldx #0
        cmp #$80
        bcc :+
        dex
:       stx _race_ldx+1
        lda _g_battle + B_LINE + 3,y    ; dy = y1 - y0, to -100..100
        sec
        sbc tmp3
        bcc @dneg
        cmp #ARENA_H / 2 + 1
        bcc @dp
        sbc #ARENA_H                    ; (carry set)
        ldx #$FF
        bne @dst
@dp:    ldx #0
        beq @dst
@dneg:  cmp #<-(ARENA_H / 2)
        bcs @dn
        adc #ARENA_H                    ; (carry clear)
        ldx #0
        beq @dst
@dn:    ldx #$FF
@dst:   sta _race_ldy
        stx _race_ldy+1
        tya                             ; &line[i]
        clc
        adc #<(_g_battle + B_LINE)
        pha
        lda #>(_g_battle + B_LINE)
        adc #0
        tax
        pla
        rts
