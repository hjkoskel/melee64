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
        .export _ld_sx, _ld_sy, _ld_sc, _ld_sxh, _ld_sen, _ld_sxx, _ld_syx
        .export _ld_cl_lo, _ld_cl_hi, _ld_cl_c, _ld_cl_n, _ld_cc, _ld_cr
        .import _ld_map, _ld_lev, popax, popa
        .importzp ptr1, ptr2

TOP_LINE   = 251
SPLIT_LINE = 214                    ; + the vertical scroll
PANEL_LINE = 231                    ; its first bad line (231 & 7 = 7)
LD_CL_N    = 64                     ; a buffer's colour cells (lnddraw64.h)
LD_CL_DEF  = 8                      ; the default: multicolour, black 11
COLS       = 121                    ; LD_COLS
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
_ld_cl_lo:  .res 2 * LD_CL_N        ; the buffers' colour cells: $D800 +
_ld_cl_hi:  .res 2 * LD_CL_N        ; offset, the colour
_ld_cl_c:   .res 2 * LD_CL_N
_ld_cl_n:   .res 2
_ld_cc:     .res 1                  ; ld_copy: the map's column, row
_ld_cr:     .res 1                  ; (signed) at the screen's 0, 0
cur:        .res 1                  ; the buffer shown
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
        pla
        tax
        pla
        rti

; void __fastcall__ ld_copy (unsigned char buf): the playfield's rows of
; buffer buf from the map, the screen's 0, 0 the map's _ld_cc, _ld_cr
; (the rows above and below the map: character 0)
_ld_copy:
        ldx #$C0
        cmp #0
        beq :+
        ldx #$C4
:       stx ptr2 + 1
        lda #0
        sta ptr2
        sta row
        lda #COLS
        sec
        sbc _ld_cc
        sta wrap                    ; the columns before the map wraps
@row:   lda _ld_cr
        clc
        adc row
        bmi @blank
        cmp #ROWS
        bcs @blank
        tax
        lda rows_lo,x
        clc
        adc _ld_cc
        sta ptr1
        lda rows_hi,x
        adc #0
        sta ptr1 + 1
        ldy #39
:       lda (ptr1),y
        sta (ptr2),y
        dey
        bpl :-
        lda wrap
        cmp #40
        bcs @next
        ; the columns past the map's edge: its first ones
        lda rows_lo,x
        sec
        sbc wrap
        sta ptr1
        lda rows_hi,x
        sbc #0
        sta ptr1 + 1
        ldy wrap
:       lda (ptr1),y
        sta (ptr2),y
        iny
        cpy #40
        bne :-
        jmp @next
@blank: lda #0
        ldy #39
:       sta (ptr2),y
        dey
        bpl :-
@next:  lda ptr2
        clc
        adc #40
        sta ptr2
        bcc :+
        inc ptr2 + 1
:       inc row
        lda row
        cmp #VIEW_ROWS
        bne @row
        rts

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
