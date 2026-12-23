;
;  sine_c64.s - ph_sine for the programs with the physics in C (PH_C)
;  that link it (PH_SINE_ASM: SOLARSYS).  As physics64.c's:
;  (ph_sinetab[angle & 63] * magnitude) >> 14, the 32-bit product's
;  bits 14..29 (the shift is a floor, as the C's on two's complement).
;  The product is cc65's imul16x16r32; the C version spends most of
;  its time shifting the 32-bit product (math_c64.s has a faster one,
;  but its multiply needs 1 KB of tables).
;
;  ph_i16 __fastcall__ ph_sine (ph_u8 angle, ph_i16 magnitude)
;
        .include "zeropage.inc"

        .export _ph_sine
        .import _ph_sinetab, popa, imul16x16r32

        .code
_ph_sine:
        sta ptr2                    ; the magnitude
        stx ptr2+1
        jsr popa                    ; the angle
        and #63
        asl a
        tay
        lda _ph_sinetab,y
        sta ptr1
        lda _ph_sinetab+1,y
        sta ptr1+1
        lda ptr2
        ldx ptr2+1
        jsr imul16x16r32            ; A X sreg sreg+1 = ptr1 * AX
        txa                         ; bits 14..29: (product << 2) >> 16
        asl a
        rol sreg
        rol sreg+1
        asl a
        rol sreg
        rol sreg+1
        lda sreg
        ldx sreg+1
        rts

; ---------------------------------------------------------------------------
; ss64.c's scale_loc: the sign of v times (7 |v|) >> ss_shift (7..10),
; the product in 24 bits (|v| <= 32768).
;
;  ph_i16 __fastcall__ ss_scale7 (ph_i16 v)
        .export _ss_scale7, _ss_shift
        .import negax

        .bss
_ss_shift:      .res 1

        .code
_ss_scale7:
        stx tmp1                    ; bit 7: v < 0
        cpx #0
        bpl @pos
        jsr negax
@pos:   sta ptr1                    ; u = |v|
        stx ptr1+1
        sta ptr2                    ; 8 u: tmp2 ptr2+1 ptr2
        stx ptr2+1
        lda #0
        sta tmp2
        ldy #3
@x8:    asl ptr2
        rol ptr2+1
        rol tmp2
        dey
        bne @x8
        lda ptr2                    ; 7 u = 8 u - u
        sec
        sbc ptr1
        sta ptr2
        lda ptr2+1
        sbc ptr1+1
        sta ptr2+1
        lda tmp2
        sbc #0
        sta tmp2
        lda _ss_shift               ; >> 8 by taking bytes, then the rest
        sec
        sbc #8
        bcs @ge8
        asl ptr2                    ; s = 7: (7 u << 1) >> 8
        rol ptr2+1
        rol tmp2
        lda ptr2+1
        ldx tmp2
        jmp @sign
@ge8:   tay                         ; s - 8: 0..2
        lda ptr2+1
        ldx tmp2
        cpy #0
        beq @sign
@r:     pha
        txa
        lsr a
        tax
        pla
        ror a
        dey
        bne @r
@sign:  bit tmp1
        bpl @out
        jmp negax
@out:   rts
