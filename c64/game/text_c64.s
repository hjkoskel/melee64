;
;  text_c64.s - the text kernels of text64.c (6502, C64 build only):
;  r64_put_text, r64_print, r64_fill_screen, r64_print_num.  Same as the
;  C reference in text64.c.  Every mode program links it (the menus, the
;  battle's status panel).
;
;  Uses the cc65 scratch zero page (ptr1-3, tmp1-3).
;
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3
        .export r40lo, r40hi

COLRAM   = $D800

        .rodata
r40lo:                              ; row * 40 (render_c64.s uses it too)
        .repeat 25, I
        .byte <(I * 40)
        .endrep
r40hi:
        .repeat 25, I
        .byte >(I * 40)
        .endrep

; ---------------------------------------------------------------------------
; void r64_put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
;         ph_u8 color): s at (cx, cy) of the screen, up to column 39, with
; its colour.  Same as the C reference in text64.c (screen_code: cc65
; PETSCII literals to our charset).  The menus and the status panel.
        .export _r64_put_text, _r64_fill_screen, _r64_print, _r64_print_num
        .importzp sp
        .import incsp1, incsp3, incsp4, incsp6

        .bss
pt_scr: .res 2                      ; screen

        .code
; void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color): on
; screen A (text64.c)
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
; whole screen and colour RAM (text64.c r64_fill_screen)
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
; columns, as the C reference in text64.c (num_to_str)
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

