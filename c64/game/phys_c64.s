;
;  phys_c64.s - the physics helpers that a program without MELEE's
;  battle needs too (HYPER: physics64.c's C versions are the host's
;  only): ph_arctan, ph_velocity_get_current, ph_velocity_get_next.
;  math_c64.s uses their internals (atan_core with its arguments in
;  alo / sgnx, blo / sgny; vcomp; gncomp).
;
        .include "zeropage.inc"

        .import popax
        .export _ph_arctan, _ph_velocity_get_current, _ph_velocity_get_next
        .export atan_core, vcomp, gncomp, alo, sgnx, blo, sgny

V_VEC_W   = 1                       ; ph_velocity offsets
V_FRACT_W = 5
V_ERR_W   = 9
V_INCR_W  = 13

        .bss
sgnx:   .res 1                      ; ph_arctan: high bytes of dx, dy
sgny:   .res 1
swap:   .res 1                      ; |dx| > |dy|
alo:    .res 1                      ; a = min, b = max of |dx|, |dy|
ahi:    .res 1
blo:    .res 1
bhi:    .res 1
quot:   .res 1
gn_off: .res 1                      ; gncomp: 0 (w) or 2 (h)

        .rodata
atantab:
        .byte 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 5
        .byte 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 8, 8, 8

        .code
; ---------------------------------------------------------------------------
; ph_u8 ph_arctan (ph_i16 dx, ph_i16 dy): UQM ARCTAN, 0..63 or 64 for (0,0)
; index = (min * 32 + max / 2) / max, exact (24-bit restoring division)
_ph_arctan:
        sta blo                     ; dy
        stx sgny
        jsr popax
        sta alo                     ; dx
        stx sgnx
; dx in alo / sgnx (high byte), dy in blo / sgny
atan_core:
        lda alo
        ora sgnx
        ora blo
        ora sgny
        bne @go
        lda #64
        ldx #0
        rts
@go:    lda sgny                    ; v2 = |dy| in blo / bhi
        sta bhi
        bpl :+
        lda #0
        sec
        sbc blo
        sta blo
        lda #0
        sbc bhi
        sta bhi
:       lda sgnx                    ; v1 = |dx| in alo / ahi
        sta ahi
        bpl :+
        lda #0
        sec
        sbc alo
        sta alo
        lda #0
        sbc ahi
        sta ahi
:       lda #0
        sta swap
        lda blo                     ; v1 > v2 ?  (v2 < v1)
        cmp alo
        lda bhi
        sbc ahi
        bcs @ordered
        inc swap                    ; a = v2, b = v1
        ldx alo
        lda blo
        sta alo
        stx blo
        ldx ahi
        lda bhi
        sta ahi
        stx bhi
@ordered:
        ; quot = (a * 32 + b / 2) / b, a <= b, b > 0: long division of a
        ; by b for 5 fraction bits (remainder r < b), then + 1 when
        ; r + b / 2 >= b (r, b / 2 < b: at most one more)
        lda #0
        sta quot
        lda alo                     ; integer bit: a >= b (a == b)
        cmp blo
        lda ahi
        sbc bhi
        bcc :+
        lda #0                      ; r = 0
        sta alo
        sta ahi
:       rol quot
        ldx #5
@div:   asl alo                     ; r *= 2
        rol ahi
        bcs @sub                    ; 17 bits: >= b
        lda alo
        cmp blo
        lda ahi
        sbc bhi
        bcc @no
@sub:   lda alo
        sec
        sbc blo
        sta alo
        lda ahi
        sbc bhi
        sta ahi
        sec
@no:    rol quot
        dex
        bne @div
        lda bhi                     ; r + b / 2 >= b ?
        lsr a
        sta tmp4
        lda blo
        ror a
        clc
        adc alo
        sta tmp3
        lda tmp4
        adc ahi
        bcs @inc
        tax
        lda tmp3
        cmp blo
        txa
        sbc bhi
        bcc @round
@inc:   inc quot
@round:

        ldx quot
        lda atantab,x
        ldy swap
        beq :+
        eor #$FF                    ; 16 - v
        sec
        adc #16
:       ldy sgnx
        bpl :+
        eor #$FF                    ; dx < 0: 64 - v
        sec
        adc #64
:       ldy sgny
        bmi @done
        sta tmp4
        lda blo                     ; dy > 0 (dy != 0): 32 - v
        ora bhi
        beq :+
        lda tmp4
        eor #$FF
        sec
        adc #32
        jmp @done
:       lda tmp4
@done:  and #63
        ldx #0
        rts

; ---------------------------------------------------------------------------
; void ph_velocity_get_current (const ph_velocity *v, ph_i16 *dx, ph_i16 *dy)
; d = (vector << 5) + fract - HIBYTE (incr)
_ph_velocity_get_current:
        sta ptr3                    ; pdy
        stx ptr3+1
        jsr popax
        sta ptr2                    ; pdx
        stx ptr2+1
        jsr popax
        sta ptr1                    ; v
        stx ptr1+1
        ldy #1                      ; vector_w
        jsr vcomp
        ldy #0
        sta (ptr2),y
        iny
        txa
        sta (ptr2),y
        ldy #3                      ; vector_h
        jsr vcomp
        ldy #0
        sta (ptr3),y
        iny
        txa
        sta (ptr3),y
        rts

; Y = offset of vector_w / vector_h; fract is 4 bytes on, incr 12 on
vcomp:  lda (ptr1),y                 ; vector << 5: lo << 5, (hi << 5) |
        tax                         ; (lo >> 3)
        lsr a
        lsr a
        lsr a
        sta tmp2
        iny
        lda (ptr1),y
        asl a
        asl a
        asl a
        asl a
        asl a
        ora tmp2
        sta tmp2
        txa
        asl a
        asl a
        asl a
        asl a
        asl a
        sta tmp1
        iny                         ; fract lo
        iny
        iny
        clc
        lda (ptr1),y
        adc tmp1
        sta tmp1
        iny
        lda (ptr1),y
        adc tmp2
        sta tmp2
        tya                         ; HIBYTE (incr): fract hi + 8
        clc
        adc #8
        tay
        sec
        lda tmp1
        sbc (ptr1),y
        sta tmp1
        lda tmp2
        sbc #0
        tax
        lda tmp1
        rts

; ---------------------------------------------------------------------------
; void ph_velocity_get_next (ph_velocity *v, ph_i16 *dx, ph_i16 *dy)
_ph_velocity_get_next:
        sta ptr3                    ; pdy
        stx ptr3+1
        jsr popax
        sta ptr2                    ; pdx
        stx ptr2+1
        jsr popax
        sta ptr1
        stx ptr1+1
        ldy #0
        jsr gncomp
        ldy #0
        sta (ptr2),y
        iny
        txa
        sta (ptr2),y
        ldy #2
        jsr gncomp
        ldy #0
        sta (ptr3),y
        iny
        txa
        sta (ptr3),y
        rts

; Y = 0 (w) / 2 (h): e = (u8) (error + fract); d = vector, and if e >= 32
; d += (signed char) incr, e -= 32; error = e.  -> A/X = d
gncomp:
        sty gn_off
        tya
        clc
        adc #V_ERR_W
        tay
        lda (ptr1),y
        sta tmp1
        lda gn_off
        clc
        adc #V_FRACT_W
        tay
        lda (ptr1),y
        clc
        adc tmp1
        sta tmp1
        lda gn_off
        clc
        adc #V_VEC_W
        tay
        lda (ptr1),y
        sta tmp2
        iny
        lda (ptr1),y
        sta tmp3
        lda tmp1
        cmp #32
        bcc @store
        sbc #32
        sta tmp1
        lda gn_off
        clc
        adc #V_INCR_W
        tay
        lda (ptr1),y
        ldx #0
        cmp #$80
        bcc :+
        dex
:       clc
        adc tmp2
        sta tmp2
        txa
        adc tmp3
        sta tmp3
@store: lda gn_off
        clc
        adc #V_ERR_W
        tay
        lda tmp1
        sta (ptr1),y
        iny
        lda #0
        sta (ptr1),y
        lda tmp2
        ldx tmp3
        rts

