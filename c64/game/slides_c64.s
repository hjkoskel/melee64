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
;  spaces), so the mode may change anywhere in it: the IRQ at line 223
;  (in row 21: 51 + 21 * 8 = 219..226) makes it text, the IRQ at line
;  251 (the lower border) a bitmap again for the next frame and counts
;  the frame.  sl_split 0: text all over (at 251 only).  sl_den: $10
;  shows the screen, 0 blanks it (the border's colour all over).  The
;  music (music_c64.s) ticks at 251.
;
        .export _sl_irq_install, _sl_frames, _sl_split, _sl_den
        .import _mus_tick

LINE_TEXT   = 223
LINE_BOTTOM = 251
D018_BMP    = $08               ; colours $C000, bitmap $E000
D018_TEXT   = $12               ; screen $C400, font $C800

        .bss
_sl_frames: .res 2              ; frames since the start (50 Hz)
_sl_split:  .res 1
_sl_den:    .res 1
phase:      .res 1              ; 0: the next IRQ is LINE_TEXT's

        .code
_sl_irq_install:
        sei
        lda #$7F
        sta $DC0D               ; CIA #1: no IRQ sources
        sta $DD0D               ; CIA #2: no NMI sources
        lda $DC0D
        lda $DD0D
        lda #$35                ; RAM, I/O in
        sta $01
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
