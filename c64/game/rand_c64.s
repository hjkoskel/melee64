;
;  rand_c64.s - UQM's TFB_Random step (libs/math/random.c) for
;  gstate64.c on the C64: cc65's C made it of two 32-bit divisions and
;  two 32-bit multiplications.  The same arithmetic, exactly:
;
;      t = A * (s % Q) - R * (s / Q)          (mod 2^32)
;      if (t > M) t -= M; else if (t == 0) t = 1;
;
;  (t "negative" becomes t - M as unsigned, as UQM's.)  s / Q has 16
;  bits for any 32-bit s (Q > 2^16): the division starts with s's high
;  word as the remainder (< Q) and brings in the low word's 16 bits.
;
;  ph_u32 __fastcall__ tfb_step (ph_u32 s);
;
;  RAND_HI (HYPER): all of it in HICODE, with gstate64.c ($E000: the
;  program has no room below the resident block).
;
        .importzp sreg
        .export _tfb_step

Q  = 127773
RA = 16807
RR = 2836

.ifdef RAND_HI
        .segment "HICODE"
.else
        .bss
.endif
rem:    .res 3                      ; the remainder, then s % Q
quo:    .res 2                      ; s / Q
dlo:    .res 2                      ; s's low word, shifted out
tmp:    .res 1
m1:     .res 2                      ; mul16: m1 * m2 -> prod
m2:     .res 2
prod:   .res 4
p1:     .res 4                      ; A * (s % Q)

.ifndef RAND_HI
        .code
.endif
_tfb_step:
        sta dlo
        stx dlo+1
        lda sreg
        sta rem
        lda sreg+1
        sta rem+1
        lda #0
        sta rem+2
        ldy #16
@div:   asl dlo
        rol dlo+1
        rol rem
        rol rem+1
        rol rem+2
        sec
        lda rem
        sbc #<Q
        tax
        lda rem+1
        sbc #>Q
        sta tmp
        lda rem+2
        sbc #^Q
        bcc @no                     ; rem < Q
        sta rem+2
        lda tmp
        sta rem+1
        stx rem                     ; (C still set: the bit is 1)
@no:    rol quo
        rol quo+1
        dey
        bne @div

        ; p1 = A * rem (17 bits: the low word, then A << 16 for bit 16)
        lda rem
        sta m1
        lda rem+1
        sta m1+1
        lda #<RA
        sta m2
        lda #>RA
        sta m2+1
        jsr mul16
        lda rem+2
        beq @p1
        clc
        lda prod+2
        adc #<RA
        sta prod+2
        lda prod+3
        adc #>RA
        sta prod+3
@p1:    ldx #3
@cp:    lda prod,x
        sta p1,x
        dex
        bpl @cp

        ; prod = R * quo
        lda quo
        sta m1
        lda quo+1
        sta m1+1
        lda #<RR
        sta m2
        lda #>RR
        sta m2+1
        jsr mul16

        ; t = p1 - prod
        sec
        lda p1
        sbc prod
        sta prod
        lda p1+1
        sbc prod+1
        sta prod+1
        lda p1+2
        sbc prod+2
        sta prod+2
        lda p1+3
        sbc prod+3
        sta prod+3
        bpl @pos
        ; t > M: t - M = (t - 2^31) + 1
        and #$7F
        sta prod+3
        inc prod
        bne @ret
        inc prod+1
        bne @ret
        inc prod+2
        bne @ret
        inc prod+3
        jmp @ret
@pos:   ora prod+2
        ora prod+1
        ora prod
        bne @ret
        lda #1                      ; t == 0
        sta prod
@ret:   lda prod+2
        sta sreg
        lda prod+3
        sta sreg+1
        lda prod
        ldx prod+1
        rts

; prod = m1 * m2 (16 x 16 -> 32 bits, unsigned); m2 is used up
mul16:  lda #0
        sta prod+2
        sta prod+3
        ldx #16
@l:     lsr m2+1
        ror m2
        bcc @s
        clc
        lda prod+2
        adc m1
        sta prod+2
        lda prod+3
        adc m1+1
        sta prod+3
@s:     ror prod+3
        ror prod+2
        ror prod+1
        ror prod
        dex
        bne @l
        rts
