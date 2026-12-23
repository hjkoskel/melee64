;
;  sqrt_c64.s - ph_square_root (physics64.h) for the C64: from
;  math_c64.s, on its own for the programs without the battle (HYPER).
;  UQM64's square_root (gstate64.h, UQM's libs/math/sqrt.c) too: it is
;  the same floor (sqrt (value)) (checked against it over 22 million
;  values; gstate64.c has it in C for the host).
;

        .include "zeropage.inc"

; it works in the C runtime's scratch zero page
sv0 = ptr1
sv1 = ptr1+1
sv2 = ptr2
sv3 = ptr2+1
se0 = ptr3
se1 = ptr3+1
se2 = ptr4
st0 = ptr4+1
st1 = tmp1
st2 = tmp2
sr0 = tmp3
sr1 = tmp4

        .code

; ph_u16 ph_square_root (ph_u32 value): floor (sqrt (value)), bit by bit
        .export _ph_square_root, _square_root

_square_root:
_ph_square_root:
        sta sv0
        stx sv1
        lda sreg
        sta sv2
        lda sreg+1
        sta sv3
        lda #0
        sta sr0
        sta sr1
        sta se0
        sta se1
        sta se2
        ldx #16
@zero:  lda sv3                     ; a top byte of 0: 4 steps that change
        bne @loop                   ; nothing (remainder, root 0): skipped
        lda sv2
        sta sv3
        lda sv1
        sta sv2
        lda sv0
        sta sv1
        lda #0
        sta sv0
        txa
        sec
        sbc #4
        tax
        bne @zero
        beq @end                    ; (value 0)
@loop:  ldy #2                      ; remainder = remainder * 4 + top 2 bits
:       asl sv0
        rol sv1
        rol sv2
        rol sv3
        rol se0
        rol se1
        rol se2
        dey
        bne :-
        asl sr0                     ; root *= 2
        rol sr1
        lda sr0                     ; t = root * 2 + 1
        asl a
        ora #1
        sta st0
        lda sr1
        rol a
        sta st1
        lda #0
        rol a
        sta st2
        lda se0                     ; remainder >= t ?
        cmp st0
        lda se1
        sbc st1
        lda se2
        sbc st2
        bcc @next
        lda se0
        sbc st0                     ; carry is set
        sta se0
        lda se1
        sbc st1
        sta se1
        lda se2
        sbc st2
        sta se2
        inc sr0                     ; root += 1 (bit 0 is clear)
@next:  dex
        bne @loop
@end:   lda sr0
        ldx sr1
        rts

