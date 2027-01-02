;
;  slides_c64.s - the SLIDES program's machine set-up and raster
;  interrupt (PAL; game/main_slides.c).
;
;  sl_irq_install banks the ROMs out ($01 = $35), takes the CPU's
;  vectors and starts the raster IRQ.  VIC bank 3: a picture is a
;  multicolour bitmap at $E000 with its colours at $C000; the text (the
;  subtitles, the prompts) is on the screen at $C400 with the font at
;  $C800.  The screen is split (sl_split 1): bitmap down to character
;  row 21, text from there.  Row 21 is black in both (the picture's
;  bitmap is 0 there, its colours a space; the text screen's row is
;  spaces), so the mode may change anywhere in it: the IRQ at line 219
;  (row 21: 51 + 21 * 8 = 219..226; at its start: the sprites end with
;  the picture) makes it text, the IRQ at line
;  251 (the lower border) a bitmap again for the next frame and counts
;  the frame.  sl_split 0: text all over (at 251 only).  sl_den: $10
;  shows the screen, 0 blanks it (the border's colour all over).  The
;  music (music_c64.s) ticks at 251.
;
;  The sprites (the ending's animations, main_slides.c ANIM): sl_spr is
;  their registers' copy, put in at 251 when sl_spr_go is set (then
;  cleared): 0-15 $D000-$D00F, 16 $D010, 17 $D015, 18 $D017, 19 $D01C,
;  20 $D01D, 21-28 the colours ($D027-), 29-36 the pointers (the
;  picture's screen's, $C3F8-), 37 $D025, 38 $D026.  They are on in the
;  picture only: off at 219 (the text below), on again at 251; as one
;  drawn goes on to its last row all the same, the text's screen's
;  pointers ($C7F8-) are all the empty block 82 ($D480).
;
        .export _sl_irq_install, _sl_frames, _sl_split, _sl_den
        .export _sl_spr, _sl_spr_go, _sl_unpack, _sl_cells
        .import _mus_tick, popax
        .importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, sreg

LINE_TEXT   = 219
BITMAP      = $E000
PIC_SCR     = $C000
COLOUR      = $D800
LINE_BOTTOM = 251
D018_BMP    = $08               ; colours $C000, bitmap $E000
D018_TEXT   = $12               ; screen $C400, font $C800

        .bss
_sl_frames: .res 2              ; frames since the start (50 Hz)
_sl_split:  .res 1
_sl_den:    .res 1
phase:      .res 1              ; 0: the next IRQ is LINE_TEXT's
_sl_spr:    .res 39
_sl_spr_go: .res 1

        .code
_sl_irq_install:
        sei
        lda #$7F
        sta $DC0D               ; CIA #1: no IRQ sources
        sta $DD0D               ; CIA #2: no NMI sources
        lda $DC0D
        lda $DD0D
        lda #$34                ; (the RAM under the I/O)
        sta $01
        lda #0
        ldx #63
:       sta $D480,x             ; the empty sprite block (82)
        dex
        bpl :-
        lda #$35                ; RAM, I/O in
        sta $01
        lda #82
        ldx #7
:       sta $C7F8,x             ; the text's sprites: empty
        dex
        bpl :-
        lda #<irq
        sta $FFFE
        lda #>irq
        sta $FFFF
        lda #<nmi
        sta $FFFA
        lda #>nmi
        sta $FFFB
        lda #0
        sta _sl_split
        sta _sl_den
        sta _sl_spr + 17
        sta _sl_spr_go
        sta $D015
        sta _sl_frames
        sta _sl_frames + 1
        lda #1
        sta phase
        lda #LINE_BOTTOM
        sta $D012
        lda #$0B                ; blank, text, 25 rows (raster bit 8: 0)
        sta $D011
        lda #$01
        sta $D01A               ; raster IRQ on
        lda #$FF
        sta $D019
        cli
        rts

irq:
        pha
        lda #$FF
        sta $D019
        lda phase
        bne @bottom
        lda #0                  ; (no sprites in the text)
        sta $D015
        lda #D018_TEXT          ; row 21: text from here
        sta $D018
        lda #$08
        sta $D016
        lda #$0B
        ora _sl_den
        sta $D011
        lda #LINE_BOTTOM
        sta $D012
        inc phase
        pla
        rti
@bottom:
        inc _sl_frames
        bne :+
        inc _sl_frames + 1
:       txa
        pha
        tya
        pha
        jsr _mus_tick
        lda _sl_spr_go
        beq @spr_on
        ldx #15
:       lda _sl_spr,x
        sta $D000,x
        dex
        bpl :-
        lda _sl_spr + 16
        sta $D010
        lda _sl_spr + 18
        sta $D017
        lda _sl_spr + 19
        sta $D01C
        lda _sl_spr + 20
        sta $D01D
        ldx #7
:       lda _sl_spr + 21,x
        sta $D027,x
        lda _sl_spr + 29,x
        sta $C3F8,x
        dex
        bpl :-
        lda _sl_spr + 37
        sta $D025
        lda _sl_spr + 38
        sta $D026
        lda #0
        sta _sl_spr_go
@spr_on:
        lda _sl_spr + 17
        sta $D015
        pla
        tay
        pla
        tax
        lda _sl_split
        beq @text
        lda #D018_BMP           ; the next frame's picture
        sta $D018
        lda #$18                ; multicolour
        sta $D016
        lda #$2B                ; bitmap, 25 rows
        ora _sl_den
        sta $D011
        lda #LINE_TEXT
        sta $D012
        lda #0
        sta phase
        pla
        rti
@text:  lda #D018_TEXT
        sta $D018
        lda #$08
        sta $D016
        lda #$0B
        ora _sl_den
        sta $D011
        pla
nmi:    rti
;
;  void __fastcall__ sl_unpack (const ph_u8 *s, ph_u8 *d, ph_u16 n):
;  tools/mkslides.py's pack undone (main_slides.c: a picture, an
;  animation's cells): a byte b < $80, b + 1 bytes as they are; b >=
;  $80, ((b >> 3) & 15) + 3 bytes from ((b & 7) << 8 | the next) + 1
;  back.  Until n bytes are out.
;
_sl_unpack:
        sta tmp1
        stx tmp2
        jsr popax
        sta ptr2                ; d
        stx ptr2 + 1
        clc
        adc tmp1
        sta ptr4                ; the end
        txa
        adc tmp2
        sta ptr4 + 1
        jsr popax
        sta ptr1                ; s
        stx ptr1 + 1
@loop:  lda ptr2 + 1
        cmp ptr4 + 1
        bcc @go
        bne @done
        lda ptr2
        cmp ptr4
        bcs @done
@go:    ldy #0
        lda (ptr1),y
        bmi @copy
        tax                     ; b + 1 bytes
        inc ptr1
        bne @lit
        inc ptr1 + 1
@lit:   lda (ptr1),y
        sta (ptr2),y
        iny
        dex
        bpl @lit
        tya
        clc
        adc ptr1
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       tya
        clc
        adc ptr2
        sta ptr2
        bcc @loop
        inc ptr2 + 1
        bne @loop
@copy:  pha
        lsr
        lsr
        lsr
        and #15
        clc
        adc #3
        tax                     ; the length
        pla
        and #7
        sta tmp2
        iny
        lda (ptr1),y
        sta tmp1                ; the distance - 1
        sec                     ; ptr3 = d - distance - 1 ... - 1
        lda ptr2
        sbc tmp1
        sta ptr3
        lda ptr2 + 1
        sbc tmp2
        sta ptr3 + 1
        lda ptr3
        bne :+
        dec ptr3 + 1
:       dec ptr3
        lda ptr1
        clc
        adc #2
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       ldy #0
@cp:    lda (ptr3),y
        sta (ptr2),y
        iny
        dex
        bne @cp
        tya
        clc
        adc ptr2
        sta ptr2
        bcc @loop
        inc ptr2 + 1
        jmp @loop
@done:  rts
;
;  void __fastcall__ sl_cells (const ph_u8 *r): an animation's cells
;  (tools/mkvictory.py: the runs (cells kept, changed; 0 0 the end),
;  then each changed cell's 10 bytes: its bitmap's 8, its screen
;  colour, its colour RAM's) put in the picture
;
_sl_cells:
        sta ptr1                ; the runs
        stx ptr1 + 1
        sta ptr2
        stx ptr2 + 1
@find:  ldy #0                  ; the cells' bytes: after 0 0
        lda (ptr2),y
        iny
        ora (ptr2),y
        tax
        lda ptr2
        clc
        adc #2
        sta ptr2
        bcc :+
        inc ptr2 + 1
:       txa
        bne @find
        lda #<BITMAP
        sta ptr3
        lda #>BITMAP
        sta ptr3 + 1
        lda #<PIC_SCR
        sta ptr4
        sta sreg
        lda #>PIC_SCR
        sta ptr4 + 1
        lda #>COLOUR
        sta sreg + 1
@run:   ldy #0
        lda (ptr1),y            ; kept
        sta tmp1
        iny
        lda (ptr1),y            ; changed
        sta tmp2
        ora tmp1
        bne :+
        rts
:       lda ptr1
        clc
        adc #2
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       lda tmp1                ; the kept: passed
        clc
        adc ptr4
        sta ptr4
        sta sreg
        bcc :+
        inc ptr4 + 1
        inc sreg + 1
:       lda tmp1                ; (the bitmap: 8 each)
        ldx #0
        stx tmp1
        asl
        rol tmp1
        asl
        rol tmp1
        asl
        rol tmp1
        clc
        adc ptr3
        sta ptr3
        lda tmp1
        adc ptr3 + 1
        sta ptr3 + 1
        ldx tmp2
        beq @run
@cell:  ldy #7
:       lda (ptr2),y
        sta (ptr3),y
        dey
        bpl :-
        ldy #8
        lda (ptr2),y
        ldy #0
        sta (ptr4),y
        ldy #9
        lda (ptr2),y
        ldy #0
        sta (sreg),y
        lda ptr2
        clc
        adc #10
        sta ptr2
        bcc :+
        inc ptr2 + 1
:       lda ptr3
        clc
        adc #8
        sta ptr3
        bcc :+
        inc ptr3 + 1
:       inc ptr4
        inc sreg
        bne :+
        inc ptr4 + 1
        inc sreg + 1
:       dex
        bne @cell
        jmp @run
