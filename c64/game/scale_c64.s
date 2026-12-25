;
;  scale_c64.s - ss64.c's ss_scale for SOLARSYS (PH_SINE_ASM; ss64.h):
;  the sign of v times (7 |v|) >> ss_shift (7..10), the product in 24
;  bits (|v| <= 32768).  As the C's for every v and shift: make
;  scalecheck runs it in a 6502 emulator (tools/scale_host.s,
;  tools/scalecheck.py).
;
;  ph_i16 __fastcall__ ss_scale7 (ph_i16 v)
;
.ifndef SCALE_HOST
        .include "zeropage.inc"
        .bss
_ss_shift:      .res 1
.endif
        .export _ss_scale7, _ss_shift

        .code
_ss_scale7:
        stx tmp1                    ; bit 7: v < 0
        cpx #0
        bpl @pos
        eor #$FF                    ; u = -v
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
@pos:   sta ptr1                    ; u
        stx ptr1+1
        stx ptr2+1                  ; 8 u: tmp2 ptr2+1 A
        ldy #0
        sty tmp2
        asl a
        rol ptr2+1
        rol tmp2
        asl a
        rol ptr2+1
        rol tmp2
        asl a
        rol ptr2+1
        rol tmp2
        sec                         ; 7 u = 8 u - u: tmp2 ptr2+1 ptr2
        sbc ptr1
        sta ptr2
        lda ptr2+1
        sbc ptr1+1
        sta ptr2+1
        lda tmp2
        sbc #0
        sta tmp2
        ldy _ss_shift               ; >> 8 by taking bytes, then the rest
        cpy #8
        bcs @ge8
        asl ptr2                    ; s = 7: (7 u << 1) >> 8
        rol ptr2+1
        rol tmp2
        bcc @take                   ; (always: 7 u < 2^18)
@ge8:   beq @take
@r:     lsr tmp2                    ; s = 9, 10
        ror ptr2+1
        dey
        cpy #8
        bne @r
@take:  lda ptr2+1
        ldx tmp2
        bit tmp1
        bpl @out
        eor #$FF                    ; v < 0: negated
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
@out:   rts
