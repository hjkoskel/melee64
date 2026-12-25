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
