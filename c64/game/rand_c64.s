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
;  RAND_FAST (LANDER: the surface's dither, a step per 4 cells): for
;  s < 2^31, without the division (about 300 cycles, not 3,700):
;
;      P = A * s; hi = P >> 31, u = (P & M) + hi    (M = 2^31 - 1)
;      r = u, k = hi; or, if u >= M, r = u - M, k = hi + 1
;
;  r is A * s mod M and k = P / M.  Schrage's t is r when s / Q = k,
;  r - M (< 0: UQM's t - M as unsigned, r + 2) when s / Q = k + 1; the
;  second exactly when r + R * (k + 1) >= M (the first leaves r at
;  most M - R * (k + 1) - A), so only for r >= M - R * 16808
;  (k < 16808) is R * (k + 1) made.  Its zero page: cc65's ptr1 ..
;  tmp3 (LANDER's interrupts use none of them).  A * s from a table of
;  b * A (b 0 .. 255, 3 bytes each: 768 bytes) that tfb_init makes; it
;  must run before the first step.  And TFB_Random itself (gstate64.c's:
;  g_uqm.seed stepped), without the C's 32-bit copies.
;
;  void tfb_init (void);  (RAND_FAST)
;
;  RAND_TAB (with RAND_FAST; ORBIT's overlay orbtopo: its own room
;  full): the table at RAND_TAB (3 pages) instead of in the BSS.
;
;  RAND_FUSED (with RAND_FAST, the table; LANDER: the map's dither, a
;  number for 4 cells): TFB_Random on the seed itself, the usual case
;  alone (about 230 cycles, not 330): s < 2^31 and r's top byte 1 ..
;  $7C (r = u, below LIM, not 0: 97% of them); else the step above.
;
;  RAND_SHIFT (with RAND_FAST; SOLARSYS: no room for the table): A * s
;  by shifts and adds, A = 2^14 + 2^8 + 2^7 + 2^5 + 2^2 + 2 + 1: s and
;  s << 8 at once, then s shifted on, added at its bits (bit 14: s << 6
;  a byte up), about 450 cycles (the table's: about 150; A's bits one
;  by one were about 1,450); tfb_init then does nothing.
;
        .importzp sreg
        .export _tfb_step
.ifdef RAND_FAST
        .export _TFB_Random, _tfb_init
.endif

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
.ifdef RAND_FAST
.ifdef RAND_SHIFT
.elseif .defined (RAND_TAB)
mtl = RAND_TAB                      ; b * A: low, middle, high bytes
mtm = RAND_TAB + 256
mth = RAND_TAB + 512
.else
mtl:    .res 256                    ; b * A: low, middle, high bytes
mtm:    .res 256
mth:    .res 256
.endif
.endif

.ifndef RAND_HI
        .code
.endif

.ifdef RAND_FAST
        .importzp ptr1, tmp1, tmp3
        .assert tmp1 = ptr1 + 8, error, "rand_c64.s: cc65's zero page moved"
        .assert tmp3 = ptr1 + 10, error, "rand_c64.s: cc65's zero page moved"
FP = ptr1                           ; P, 6 bytes; then r
FA = ptr1 + 6                       ; s's bytes; then hi, k + 1
FX = ptr1 + 10                      ; (RAND_SHIFT) FA's fifth byte: tmp3
LIM = 2147483647 - RR * 16808       ; r below it: t >= 0

.ifdef RAND_SHIFT
_tfb_init:
        rts
.else
; the table: b * A for b = 0 .. 255
_tfb_init:
        lda #0
        sta FP
        sta FP+1
        sta FP+2
        tax
@t:     lda FP
        sta mtl,x
        lda FP+1
        sta mtm,x
        lda FP+2
        sta mth,x
        clc
        lda FP
        adc #<RA
        sta FP
        lda FP+1
        adc #>RA
        sta FP+1
        bcc :+
        inc FP+2
:       inx
        bne @t
        rts
.endif

RES_GAME = $B6E0                    ; g_uqm (game/res64.h)
UG_SEED  = 863                      ; its seed (gstate64.h)
SEED     = RES_GAME + UG_SEED

.ifdef RAND_FUSED
.ifdef RAND_SHIFT
.error "rand_c64.s: RAND_FUSED needs the table"
.endif
_TFB_Random:
        ldy SEED+3
        bpl :+
        jmp tr_gen                  ; s >= 2^31
:       ldx SEED                    ; P = s * A: s0, s1's rows
        lda mtl,x
        sta FP
        ldy SEED+1
        lda mtm,x
        clc
        adc mtl,y
        sta FP+1
        lda mth,x
        adc mtm,y
        sta FP+2
        lda mth,y
        adc #0
        sta FP+3
        ldx SEED+2                  ; s2, s3's
        ldy SEED+3
        clc
        lda FP+2
        adc mtl,x
        sta FP+2
        lda FP+3
        adc mtm,x
        sta FP+3
        lda mth,x
        adc #0
        sta FP+4
        clc
        lda FP+3
        adc mtl,y
        sta FP+3
        lda FP+4
        adc mtm,y
        sta FP+4
        lda mth,y
        adc #0
        asl FP+3                    ; hi = P >> 31 (15 bits) into FA:
        rol FP+4                    ; P5 a bit up, P4's top bit in
        rol a
        sta FA+1
        lda FP+4
        sta FA
        lsr FP+3                    ; P & M: P3 without bit 7
        clc                         ; u = (P & M) + hi
        lda FP
        adc FA
        sta FP
        lda FP+1
        adc FA+1
        sta FP+1
        bcc :+
        inc FP+2
        bne :+
        inc FP+3
:       lda FP+3                    ; 1 .. $7C: r = u, t = r, not 0
        beq tr_gen
        cmp #<(LIM >> 24)
        bcs tr_gen
        sta SEED+3
        sta sreg+1
        lda FP+2
        sta SEED+2
        sta sreg
        ldx FP+1
        stx SEED+1
        lda FP
        sta SEED
        rts
tr_gen:                             ; (the seed as it was)
.else
_TFB_Random:
.endif
        lda SEED+2
        sta sreg
        lda SEED+3
        sta sreg+1
        lda SEED
        ldx SEED+1
        jsr _tfb_step
        sta SEED
        stx SEED+1
        ldy sreg
        sty SEED+2
        ldy sreg+1
        sty SEED+3
        rts

_tfb_step:
        ldy sreg+1
        bpl @fast
        jmp slow                    ; s >= 2^31: Schrage's, below
@fast:  sta FA                      ; P = s * A
        stx FA+1
        lda sreg
        sta FA+2
        sty FA+3
.ifdef RAND_SHIFT
        ; P = s (1 + 2^8): s's bytes once as they are, once a byte up
        lda FA                      ; (s < 2^31: P4 at most $80)
        sta FP
        clc
        adc FA+1
        sta FP+1
        lda FA+1
        adc FA+2
        sta FP+2
        lda FA+2
        adc FA+3
        sta FP+3
        lda FA+3
        adc #0
        sta FP+4
        lda #0
        sta FP+5
        sta FX                      ; FA, 5 bytes: s << n
        jsr shl                     ; + s << 1
        jsr addx
        jsr shl                     ; + s << 2
        jsr addx
        jsr shl                     ; + s << 5
        jsr shl
        jsr shl
        jsr addx
        jsr shl                     ; + s << 14: s << 6 a byte up (no
        clc                         ;   carry out of P5: P < 2^46)
        lda FP+1
        adc FA
        sta FP+1
        lda FP+2
        adc FA+1
        sta FP+2
        lda FP+3
        adc FA+2
        sta FP+3
        lda FP+4
        adc FA+3
        sta FP+4
        lda FP+5
        adc FX
        sta FP+5
        jsr shl                     ; + s << 7
        jsr addx
.else
        ldx FA
        lda mtl,x
        sta FP
        lda mtm,x
        sta FP+1
        lda mth,x
        sta FP+2
        ldx FA+1
        clc
        lda FP+1
        adc mtl,x
        sta FP+1
        lda FP+2
        adc mtm,x
        sta FP+2
        lda mth,x
        adc #0
        sta FP+3
        ldx FA+2
        clc
        lda FP+2
        adc mtl,x
        sta FP+2
        lda FP+3
        adc mtm,x
        sta FP+3
        lda mth,x
        adc #0
        sta FP+4
        ldx FA+3
        clc
        lda FP+3
        adc mtl,x
        sta FP+3
        lda FP+4
        adc mtm,x
        sta FP+4
        lda mth,x
        adc #0
        sta FP+5
.endif
        ; hi = P >> 31 (15 bits) into FA
        lda FP+3
        asl a
        lda FP+4
        rol a
        sta FA
        lda FP+5
        rol a
        sta FA+1
        ; u = (P & M) + hi
        lda FP+3
        and #$7F
        sta FP+3
        clc
        lda FP
        adc FA
        sta FP
        lda FP+1
        adc FA+1
        sta FP+1
        lda FP+2
        adc #0
        sta FP+2
        lda FP+3
        adc #0
        sta FP+3
        ldx #1                      ; k + 1 = hi + 1 ...
        tay
        bmi @fold                   ; u >= M: bit 31, or all ones
        cmp #$7F
        bne @k
        lda FP+2
        and FP+1
        and FP
        cmp #$FF
        bne @k
@fold:  inc FP                      ; r = u - M = (u + 1) & M
        bne :+
        inc FP+1
        bne :+
        inc FP+2
        bne :+
        inc FP+3
:       lda FP+3
        and #$7F
        sta FP+3
        ldx #2                      ; ... + 1 more
@k:     txa
        clc
        adc FA
        sta FA
        bcc :+
        inc FA+1
:       ; r >= LIM?
        lda FP+3
        cmp #<(LIM >> 24)
        bcc @plain
        bne @check
        lda FP+2
        cmp #<(LIM >> 16)
        bcc @plain
        bne @check
        lda FP+1
        cmp #<(LIM >> 8)
        bcc @plain
        bne @check
        lda FP
        cmp #<LIM
        bcc @plain
@check: lda FA                      ; r + R * (k + 1) >= M?
        sta m1
        lda FA+1
        sta m1+1
        lda #<RR
        sta m2
        lda #>RR
        sta m2+1
        jsr mul16
        clc
        lda prod
        adc FP
        sta prod
        lda prod+1
        adc FP+1
        sta prod+1
        lda prod+2
        adc FP+2
        sta prod+2
        lda prod+3
        adc FP+3
        bmi @plus2
        cmp #$7F
        bne @plain
        lda prod+2
        and prod+1
        and prod
        cmp #$FF
        bne @plain
@plus2: clc                         ; t < 0: r + 2
        lda FP
        adc #2
        sta FP
        bcc @out
        inc FP+1
        bne @out
        inc FP+2
        bne @out
        inc FP+3
        jmp @out
@plain: lda FP                      ; t = r; 0: 1
        ora FP+1
        ora FP+2
        ora FP+3
        bne @out
        lda #1
        sta FP
@out:   lda FP+2
        sta sreg
        lda FP+3
        sta sreg+1
        lda FP
        ldx FP+1
        rts
.ifdef RAND_SHIFT
; FA (5 bytes) <<= 1
shl:    asl FA
        rol FA+1
        rol FA+2
        rol FA+3
        rol FX
        rts

; P += FA (5 bytes; the carry into P5)
addx:   clc
        lda FP
        adc FA
        sta FP
        lda FP+1
        adc FA+1
        sta FP+1
        lda FP+2
        adc FA+2
        sta FP+2
        lda FP+3
        adc FA+3
        sta FP+3
        lda FP+4
        adc FX
        sta FP+4
        bcc :+
        inc FP+5
:       rts
.endif
slow:
.else
_tfb_step:
.endif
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
