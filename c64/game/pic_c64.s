;
;  pic_c64.s - a ship's picture on its loading screen (render64.c
;  r64_load_ship; the files: tools/mkpic.py, data/pics/pNN).
;
;  void __fastcall__ show_picture (const ph_u8 *p);
;
;  p (the file, loaded into the ship's code slot):
;      cols, rows, chars, $D022, $D023,
;      cols x rows screen codes, cols x rows colour RAM values,
;      the characters, zero-RLE packed (a zero byte, then a count of
;      zeros; tools/mkgfx.py rle0),
;      the description: a line count, then per line its colour (0-7)
;      and its screen codes, 0-terminated (from row PIC_DESC, column 1)
;  The cells go to screen A centred in rows PIC_TOP..PIC_TOP+12, the
;  characters to codes 96.. ($CB00; battle_screen clears them again),
;  then multicolour text mode is switched on.
;
        .export _show_picture
        .include "zeropage.inc"

PIC_TOP  = 2                        ; render64.c PIC_TOP
PIC_DESC = 20                       ; render64.c PIC_DESC
SCREEN_A = $C000
CHARS96  = $C800 + 96 * 8

; ptr1: the codes, ptr4: the colours (then the packed characters),
; ptr2: the screen, ptr3: colour RAM; tmp1 the width, tmp2 the rows
_show_picture:
        sta ptr1
        stx ptr1+1
        ldy #0
        lda (ptr1),y
        sta tmp1                    ; cols
        iny
        lda (ptr1),y
        sta tmp2                    ; rows
        iny
        lda (ptr1),y
        sta tmp3                    ; chars
        iny
        lda (ptr1),y
        sta $D022
        iny
        lda (ptr1),y
        sta $D023
        ; the codes after the 5 header bytes
        lda ptr1
        clc
        adc #5
        sta ptr1
        bcc :+
        inc ptr1+1
:
        ; the colours cols x rows further: ptr4
        lda ptr1
        sta ptr4
        lda ptr1+1
        sta ptr4+1
        ldx tmp2
@mul:   lda ptr4
        clc
        adc tmp1
        sta ptr4
        bcc :+
        inc ptr4+1
:       dex
        bne @mul
        ; the first cell: row PIC_TOP + (13 - rows) / 2, column (40 - cols) / 2
        lda #13
        sec
        sbc tmp2
        lsr a
        clc
        adc #PIC_TOP
        tax
        lda #40
        sec
        sbc tmp1
        lsr a
        sta ptr2
        lda #>SCREEN_A
        sta ptr2+1
@row40: dex
        bmi @at
        lda ptr2
        clc
        adc #40
        sta ptr2
        bcc @row40
        inc ptr2+1
        bne @row40                  ; (always)
@at:
        ; each row: codes to the screen, colours to colour RAM
@rows:  lda ptr2
        sta ptr3
        lda ptr2+1
        clc
        adc #>($D800 - SCREEN_A)
        sta ptr3+1
        ldy tmp1
@cell:  dey
        lda (ptr1),y
        sta (ptr2),y
        lda (ptr4),y
        sta (ptr3),y
        tya
        bne @cell
        lda ptr2                    ; the next row
        clc
        adc #40
        sta ptr2
        bcc :+
        inc ptr2+1
:       ldx #ptr1                   ; both sources: + cols
        jsr advance
        ldx #ptr4
        jsr advance
        dec tmp2
        bne @rows

        ; the characters (ptr4 now at them) to $CB00: chars x 8 bytes
        lda #<CHARS96
        sta ptr2
        lda #>CHARS96
        sta ptr2+1
        lda tmp3                    ; the end: CHARS96 + chars x 8
        ldx #0
        stx ptr3+1
        asl a
        rol ptr3+1
        asl a
        rol ptr3+1
        asl a
        rol ptr3+1
        clc
        adc #<CHARS96
        sta ptr3
        lda ptr3+1
        adc #>CHARS96
        sta ptr3+1
        ldy #0
@unp:   lda ptr2
        cmp ptr3
        bne @more
        lda ptr2+1
        cmp ptr3+1
        beq @done
@more:  jsr getz
        bne @one
        jsr getz                    ; a run of zeros: its length
        tax
        lda #0
@zero:  sta (ptr2),y
        inc ptr2
        bne :+
        inc ptr2+1
:       dex
        bne @zero
        beq @unp
@one:   sta (ptr2),y
        inc ptr2
        bne @unp
        inc ptr2+1
        bne @unp                    ; (always)
@done:
        ; the description (ptr4 now at it): ptr1 a row, ptr3 its colours
        lda #<(SCREEN_A + PIC_DESC * 40 + 1)
        sta ptr1
        lda #>(SCREEN_A + PIC_DESC * 40 + 1)
        sta ptr1+1
        jsr getz                    ; lines
        beq @tdone
        sta tmp2
@line:  lda ptr1
        sta ptr3
        lda ptr1+1
        clc
        adc #>($D800 - SCREEN_A)
        sta ptr3+1
        jsr getz                    ; its colour
        sta tmp1
        ldy #0
@ch:    jsr getz
        beq @eol
        sta (ptr1),y
        lda tmp1
        sta (ptr3),y
        iny
        bne @ch                     ; (always)
@eol:   lda ptr1
        clc
        adc #40
        sta ptr1
        bcc :+
        inc ptr1+1
:       dec tmp2
        bne @line
@tdone: lda #$D8                    ; multicolour text, 40 columns
        sta $D016
        rts

; the next packed byte (ptr4) to A, Z from it (X = 0 after)
getz:   ldx #0
        lda (ptr4,x)
        inc ptr4
        bne :+
        inc ptr4+1
:       cmp #0
        rts

; the pointer at zero page X: + cols (tmp1)
advance:
        lda 0,x
        clc
        adc tmp1
        sta 0,x
        bcc :+
        inc 1,x
:       rts
