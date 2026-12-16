;
;  math_c64.s - 6502 versions of the small geometry helpers the sim and
;  the AI call many times per step.  Each matches its C reference
;  exactly (physics64.c, battle64.c), which `make vice-bench` checks by
;  comparing the sim checksum with the host build.
;
;  cc65 calling convention: the last argument in A/X, the others on the
;  C stack (the callee pops them); results in A/X.
;
        .include "zeropage.inc"

; ph_square_root works in the C runtime's scratch zero page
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
        .import popax

        .export _b64_wrap_dx, _b64_wrap_dy, _b64_dist, _b64_ddx, _b64_ddy
        .export _ph_arctan, _ph_velocity_get_current

E_X     = 19                        ; b64_element.x, .y (battle64.c asserts)
E_Y     = 21

        .bss
_b64_ddx:       .res 2              ; wrapped delta of the last b64_dist
_b64_ddy:       .res 2
sgnx:   .res 1                      ; ph_arctan: high bytes of dx, dy
sgny:   .res 1
swap:   .res 1                      ; |dx| > |dy|
alo:    .res 1                      ; a = min, b = max of |dx|, |dy|
ahi:    .res 1
blo:    .res 1
bhi:    .res 1
quot:   .res 1

        .rodata
atantab:
        .byte 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 5
        .byte 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 8, 8, 8

        .code
; ---------------------------------------------------------------------------
; ph_i16 b64_wrap_dx (ph_i16 dx): into -2048..2047 (world width 4096)
_b64_wrap_dx:
        pha
        txa
        and #$0F
        cmp #$08
        bcc :+
        ora #$F0
:       tax
        pla
        rts

; ---------------------------------------------------------------------------
; ph_i16 b64_wrap_dy (ph_i16 dy): > 1600 -> -3200, < -1600 -> +3200
_b64_wrap_dy:
        sta tmp1
        stx tmp2
        txa
        bmi @neg
        lda tmp1                    ; dy >= 1601 ?
        cmp #<1601
        lda tmp2
        sbc #>1601
        bcc @keep
        lda tmp1
        sec
        sbc #<3200
        tay
        lda tmp2
        sbc #>3200
        tax
        tya
        rts
@neg:   lda tmp1                    ; dy + 1600 < 0 ?
        clc
        adc #<1600
        lda tmp2
        adc #>1600
        bpl @keep
        lda tmp1
        clc
        adc #<3200
        tay
        lda tmp2
        adc #>3200
        tax
        tya
        rts
@keep:  lda tmp1
        ldx tmp2
        rts

; ---------------------------------------------------------------------------
; ph_u16 b64_dist (const b64_element *a, const b64_element *t)
; wrapped world delta t - a into b64_ddx / b64_ddy, and the octagonal
; distance estimate in UQM px: max + min / 2 of |d| >> 2
_b64_dist:
        sta ptr2                    ; t
        stx ptr2+1
        jsr popax
        sta ptr1                    ; a
        stx ptr1+1
        jsr dist_delta
        jmp dist_est

; b64_ddx / b64_ddy = t (ptr2) - a (ptr1), wrapped
dist_delta:
        ldy #E_X
        sec
        lda (ptr2),y
        sbc (ptr1),y
        sta _b64_ddx
        iny
        lda (ptr2),y
        sbc (ptr1),y
        and #$0F                    ; wrap_dx
        cmp #$08
        bcc :+
        ora #$F0
:       sta _b64_ddx+1
        iny
        sec
        lda (ptr2),y
        sbc (ptr1),y
        sta tmp3
        iny
        lda (ptr2),y
        sbc (ptr1),y
        tax
        lda tmp3
        jsr _b64_wrap_dy
        sta _b64_ddy
        stx _b64_ddy+1
        rts

dist_est:
        lda _b64_ddx
        ldx _b64_ddx+1
        jsr absq
        lda tmp1
        sta ptr3                    ; ax
        lda tmp2
        sta ptr3+1
        lda _b64_ddy
        ldx _b64_ddy+1
        jsr absq                    ; ay in tmp1/2
        lda tmp1
        cmp ptr3
        lda tmp2
        sbc ptr3+1
        bcs @aymax                  ; ay >= ax
        lsr tmp2                    ; ax + ay / 2
        ror tmp1
        lda ptr3
        clc
        adc tmp1
        tay
        lda ptr3+1
        adc tmp2
        tax
        tya
        rts
@aymax: lsr ptr3+1                  ; ay + ax / 2
        ror ptr3
        lda tmp1
        clc
        adc ptr3
        tay
        lda tmp2
        adc ptr3+1
        tax
        tya
        rts

; |A/X| >> 2 into tmp1/tmp2
absq:   cpx #$80
        bcc @pos
        eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
@pos:   stx tmp2
        lsr tmp2
        ror a
        lsr tmp2
        ror a
        sta tmp1
        rts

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
; 16 x 16 -> 32 bit unsigned multiply: mula * mulb -> prod (mula is
; destroyed)
        .bss
mula:   .res 2
mulb:   .res 2
prod:   .res 4
msign:  .res 1
sqa:    .res 4                      ; ph_velocity_squared: dx * dx
sq_l:   .res 1                      ; usq16
sq_h:   .res 1
sq_c:   .res 1
ma:     .res 1                      ; mul8
mb:     .res 1
pl:     .res 1
ph:     .res 1
s0:     .res 1                      ; mul_init
s1:     .res 1
s2:     .res 1
d0:     .res 1
d1:     .res 1


        .code
umul16:
        lda mula                    ; al * bl
        ldx mulb
        jsr mul8
        sta prod
        stx prod+1
        lda #0
        sta prod+2
        sta prod+3
        lda mula+1                  ; (most values fit in a byte)
        beq @noah
        ldx mulb                    ; ah * bl
        jsr mul8
        jsr add_mid
        lda mula+1                  ; ah * bh
        ldx mulb+1
        beq @noah
        jsr mul8
        clc
        adc prod+2
        sta prod+2
        txa
        adc prod+3
        sta prod+3
@noah:  ldx mulb+1                  ; al * bh
        beq @done
        lda mula
        jsr mul8
        jsr add_mid
@done:  rts

; prod += (X:A) << 8
add_mid:
        clc
        adc prod+1
        sta prod+1
        txa
        adc prod+2
        sta prod+2
        bcc :+
        inc prod+3
:       rts

; A * X (unsigned 8 bit) -> X:A, by quarter squares:
; a * b = f(a + b) - f(|a - b|), f(n) = n * n / 4 (tables built at start)
mul8:   sta ma
        stx mb
        clc
        adc mb
        tay
        bcs @hi
        lda sqlo,y
        sta pl
        lda sqhi,y
        sta ph
        jmp @diff
@hi:    lda sqlo+256,y
        sta pl
        lda sqhi+256,y
        sta ph
@diff:  lda ma
        sec
        sbc mb
        bcs :+
        eor #$FF
        adc #1                      ; carry is clear
:       tay
        lda pl
        sec
        sbc sqlo,y
        pha
        lda ph
        sbc sqhi,y
        tax
        pla
        rts

; f(n) = n * n / 4, n = 0..511, in the space of the packed sprite data
; (render64.c gfx_scratch, BSS):
; mul_init (main_c64.c) builds the tables there
        .import _gfx_scratch
        .export _mul_init
sqlo    = _gfx_scratch
sqhi    = _gfx_scratch + 512

; the battle state (battle64.c b64_battle g_battle) lives there too, after
; the tables: b64_init sets it up at the start of each battle, long after
; r64_init (render64.c checks the size)
        .export _g_battle
_g_battle = _gfx_scratch + 1024

; then the fighters' velocity per angle at FIGHTER_SPEED (weapons64.c
; wp_fvel_init fills it in b64_init): 64 x 16 bytes, vector_w .. incr_h
        .export _wp_fvel
_wp_fvel = _gfx_scratch + 1024 + 1536

; build the tables (s = n * n, 18 bits; s += 2n + 1)
_mul_init:
        lda #0
        sta s0
        sta s1
        sta s2
        sta d1
        lda #1
        sta d0
        ldy #0
:       jsr sq_value
        sta sqlo,y
        txa
        sta sqhi,y
        jsr sq_step
        iny
        bne :-
:       jsr sq_value
        sta sqlo+256,y
        txa
        sta sqhi+256,y
        jsr sq_step
        iny
        bne :-
        rts

sq_value:                           ; s >> 2 -> X:A
        lda s1
        sta tmp1
        lda s2
        sta tmp2
        lda s0
        lsr tmp2
        ror tmp1
        ror a
        lsr tmp2
        ror tmp1
        ror a
        ldx tmp1
        rts

sq_step:
        clc
        lda s0
        adc d0
        sta s0
        lda s1
        adc d1
        sta s1
        bcc :+
        inc s2
:       lda d0
        clc
        adc #2
        sta d0
        bcc :+
        inc d1
:       rts

; |A/X| into mula and mulb (squares)
abs_ab: cpx #$80
        bcc :+
        eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
:       sta mula
        sta mulb
        stx mula+1
        stx mulb+1
        rts

; ---------------------------------------------------------------------------
; ph_i16 ph_sine (ph_u8 angle, ph_i16 magnitude):
; (sinetab[angle & 63] * magnitude) >> 14, 32-bit product, floor shift
        .export _ph_sine
        .import _ph_sinetab, popa

; negate the 32-bit product if msign bit 7
sc_neg: bit msign
        bpl @out
        ldx #0
        ldy #4
        sec
:       lda #0
        sbc prod,x
        sta prod,x
        inx
        dey
        bne :-
@out:   rts

_ph_sine:
        sta mulb
        stx mulb+1
        jsr popa
; A = angle, mulb = magnitude (destroyed) -> A/X
sine_core:
        and #63
        asl a
        tay
        lda _ph_sinetab,y
        sta mula
        lda _ph_sinetab+1,y
        sta mula+1
        eor mulb+1
        sta msign                   ; bit 7: the product is negative
        lda mula+1                  ; |a|
        bpl :+
        lda #0
        sec
        sbc mula
        sta mula
        lda #0
        sbc mula+1
        sta mula+1
:       lda mulb+1                  ; |b|
        bpl :+
        lda #0
        sec
        sbc mulb
        sta mulb
        lda #0
        sbc mulb+1
        sta mulb+1
:       lda mulb                    ; |b| = 32 m, m < 256 (velocity units):
        and #$1F                    ; (a * 32 m) >> 14 = (a * m) >> 9,
        bne @full                   ; two byte multiplies instead of four
        lda mulb+1
        cmp #$20
        bcs @full
        lda mulb
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        sta tmp4
        lda mulb+1
        asl a
        asl a
        asl a
        ora tmp4
        sta mulb
        lda #0
        sta mulb+1
        jsr umul16
        jsr sc_neg
        lda prod+3                  ; bits 9..24
        lsr a
        lda prod+2
        ror a
        tax
        lda prod+1
        ror a
        rts
@full:  jsr umul16
        bit msign
        bpl @shift
        ldx #0                      ; negate the 32-bit product
        ldy #4
        sec
:       lda #0
        sbc prod,x
        sta prod,x
        inx
        dey
        bne :-
@shift: asl prod+1                  ; bits 14..29: (prod << 2) >> 16
        rol prod+2
        rol prod+3
        asl prod+1
        rol prod+2
        rol prod+3
        lda prod+2
        ldx prod+3
        rts

; ---------------------------------------------------------------------------
; ph_u32 ph_velocity_squared (ph_i16 dx, ph_i16 dy): dx * dx + dy * dy
        .export _ph_velocity_squared
        .importzp sreg

_ph_velocity_squared:
        jsr abs16                   ; dy
        jsr usq16
        ldx #3
:       lda prod,x
        sta sqa,x
        dex
        bpl :-
        jsr popax                   ; dx
        jsr abs16
        jsr usq16
        clc
        lda prod
        adc sqa
        pha
        lda prod+1
        adc sqa+1
        pha
        lda prod+2
        adc sqa+2
        sta sreg
        lda prod+3
        adc sqa+3
        sta sreg+1
        pla
        tax
        pla
        rts

; |A/X| -> A/X
abs16:  cpx #$80
        bcc :+
        eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
:       rts

; prod = (X:A)^2, unsigned: h^2 << 16 + 2hl << 8 + l^2, the squares
; straight from the tables (f(2n) = n * n)
usq16:  sta sq_l
        stx sq_h
        asl a                       ; l^2
        tay
        bcs :+
        lda sqlo,y
        sta prod
        lda sqhi,y
        sta prod+1
        jmp @h
:       lda sqlo+256,y
        sta prod
        lda sqhi+256,y
        sta prod+1
@h:     lda #0
        sta prod+2
        sta prod+3
        lda sq_h                    ; h^2
        beq @done
        asl a
        tay
        bcs :+
        lda sqlo,y
        sta prod+2
        lda sqhi,y
        sta prod+3
        jmp @hl
:       lda sqlo+256,y
        sta prod+2
        lda sqhi+256,y
        sta prod+3
@hl:    lda sq_l                    ; + 2hl << 8
        ldx sq_h
        jsr mul8
        asl a
        sta tmp4
        txa
        rol a
        tax
        lda #0
        rol a
        sta sq_c
        lda tmp4
        clc
        adc prod+1
        sta prod+1
        txa
        adc prod+2
        sta prod+2
        lda sq_c
        adc prod+3
        sta prod+3
@done:  rts

; ---------------------------------------------------------------------------
; ph_u16 ph_square_root (ph_u32 value): floor (sqrt (value)), bit by bit
        .export _ph_square_root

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
        lda sr0
        ldx sr1
        rts

; ---------------------------------------------------------------------------
; ph_velocity helpers (physics64.c; same results as the C reference)
        .export _ph_velocity_set_components, _ph_velocity_delta
        .export _ph_velocity_set_angle, _ph_velocity_travel_angle
        .export _ph_velocity_get_next

V_TRAVEL  = 0                       ; ph_velocity offsets
V_VEC_W   = 1
V_FRACT_W = 5
V_ERR_W   = 9
V_INCR_W  = 13
V_SIZE    = 17                      ; (_h fields: _w + 2)
STALE     = $FF                     ; PH_ANGLE_STALE

        .bss
cdx:    .res 2
cdy:    .res 2
mag:    .res 2
ang:    .res 1
sc_off: .res 1

        .code
; component d (A/X) -> vector, fract, incr; Y = 0 (w) or 2 (h); v = ptr1
;   d >= 0: vector = d >> 5, fract = d & 31, incr = $0001
;   d < 0:  vector = -(-d >> 5), fract = -d & 31, incr = (fract * 2) << 8 | $FF
setcomp:
        sty sc_off
        cpx #$80
        bcc @pos
        eor #$FF                    ; d = -d
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
        jsr sc_split                ; tmp1/2 = d >> 5, tmp3 = d & 31
        lda #0                      ; vector = -(d >> 5)
        sec
        sbc tmp1
        sta tmp1
        lda #0
        sbc tmp2
        sta tmp2
        jsr sc_vecfr
        lda #$FF                    ; incr lo
        sta (ptr1),y
        iny
        lda tmp3
        asl a
        sta (ptr1),y
        rts
@pos:   jsr sc_split
        jsr sc_vecfr
        lda #1
        sta (ptr1),y
        iny
        lda #0
        sta (ptr1),y
        rts

sc_split:
        stx tmp2
        sta tmp1
        and #31
        sta tmp3
        ldx #5
:       lsr tmp2
        ror tmp1
        dex
        bne :-
        rts

; store vector (tmp1/2) and fract (tmp3); Y = incr offset on return
sc_vecfr:
        lda sc_off
        clc
        adc #V_VEC_W
        tay
        lda tmp1
        sta (ptr1),y
        iny
        lda tmp2
        sta (ptr1),y
        lda sc_off
        clc
        adc #V_FRACT_W
        tay
        lda tmp3
        sta (ptr1),y
        iny
        lda #0
        sta (ptr1),y
        lda sc_off
        clc
        adc #V_INCR_W
        tay
        rts

; void ph_velocity_set_components (ph_velocity *v, ph_i16 dx, ph_i16 dy)
_ph_velocity_set_components:
        sta cdy
        stx cdy+1
        jsr popax
        sta cdx
        stx cdx+1
        jsr popax
        sta ptr1
        stx ptr1+1
; v = ptr1, components in cdx / cdy
setc_core:
        lda cdx
        ora cdx+1
        ora cdy
        ora cdy+1
        bne @set
        lda #0                      ; ARCTAN (0, 0): the zero velocity
        ldy #V_SIZE - 1
:       sta (ptr1),y
        dey
        bpl :-
        rts
@set:   lda cdx
        ldx cdx+1
        ldy #0
        jsr setcomp
        lda cdy
        ldx cdy+1
        ldy #2
        jsr setcomp
        ldy #V_TRAVEL
        lda #STALE
        sta (ptr1),y
        rts

; void ph_velocity_delta (ph_velocity *v, ph_i16 dx, ph_i16 dy)
_ph_velocity_delta:
        sta cdy
        stx cdy+1
        jsr popax
        sta cdx
        stx cdx+1
        jsr popax
        sta ptr1
        stx ptr1+1
; v = ptr1, cdx / cdy = the delta
vdelta_core:
        ldy #V_VEC_W
        jsr vcomp
        clc
        adc cdx
        sta cdx
        txa
        adc cdx+1
        sta cdx+1
        ldy #V_VEC_W + 2
        jsr vcomp
        clc
        adc cdy
        sta cdy
        txa
        adc cdy+1
        sta cdy+1
        jmp setc_core

; void ph_velocity_set_angle (ph_velocity *v, ph_i16 magnitude, ph_u8 angle)
_ph_velocity_set_angle:
        and #63
        sta ang
        jsr popax                   ; magnitude << 5 (velocity units)
        sta mag
        stx mag+1
        ldx #5
:       asl mag
        rol mag+1
        dex
        bne :-
        jsr popax
        sta ptr1
        stx ptr1+1
        ldy #V_TRAVEL
        lda ang
        sta (ptr1),y
        lda mag                     ; dx = cosine (angle, magnitude)
        sta mulb
        lda mag+1
        sta mulb+1
        lda ang
        clc
        adc #16
        jsr sine_core
        sta cdx
        stx cdx+1
        lda mag                     ; dy = sine (angle, magnitude)
        sta mulb
        lda mag+1
        sta mulb+1
        lda ang
        jsr sine_core
        ldy #2
        jsr setcomp
        lda cdx
        ldx cdx+1
        ldy #0
        jsr setcomp
        lda #0                      ; error_w = error_h = 0
        ldy #V_ERR_W
        sta (ptr1),y
        iny
        sta (ptr1),y
        iny
        sta (ptr1),y
        iny
        sta (ptr1),y
        rts

; ph_u8 ph_velocity_travel_angle (ph_velocity *v): lazy ARCTAN
_ph_velocity_travel_angle:
        sta ptr1
        stx ptr1+1
        ldy #V_TRAVEL
        lda (ptr1),y
        cmp #STALE
        bne @done
        ldy #V_VEC_W
        jsr vcomp
        sta alo
        stx sgnx
        ldy #V_VEC_W + 2
        jsr vcomp
        sta blo
        stx sgny
        jsr atan_core
        ldy #V_TRAVEL
        sta (ptr1),y
@done:  ldx #0
        rts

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
        sty sc_off
        tya
        clc
        adc #V_ERR_W
        tay
        lda (ptr1),y
        sta tmp1
        lda sc_off
        clc
        adc #V_FRACT_W
        tay
        lda (ptr1),y
        clc
        adc tmp1
        sta tmp1
        lda sc_off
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
        lda sc_off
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
@store: lda sc_off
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

; ---------------------------------------------------------------------------
; ph_u8 __fastcall__ b64_aim (const b64_element *t, ph_u8 k): ARCTAN of the
; last b64_dist delta led by k frames of t's velocity:
;   dx = b64_ddx + (vx >> 5) * k, dy = b64_ddy + (vy >> 5) * k  (16 bits)
; with (vx, vy) = ph_velocity_get_current (&t->vel).  Same as the C
; reference in ai64.c.
        .export _b64_aim

E_VEL   = 25                        ; b64_element.vel
        .bss
aim_k:  .res 1
aim_t:  .res 2

        .code
_b64_aim:
        sta aim_k
        jsr popax
        clc
        adc #E_VEL
        sta ptr1
        txa
        adc #0
        sta ptr1+1
        ldy #V_VEC_W
        jsr vcomp
        jsr lead
        clc
        adc _b64_ddx
        sta alo
        txa
        adc _b64_ddx+1
        sta sgnx
        ldy #V_VEC_W + 2
        jsr vcomp
        jsr lead
        clc
        adc _b64_ddy
        sta blo
        txa
        adc _b64_ddy+1
        sta sgny
        jsr atan_core
        ldx #0
        rts

; A/X = v -> A/X = (v >> 5) * aim_k, low 16 bits
lead:   stx aim_t+1
        ldy #5
:       cpx #$80                    ; arithmetic shift right
        ror aim_t+1
        ror a
        ldx aim_t+1
        dey
        bne :-
        sta aim_t
        ldx aim_k                   ; lo * k
        jsr mul8
        sta prod
        stx prod+1
        lda aim_t+1                 ; + (hi * k) << 8
        ldx aim_k
        jsr mul8
        clc
        adc prod+1
        tax
        lda prod
        rts

; ---------------------------------------------------------------------------
; ph_i16 b64_sdiv32 (ph_i32 n, ph_u16 d): (ph_i16) (n / d), C division
; (truncation toward zero), d > 0
        .export _b64_sdiv32
        .import popeax

        .bss
dvq:    .res 4                      ; |n| -> quotient
dvr:    .res 2                      ; remainder
dvd:    .res 2
dvs:    .res 1                      ; sign of n

        .code
_b64_sdiv32:
        sta dvd
        stx dvd+1
        jsr popeax
        sta dvq
        stx dvq+1
        lda sreg
        sta dvq+2
        lda sreg+1
        sta dvq+3
        sta dvs
        bpl :+
        ldx #0                      ; |n|
        ldy #4
        sec
@neg:   lda #0
        sbc dvq,x
        sta dvq,x
        inx
        dey
        bne @neg
:       lda #0
        sta dvr
        sta dvr+1
        ldx #32
@bit:   asl dvq
        rol dvq+1
        rol dvq+2
        rol dvq+3
        rol dvr
        rol dvr+1
        bcs @sub                    ; remainder past 16 bits: >= d
        lda dvr
        cmp dvd
        lda dvr+1
        sbc dvd+1
        bcc @next
@sub:   lda dvr
        sec
        sbc dvd
        sta dvr
        lda dvr+1
        sbc dvd+1
        sta dvr+1
        inc dvq
@next:  dex
        bne @bit
        lda dvq
        ldx dvq+1
        bit dvs
        bpl :+
        eor #$FF                    ; negate the low 16 bits
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
:       rts

; ---------------------------------------------------------------------------
; ph_i32 ph_mul16s (ph_i16 a, ph_i16 b): signed 16 x 16 -> 32
        .export _ph_mul16s

_ph_mul16s:
        sta mulb
        stx mulb+1
        jsr popax
        sta mula
        stx mula+1
; mula * mulb, signed: prod (32 bits), A/X = its low 16 bits
smul16:
        lda mula+1
        eor mulb+1
        sta msign
        lda mula+1                  ; |a|
        bpl :+
        lda #0
        sec
        sbc mula
        sta mula
        lda #0
        sbc mula+1
        sta mula+1
:       lda mulb+1                  ; |b|
        bpl :+
        lda #0
        sec
        sbc mulb
        sta mulb
        lda #0
        sbc mulb+1
        sta mulb+1
:       jsr umul16
        bit msign
        bpl :+
        ldx #0
        ldy #4
        sec
@neg:   lda #0
        sbc prod,x
        sta prod,x
        inx
        dey
        bne @neg
:       lda prod+2
        sta sreg
        lda prod+3
        sta sreg+1
        lda prod
        ldx prod+1
        rts

; ---------------------------------------------------------------------------
; void b64_place (b64_element *e, ph_i16 x, ph_i16 y): x & $0FFF, y wrapped
; once into 0..3199, px / py = x / y >> 4.  Same as battle64.c.
; void b64_push_apart (b64_element *e): one ph_velocity_get_next step of
; e's velocity, placed (collide: so the two don't stick)
        .export _b64_place, _b64_push_apart

E_PX    = 13
WORLD_H = 3200

_b64_place:
        sta tmp1                    ; y
        stx tmp2
        jsr popax                   ; x
        sta tmp3
        txa
        and #$0F
        sta tmp4
        jsr popax
        sta ptr1
        stx ptr1+1
; e = ptr1, x = tmp3 / tmp4 (masked), y = tmp1 / tmp2
place_core:
        lda tmp2
        bpl @ypos
        lda tmp1                    ; y < 0: += 3200
        clc
        adc #<WORLD_H
        sta tmp1
        lda tmp2
        adc #>WORLD_H
        sta tmp2
        jmp @ydone
@ypos:  lda tmp1                    ; y >= 3200: -= 3200
        cmp #<WORLD_H
        lda tmp2
        sbc #>WORLD_H
        bcc @ydone
        lda tmp1
        sbc #<WORLD_H
        sta tmp1
        lda tmp2
        sbc #>WORLD_H
        sta tmp2
@ydone: ldy #E_X
        lda tmp3
        sta (ptr1),y
        iny
        lda tmp4
        sta (ptr1),y
        iny
        lda tmp1
        sta (ptr1),y
        iny
        lda tmp2
        sta (ptr1),y
        ldy #E_PX                   ; px = x >> 4
        lda tmp3
        lsr a
        lsr a
        lsr a
        lsr a
        sta tmp3
        lda tmp4
        asl a
        asl a
        asl a
        asl a
        ora tmp3
        sta (ptr1),y
        iny                         ; py = y >> 4 (low 8 bits)
        lda tmp1
        lsr a
        lsr a
        lsr a
        lsr a
        sta tmp1
        lda tmp2
        asl a
        asl a
        asl a
        asl a
        ora tmp1
        sta (ptr1),y
        rts

_b64_push_apart:
        sta ptr4
        stx ptr4+1
        clc
        adc #E_VEL
        sta ptr1
        txa
        adc #0
        sta ptr1+1
        ldy #0
        jsr gncomp
        sta cdx
        stx cdx+1
        ldy #2
        jsr gncomp
        sta cdy
        stx cdy+1
        lda ptr4
        sta ptr1
        lda ptr4+1
        sta ptr1+1
        ldy #E_X
        lda (ptr1),y
        clc
        adc cdx
        sta tmp3
        iny
        lda (ptr1),y
        adc cdx+1
        and #$0F
        sta tmp4
        iny
        lda (ptr1),y
        clc
        adc cdy
        sta tmp1
        iny
        lda (ptr1),y
        adc cdy+1
        sta tmp2
        jmp place_core

; ---------------------------------------------------------------------------
; void b64_track (b64_element *e, const b64_element *t): turn e->angle
; towards t by at most 4 (UQM TrackShip for homing weapons and fighters).
; Same as track() in weapons64.c.
        .export _b64_track

E_ANGLE = 7
        .bss
trk_e:  .res 2

        .code
_b64_track:
        sta ptr2                    ; t
        stx ptr2+1
        jsr popax
        sta ptr1                    ; e
        stx ptr1+1
        sta trk_e
        stx trk_e+1
        jsr dist_delta
        lda _b64_ddx
        sta alo
        lda _b64_ddx+1
        sta sgnx
        lda _b64_ddy
        sta blo
        lda _b64_ddy+1
        sta sgny
        jsr atan_core               ; A = want
        cmp #64                     ; FULL_CIRCLE: on top of it
        beq @done
        sta tmp1
        lda trk_e
        sta ptr1
        lda trk_e+1
        sta ptr1+1
        ldy #E_ANGLE
        lda tmp1                    ; delta = (want - angle) & 63
        sec
        sbc (ptr1),y
        and #63
        beq @done
        cmp #4
        bcc @want
        cmp #64 - 4 + 1
        bcs @want
        cmp #32
        lda (ptr1),y
        bcs @left
        adc #4                      ; carry clear
        and #63
        sta (ptr1),y
        rts
@left:  sbc #4                      ; carry set
        and #63
        sta (ptr1),y
        rts
@want:  lda tmp1
        sta (ptr1),y
@done:  rts

; ---------------------------------------------------------------------------
; void b64_gravity (void): UQM CalculateGravity on g_battle: every ship,
; asteroid and fighter within GRAVITY_THRESHOLD of the planet is pulled
; one velocity unit towards it.  Same as apply_gravity() in battle64.c.
        .export _b64_gravity
        .import _grav_px, _grav_py, _grav_list, _grav_n, _b64_grav_list
        .import el_lo, el_hi

B_PLANET    = 1437                  ; b64_battle.planet
SHIPS       = 1344                  ; b64_battle.ship[0], 30 bytes each
S_STATUS    = 8
E_SIDE      = 1
SS_AT_MAX   = $20
SS_IN_GRAVITY = $80

        .bss
gv_k:   .res 1
gv_p:   .res 2
gv_e:   .res 2
gv_ax2: .res 2

        .code
_b64_gravity:
        ldx _g_battle + B_PLANET
        lda el_lo,x
        sta gv_p
        sta ptr1
        lda el_hi,x
        sta gv_p+1
        sta ptr1+1
        ldy #E_PX
        lda (ptr1),y
        sta _grav_px
        iny
        lda (ptr1),y
        sta _grav_py
        jsr _b64_grav_list
        lda #0
        sta gv_k
@loop:  ldx gv_k
        cpx _grav_n
        bcc :+
        rts
:       inc gv_k
        ldy _grav_list,x
        lda el_lo,y
        sta gv_e
        sta ptr1
        lda el_hi,y
        sta gv_e+1
        sta ptr1+1
        lda gv_p
        sta ptr2
        lda gv_p+1
        sta ptr2+1
        jsr dist_delta              ; b64_ddx / ddy = planet - e
        lda _b64_ddx                ; adx = |dx| >> 2, <= 255
        ldx _b64_ddx+1
        jsr gv_abs4
        bcs @loop
        jsr gv_sq                   ; ax2 = adx * adx
        sta gv_ax2
        sty gv_ax2+1
        lda _b64_ddy
        ldx _b64_ddy+1
        jsr gv_abs4
        bcs @loop
        jsr gv_sq                   ; ay2
        sty tmp2
        sta tmp1
        lda #<65025                 ; ax2 > 65025 - ay2: too far
        sec
        sbc tmp1
        sta tmp1
        lda #>65025
        sbc tmp2
        cmp gv_ax2+1
        bne :+
        lda tmp1
        cmp gv_ax2
:       bcc @loop
        lda _b64_ddx                ; angle = ARCTAN (dx, dy) & 63
        sta alo
        lda _b64_ddx+1
        sta sgnx
        lda _b64_ddy
        sta blo
        lda _b64_ddy+1
        sta sgny
        jsr atan_core
        and #63
        pha
        clc                         ; cdx = sinetab[angle + 16] >> 9
        adc #16
        and #63
        asl a
        tay
        lda _ph_sinetab+1,y
        jsr gv_sh9
        sta cdx
        stx cdx+1
        pla                         ; cdy = sinetab[angle] >> 9
        asl a
        tay
        lda _ph_sinetab+1,y
        jsr gv_sh9
        sta cdy
        stx cdy+1
        lda gv_e                    ; ph_velocity_delta (&e->vel, ...)
        clc
        adc #E_VEL
        sta ptr1
        lda gv_e+1
        adc #0
        sta ptr1+1
        jsr vdelta_core
        lda gv_e
        sta ptr1
        lda gv_e+1
        sta ptr1+1
        ldy #0                      ; a ship: in gravity, not at max
        lda (ptr1),y
        cmp #1                      ; EL_SHIP
        bne @next
        ldy #E_SIDE
        lda (ptr1),y
        tax
        lda gv_soff,x
        tax
        lda _g_battle + SHIPS + S_STATUS,x
        and #<~SS_AT_MAX
        ora #SS_IN_GRAVITY
        sta _g_battle + SHIPS + S_STATUS,x
@next:  jmp @loop

; A/X = d -> A = |d| >> 2, carry set if that is over 255
gv_abs4:
        cpx #$80
        bcc :+
        eor #$FF                    ; negate
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
:       cpx #4                      ; |d| >= 1024
        bcs @out
        stx tmp1
        lsr tmp1
        ror a
        lsr tmp1
        ror a
        clc
@out:   rts

; A = high byte of t -> A/X = t >> 9 (arithmetic)
gv_sh9: ldx #0
        cmp #$80
        ror a
        bpl :+
        dex
:       rts

; A = n -> A (lo) / Y (hi) = n * n = f (2n), the quarter-square tables
gv_sq:  asl a
        tax
        bcs @h
        lda sqhi,x
        tay
        lda sqlo,x
        rts
@h:     lda sqhi+256,x
        tay
        lda sqlo+256,x
        rts

        .rodata
gv_soff: .byte 0, 30

; ---------------------------------------------------------------------------
; ph_u8 __fastcall__ b64_thrust (b64_ship *s): UQM inertial_thrust for the
; ship's element; returns the new SS_AT_MAX / SS_BEYOND_MAX bits.  Same as
; inertial_thrust() in battle64.c.
        .export _b64_thrust
        .import pushax

S_ELEM_T    = 3                     ; b64_ship (render64.c checks)
S_FACING_T  = 7
S_STATUS_T  = 8
D_MAXT      = 7                     ; b64_ship_desc (battle64.c checks)
D_INC       = 8
TS_AT_MAX   = $20
TS_BEYOND   = $40
TS_GRAV     = $80
VEL_SIZE    = 17

        .bss
th_v:   .res 2
th_face: .res 1
th_cur: .res 1
th_st:  .res 1
th_maxt: .res 1
th_inc: .res 2                      ; thrust increment, velocity units
th_trav: .res 1
th_cdx: .res 2
th_cdy: .res 2
th_dx:  .res 2
th_dy:  .res 2
th_now: .res 4                      ; current speed squared
th_des: .res 4                      ; desired
th_max: .res 4                      ; max
th_nv:  .res VEL_SIZE

        .code
_b64_thrust:
        sta ptr1
        stx ptr1+1
        ldy #S_FACING_T
        lda (ptr1),y
        sta th_face
        asl a
        asl a
        sta th_cur
        ldy #S_STATUS_T
        lda (ptr1),y
        sta th_st
        ldy #S_ELEM_T
        lda (ptr1),y
        tax
        lda el_lo,x
        clc
        adc #E_VEL
        sta th_v
        lda el_hi,x
        adc #0
        sta th_v+1
        ldy #0                      ; d
        lda (ptr1),y
        sta ptr2
        iny
        lda (ptr1),y
        sta ptr2+1
        ldy #D_MAXT
        lda (ptr2),y
        sta th_maxt
        ldy #D_INC
        lda (ptr2),y
        sta th_inc
        lda th_v
        ldx th_v+1
        jsr _ph_velocity_travel_angle
        sta th_trav
        lda th_inc
        cmp th_maxt
        bne @inert
        jsr th_setvec               ; inertialess (Arilou)
        lda #TS_AT_MAX
        ldx #0
        rts
@inert: lda th_trav                 ; already at max along the facing
        cmp th_cur
        bne @go
        lda th_st
        bmi @go
        and #TS_AT_MAX | TS_BEYOND
        beq @go
        ldx #0
        rts
@go:    lda th_inc                  ; inc << 5
        lsr a
        lsr a
        lsr a
        sta th_inc+1
        lda th_inc
        asl a
        asl a
        asl a
        asl a
        asl a
        sta th_inc
        jsr th_vptr
        ldy #V_VEC_W                ; current = |v|^2
        jsr vcomp
        sta th_cdx
        stx th_cdx+1
        ldy #V_VEC_W + 2
        jsr vcomp
        sta th_cdy
        stx th_cdy+1
        lda th_cdx
        ldx th_cdx+1
        ldy th_cdy
        sty sqa                     ; (sq2: dy in sqa / sqa+1)
        ldy th_cdy+1
        sty sqa+1
        jsr sq2
        ldx #3
:       lda prod,x
        sta th_now,x
        dex
        bpl :-
        jsr th_incb                 ; dx = cdx + cos (cur, inc)
        lda th_cur
        clc
        adc #16
        jsr sine_core
        clc
        adc th_cdx
        sta th_dx
        txa
        adc th_cdx+1
        sta th_dx+1
        jsr th_incb                 ; dy = cdy + sin (cur, inc)
        lda th_cur
        jsr sine_core
        clc
        adc th_cdy
        sta th_dy
        sta sqa
        txa
        adc th_cdy+1
        sta th_dy+1
        sta sqa+1
        lda th_dx
        ldx th_dx+1
        jsr sq2                     ; desired
        ldx #3
:       lda prod,x
        sta th_des,x
        dex
        bpl :-
        lda th_maxt                 ; max = (maxt << 5)^2
        lsr a
        lsr a
        lsr a
        tax
        lda th_maxt
        asl a
        asl a
        asl a
        asl a
        asl a
        jsr usq16
        ldx #3
:       lda prod,x
        sta th_max,x
        dex
        bpl :-
        ; desired <= max: take it
        ldx #th_max - th_now
        ldy #th_des - th_now
        jsr cmp32                   ; carry: max >= desired
        bcc :+
        jsr th_setc
        lda #0
        tax
        rts
:       bit th_st                   ; in gravity and <= MAX_ALLOWED^2
        bpl @nograv
        lda #0                      ; (2304^2 = $00510000)
        cmp th_des+3
        bne :+
        lda #$51
        cmp th_des+2
        bne :+
        lda #0
        cmp th_des+1
        bne :+
        cmp th_des
:       bcs @beyond                 ; $510000 >= desired
@nograv:
        ldx #th_des - th_now        ; desired < current
        ldy #0
        jsr cmp32                   ; carry clear: desired < current
        bcs @notslow
@beyond:
        jsr th_setc
        lda #TS_AT_MAX | TS_BEYOND
        ldx #0
        rts
@notslow:
        lda th_trav
        cmp th_cur
        bne @bend
        ldx #th_max - th_now        ; current <= max: set the vector
        ldy #0
        jsr cmp32
        bcc :+
        jsr th_setvec
:       lda #TS_AT_MAX
        ldx #0
        rts
@bend:  ldy #VEL_SIZE - 1           ; nv = *v
        jsr th_vptr
:       lda (ptr1),y
        sta th_nv,y
        dey
        bpl :-
        lsr th_inc+1                ; inc / 2 for the facing
        ror th_inc
        jsr th_incb
        lda th_cur
        clc
        adc #16
        jsr sine_core
        sta th_dx
        stx th_dx+1
        jsr th_incb
        lda th_cur
        jsr sine_core
        sta th_dy
        stx th_dy+1
        asl th_inc                  ; full inc for the travel angle
        rol th_inc+1
        jsr th_incb
        lda th_trav
        clc
        adc #16
        jsr sine_core
        sta tmp1
        lda th_dx                   ; cdx = cos (cur, inc/2) - cos (trav, inc)
        sec
        sbc tmp1
        sta cdx
        txa
        eor #$FF                    ; (th_dx+1 - X - borrow)
        sta tmp1
        lda th_dx+1
        adc tmp1                    ; + ~X + carry = - X - borrow
        sta cdx+1
        jsr th_incb
        lda th_trav
        jsr sine_core
        sta tmp1
        lda th_dy
        sec
        sbc tmp1
        sta cdy
        txa
        eor #$FF
        sta tmp1
        lda th_dy+1
        adc tmp1
        sta cdy+1
        lda #<th_nv
        sta ptr1
        lda #>th_nv
        sta ptr1+1
        jsr vdelta_core
        lda #<th_nv
        sta ptr1
        lda #>th_nv
        sta ptr1+1
        ldy #V_VEC_W                ; desired = |nv|^2
        jsr vcomp
        sta th_dx
        stx th_dx+1
        ldy #V_VEC_W + 2
        jsr vcomp
        sta sqa
        stx sqa+1
        lda th_dx
        ldx th_dx+1
        jsr sq2
        ldx #3
:       lda prod,x
        sta th_des,x
        dex
        bpl :-
        ldx #th_max - th_now        ; desired > max ?
        ldy #th_des - th_now
        jsr cmp32
        bcs @take                   ; max >= desired
        ldx #th_des - th_now        ; desired < current: still take it
        ldy #0
        jsr cmp32
        bcs :+
        jsr th_copy
:       lda #TS_AT_MAX | TS_BEYOND
        ldx #0
        rts
@take:  jsr th_copy
        lda #0
        tax
        rts

; *v = nv
th_copy:
        jsr th_vptr
        ldy #VEL_SIZE - 1
:       lda th_nv,y
        sta (ptr1),y
        dey
        bpl :-
        rts

th_vptr:
        lda th_v
        sta ptr1
        lda th_v+1
        sta ptr1+1
        rts

th_incb:
        lda th_inc
        sta mulb
        lda th_inc+1
        sta mulb+1
        rts

; ph_velocity_set_components (v, th_dx, th_dy)
th_setc:
        jsr th_vptr
        lda th_dx
        sta cdx
        lda th_dx+1
        sta cdx+1
        lda th_dy
        sta cdy
        lda th_dy+1
        sta cdy+1
        jmp setc_core

; ph_velocity_set_vector (v, maxt, facing)
th_setvec:
        lda th_v
        ldx th_v+1
        jsr pushax
        lda th_maxt
        ldx #0
        jsr pushax
        lda th_face
        and #15
        asl a
        asl a
        jmp _ph_velocity_set_angle

; prod = |A/X|^2 + |sqa|^2 (sqa / sqa+1 = the other component)
sq2:    pha
        txa
        pha
        lda sqa
        ldx sqa+1
        jsr abs16
        jsr usq16
        ldx #3
:       lda prod,x
        sta sqa,x
        dex
        bpl :-
        pla
        tax
        pla
        jsr abs16
        jsr usq16
        clc
        ldx #0
        ldy #4
:       lda prod,x
        adc sqa,x
        sta prod,x
        inx
        dey
        bne :-
        rts

; compare th_now+X with th_now+Y (unsigned 32): carry set if [X] >= [Y]
cmp32:  stx tmp1
        sty tmp2
        lda tmp1
        clc
        adc #3
        tax
        lda tmp2
        clc
        adc #3
        tay
        lda #4
        sta tmp3
:       lda th_now,x
        cmp th_now,y
        bne @out
        dex
        dey
        dec tmp3
        bne :-
        sec
@out:   rts

; ---------------------------------------------------------------------------
; void __fastcall__ b64_ship_pre (ph_u8 input): UQM ship_preprocess for
; ship b64_sp_side: status from the input, energy regeneration, turning,
; thrust (b64_thrust), the element's angle.  Same as ship_preprocess() in
; battle64.c.
        .export _b64_ship_pre, _b64_sp_side

S_ENERGY_P  = 6
S_ECNT      = 10
S_TURNW     = 13
S_THRUSTW   = 14
D_MAXEN     = 4
D_REGEN     = 5
D_EWAIT     = 6
D_TURNW     = 9
D_THRUSTW   = 10

        .bss
_b64_sp_side: .res 1
sp_s:   .res 2
sp_d:   .res 2

        .code
_b64_ship_pre:
        and #$1F                    ; LEFT RIGHT THRUST WEAPON SPECIAL
        sta tmp1
        ldx _b64_sp_side
        lda gv_soff,x               ; 0 / 30
        clc
        adc #<(_g_battle + 1344)
        sta sp_s
        sta ptr1
        lda #>(_g_battle + 1344)
        adc #0
        sta sp_s+1
        sta ptr1+1
        ldy #0
        lda (ptr1),y
        sta sp_d
        sta ptr2
        iny
        lda (ptr1),y
        sta sp_d+1
        sta ptr2+1
        ldy #S_STATUS_T
        lda (ptr1),y
        and #$E0
        ora tmp1
        sta (ptr1),y
        ; energy
        ldy #S_ECNT
        lda (ptr1),y
        beq :+
        sec
        sbc #1
        sta (ptr1),y
        jmp @turn
:       ldy #D_MAXEN
        lda (ptr2),y
        sta tmp2                    ; max
        ldy #S_ENERGY_P
        lda (ptr1),y
        cmp tmp2
        bcs @turn                   ; full
        sta tmp3
        ldy #D_REGEN                ; en = energy + regen (signed)
        lda (ptr2),y
        ldx #0
        cmp #$80
        bcc :+
        dex
:       clc
        adc tmp3
        sta tmp3
        txa
        adc #0
        bmi @zero                   ; < 0
        bne @max                    ; >= 256
        lda tmp3
        cmp tmp2
        bcc @set
@max:   lda tmp2
        jmp @set
@zero:  lda #0
@set:   ldy #S_ENERGY_P
        sta (ptr1),y
        ldy #D_EWAIT
        lda (ptr2),y
        ldy #S_ECNT
        sta (ptr1),y
@turn:  ldy #S_TURNW
        lda (ptr1),y
        beq :+
        sec
        sbc #1
        sta (ptr1),y
        jmp @thrust
:       lda tmp1
        and #$03
        beq @thrust
        ldy #S_FACING_T
        lsr a                       ; carry: LEFT (before RIGHT)
        lda (ptr1),y
        bcc :+
        sbc #1                      ; carry set
        jmp @face
:       adc #1                      ; carry clear
@face:  and #15
        sta (ptr1),y
        ldy #D_TURNW
        lda (ptr2),y
        ldy #S_TURNW
        sta (ptr1),y
@thrust:
        ldy #S_THRUSTW
        lda (ptr1),y
        beq :+
        sec
        sbc #1
        sta (ptr1),y
        jmp @angle
:       lda tmp1
        and #$04
        beq @angle
        lda sp_s
        ldx sp_s+1
        jsr _b64_thrust
        sta tmp1
        jsr sp_ptrs
        ldy #S_STATUS_T
        lda (ptr1),y
        and #$1F
        ora tmp1
        sta (ptr1),y
        ldy #D_THRUSTW
        lda (ptr2),y
        ldy #S_THRUSTW
        sta (ptr1),y
@angle: jsr sp_ptrs
        ldy #S_ELEM_T               ; e->angle = facing << 2
        lda (ptr1),y
        tax
        ldy #S_FACING_T
        lda (ptr1),y
        asl a
        asl a
        pha
        lda el_lo,x
        sta ptr2
        lda el_hi,x
        sta ptr2+1
        pla
        ldy #E_ANGLE
        sta (ptr2),y
        rts

sp_ptrs:
        lda sp_s
        sta ptr1
        lda sp_s+1
        sta ptr1+1
        lda sp_d
        sta ptr2
        lda sp_d+1
        sta ptr2+1
        rts

; ---------------------------------------------------------------------------
; void __fastcall__ weapons64_preprocess (b64_battle *b): per weapon or
; fighter of g_battle (b64_wp_list): weapons with a behaviour go to
; wp_weapon (C); fighters fly home or at the enemy (track, set the
; velocity), dock (wp_dock) or laser it (wp_fire).  Same as the C reference
; in weapons64.c.
        .export _weapons64_preprocess
        .import _b64_wp_list, _b64_wp_idx, _b64_wp_n
        .import _wp_e, _wp_t, _wp_weapon, _wp_dock, _wp_fire

W_FLAGS     = 2
W_AUX       = 12
W_LIFE      = 15
S_ACTIVE_W  = 4
S_HYPER_W   = 18
S_BOOM_W    = 19

        .bss
wk:     .res 1

        .code
; wp_race: the tick hook of wp_e's race (race64.c race_tick; the C is
; the host's), straight to the hook: the two C calls cost ~150 cycles per
; race element and frame
        .import _g_race_ops, jmpvec
O_TICK = 12                         ; b64_race_ops.tick (race64.h)

        .export _wp_race
_wp_race:
        lda _wp_e
        sta ptr1
        lda _wp_e+1
        sta ptr1+1
        ldy #1                      ; side
        lda (ptr1),y
        asl a
        tax
        lda _g_race_ops,x
        sta ptr1
        lda _g_race_ops+1,x
        sta ptr1+1
        ora ptr1
        beq @no
        ldy #O_TICK+1
        lda (ptr1),y
        beq @no                     ; NULL (the slots are not in page 0)
        sta jmpvec+2
        dey
        lda (ptr1),y
        sta jmpvec+1
        lda _wp_e
        ldx _wp_e+1
        jmp jmpvec
@no:    rts

_weapons64_preprocess:
        jsr _b64_wp_list
        lda #0
        sta wk
wp_loop:
        ldx wk
        cpx _b64_wp_n
        bcc :+
        rts
:       inc wk
        ldy _b64_wp_idx,x
        lda el_lo,y
        sta _wp_e
        sta ptr1
        lda el_hi,y
        sta _wp_e+1
        sta ptr1+1
        ldy #0
        lda (ptr1),y
        cmp #4                      ; EL_WEAPON
        bne @notw
        ldy #W_FLAGS                ; race code element (EF_RACE)
        lda (ptr1),y
        and #$20
        beq @nrace
        jsr _wp_race
        lda _wp_e                   ; still a weapon?
        sta ptr1
        lda _wp_e+1
        sta ptr1+1
        ldy #0
        lda (ptr1),y
        cmp #4
        bne wp_loop
@nrace: ldy #W_FLAGS                ; ACCEL | FADE | HOMING
        lda (ptr1),y
        and #$1A
        beq wp_loop
        jsr _wp_weapon
        jmp wp_loop
@notw:  cmp #5                      ; EL_FIGHTER
        bne wp_loop
        ldy #W_LIFE + 1             ; life < ONE_WAY_FLIGHT: head home
        lda (ptr1),y
        bne :+
        dey
        lda (ptr1),y
        cmp #125
        bcs :+
        ldy #W_FLAGS
        lda (ptr1),y
        ora #4                      ; EF_RETURN
        sta (ptr1),y
:       ldy #E_SIDE
        lda (ptr1),y
        tax
        ldy #W_FLAGS
        lda (ptr1),y
        and #4
        beq @enemy
        lda gv_soff,x               ; mother ship, unless exploding
        tax
        lda _g_battle + SHIPS + S_ACTIVE_W,x
        beq @lp2
        lda _g_battle + SHIPS + S_BOOM_W,x
        bne @lp2
        beq @tgt
@lp2: jmp wp_loop
@enemy: txa                         ; enemy ship in play
        eor #1
        tax
        lda gv_soff,x
        tax
        lda _g_battle + SHIPS + S_ACTIVE_W,x
        beq @lp2
        lda _g_battle + SHIPS + S_BOOM_W,x
        bne @lp2
        lda _g_battle + SHIPS + S_HYPER_W,x
        beq @tgt
        jmp wp_loop
@tgt:   ldy _g_battle + SHIPS + S_ELEM_T,x
        lda el_lo,y
        sta _wp_t
        lda el_hi,y
        sta _wp_t+1
        lda _wp_e                   ; b64_track (e, t)
        ldx _wp_e+1
        jsr pushax
        lda _wp_t
        ldx _wp_t+1
        jsr _b64_track
        jsr wp_eptr                 ; set_angle (&e->vel, 32, e->angle):
        ldy #E_ANGLE                ; from the table
        lda (ptr1),y
        and #63
        ldy #E_VEL                  ; travel_angle
        sta (ptr1),y
        tax
        lda fv_lo,x
        sta ptr2
        lda fv_hi,x
        sta ptr2+1
        lda ptr1                    ; ptr3 = &e->vel.vector_w
        clc
        adc #E_VEL + 1
        sta ptr3
        lda ptr1+1
        adc #0
        sta ptr3+1
        ldy #15
:       lda (ptr2),y
        sta (ptr3),y
        dey
        bpl :-
        ldy #W_AUX                  ; laser cooldown
        lda (ptr1),y
        beq :+
        sec
        sbc #1
        sta (ptr1),y
:       ldy #W_FLAGS
        lda (ptr1),y
        and #4
        beq @attack
        jsr wp_dist                 ; home: dock when close
        cpx #0
        bne @next
        cmp #24
        bcs @next
        jsr _wp_dock
        jmp wp_loop
@attack:
        ldy #W_AUX
        lda (ptr1),y
        bne @next
        jsr wp_dist
        cpx #0
        bne @next
        cmp #44                     ; FIGHTER_LASER_RANGE
        bcs @next
        jsr _wp_fire
@next:  jmp wp_loop

wp_eptr:
        lda _wp_e
        sta ptr1
        lda _wp_e+1
        sta ptr1+1
        rts

wp_dist:                            ; b64_dist (e, t): b64_track left
        jmp dist_est                ; their delta in b64_ddx / b64_ddy

        .rodata
fv_lo:
        .repeat 64, I
        .byte <(_wp_fvel + I * 16)
        .endrep
fv_hi:
        .repeat 64, I
        .byte >(_wp_fvel + I * 16)
        .endrep
        .code

; ---------------------------------------------------------------------------
; ph_u8 b64_ai_input (b64_battle *b, int side, b64_ai_rating rating): the
; computer player's B64_* input (planet, threat, aim, thrust, fire, then
; the race's ai hook).  Same as the C reference in ai64.c.
        .export _b64_ai_input
        .import _b64_threat, _b64_thr_x, _b64_thr_y
        .import _g_reach_d, _g_reach, _ai_reach, _ai_race
        .export _ai_side := ai_side, _ai_err := ai_err
        .export _ai_ds := ai_ds, _ai_thr := ai_thr, _ai_pd := ai_pd

SH          = _g_battle + SHIPS
A_ACTIVE    = 4
A_FACING    = 7
A_HYPER     = 18
A_BOOM      = 19
IN_LEFT     = 1
IN_RIGHT    = 2
IN_THRUST   = 4
IN_WEAPON   = 8
IN_SPECIAL  = $10

        .bss
ai_side: .res 1
ai_rate: .res 1
ai_in:  .res 1
ai_face: .res 1
ai_want: .res 1
ai_err: .res 1
ai_so:  .res 1                      ; own ship offset
ai_d:   .res 2
ai_me:  .res 2
ai_en:  .res 2
ai_pd:  .res 2                      ; planet distance
ai_ds:  .res 2                      ; enemy distance
ai_rch: .res 2
ai_thr: .res 2

        .code
_b64_ai_input:
        sta ai_rate
        jsr popax
        sta ai_side
        jsr popax                   ; (b: g_battle)
        lda #0
        sta ai_in
        lda #$FF
        sta ai_thr
        sta ai_thr+1
        ldx ai_side
        lda gv_soff,x
        sta ai_so
        tax
        lda SH + A_ACTIVE,x
        beq @zero
        lda SH + A_BOOM,x
        bne @zero
        lda SH + A_HYPER,x
        beq :+
@zero:  lda #0
        tax
        rts
:       lda SH,x
        sta ai_d
        lda SH+1,x
        sta ai_d+1
        ldy SH + S_ELEM_T,x
        lda el_lo,y
        sta ai_me
        lda el_hi,y
        sta ai_me+1
        lda SH + A_FACING,x
        asl a
        asl a
        sta ai_face
        ; --- planet avoidance
        jsr ai_pushme
        ldy _g_battle + B_PLANET
        lda el_lo,y
        ldx el_hi,y
        jsr _b64_dist
        sta ai_pd
        stx ai_pd+1
        cpx #0
        bne @noplan
        cmp #110                    ; PLANET_DANGER
        bcs @noplan
        lda _b64_ddx                ; away = ARCTAN (dx, dy) + HALF_CIRCLE
        sta alo
        lda _b64_ddx+1
        sta sgnx
        lda _b64_ddy
        sta blo
        lda _b64_ddy+1
        sta sgny
        jsr atan_core
        clc
        adc #32
        and #63
        sta ai_want
        jsr ai_turn
        sta ai_in
        lda ai_want                 ; heading in: burn
        sec
        sbc ai_face
        clc
        adc #8
        and #63
        cmp #16
        bcs :+
        lda ai_in
        ora #IN_THRUST
        sta ai_in
:       lda ai_pd
        cmp #50
        bcs @noplan
        lda ai_in
        ldx #0
        rts
@noplan:
        ; --- nearest enemy weapon
        jsr ai_meptr
        ldy #E_PX
        lda (ptr1),y
        sta _b64_thr_x
        iny
        lda (ptr1),y
        sta _b64_thr_y
        lda ai_side
        jsr _b64_threat
        cmp #$FF
        beq :+
        ldx #0
        stx ai_thr+1
        asl a
        rol ai_thr+1
        asl a
        rol ai_thr+1
        sta ai_thr
:       ; --- the enemy
        lda ai_side
        eor #1
        tax
        lda gv_soff,x
        tax
        lda SH + A_ACTIVE,x
        beq @retin
        lda SH + A_BOOM,x
        bne @retin
        lda SH + A_HYPER,x
        beq :+
@retin: lda ai_in
        ldx #0
        rts
:       ldy SH + S_ELEM_T,x
        lda el_lo,y
        sta ai_en
        lda el_hi,y
        sta ai_en+1
        jsr ai_pushme
        lda ai_en
        ldx ai_en+1
        jsr _b64_dist
        sta ai_ds
        stx ai_ds+1
        lda ai_side                 ; weapon reach (cached per ship type)
        asl a
        tay
        lda _g_reach_d,y
        cmp ai_d
        bne :+
        lda _g_reach_d+1,y
        cmp ai_d+1
        beq :++
:       lda ai_side
        jsr _ai_reach
        lda ai_side
        asl a
        tay
:       lda _g_reach,y
        sta ai_rch
        lda _g_reach+1,y
        sta ai_rch+1
        ; --- aim, leading by dist >> 5 frames (AWESOME only)
        lda ai_en
        ldx ai_en+1
        jsr pushax
        lda #0
        ldy ai_rate
        cpy #2
        bne @k
        lda ai_ds+1
        sta tmp1
        lda ai_ds
        ldx #5
:       lsr tmp1
        ror a
        dex
        bne :-
@k:     jsr _b64_aim
        cmp #64
        bne :+
        lda ai_face
:       sta ai_want
        lda ai_in
        and #IN_LEFT | IN_RIGHT
        bne :+
        jsr ai_turn
        ora ai_in
        sta ai_in
:       lda ai_want                 ; aim_err, 0..32
        sec
        sbc ai_face
        and #63
        cmp #33
        bcc :+
        eor #$FF
        adc #64                     ; carry set: 64 - err
:       sta ai_err
        ; --- thrust: close in when out of reach
        lda ai_pd+1
        bne :+
        lda ai_pd
        cmp #110
        bcc @fire
:       lda ai_err
        cmp #8
        bcs @fire
        lda ai_rch                  ; dist > reach
        cmp ai_ds
        lda ai_rch+1
        sbc ai_ds+1
        bcs @fire
        lda ai_in
        ora #IN_THRUST
        sta ai_in
        ; --- fire when the shot can connect
@fire:  lda ai_err                  ; err <= margin
        ldy ai_rate
        cmp ai_margin,y
        beq :+
        bcs @race
:       lda ai_rch+1                ; dist <= reach + reach / 4
        lsr a
        sta tmp2
        lda ai_rch
        ror a
        sta tmp1
        lsr tmp2
        ror tmp1
        lda tmp1
        clc
        adc ai_rch
        sta tmp1
        lda tmp2
        adc ai_rch+1
        sta tmp2
        lda tmp1
        cmp ai_ds
        lda tmp2
        sbc ai_ds+1
        bcc @race
        lda ai_in
        ora #IN_WEAPON
        sta ai_in
        ; --- the race's intelligence (ai hook, ai64.c ai_race): specials
        ; and changes to the rules above
@race:  lda ai_in
        jsr _ai_race
        ldx #0
        rts

; turn_to (face, want) -> A
ai_turn:
        lda ai_want
        sec
        sbc ai_face
        and #63
        cmp #3
        bcc @none
        cmp #62
        bcs @none
        cmp #32
        lda #IN_RIGHT
        bcc :+
        lda #IN_LEFT
:       rts
@none:  lda #0
        rts

ai_pushme:
        lda ai_me
        ldx ai_me+1
        jmp pushax

ai_meptr:
        lda ai_me
        sta ptr1
        lda ai_me+1
        sta ptr1+1
        rts


        .rodata
ai_margin:  .byte 4, 4, 2           ; STANDARD, GOOD, AWESOME

; ---------------------------------------------------------------------------
; void weapons64_postprocess (b64_battle *b, int side): UQM ship_postprocess
; counters; firing (wp_fire_primary / wp_fire_special) stays in C.  Same as
; the C reference in weapons64.c.
        .export _weapons64_postprocess
        .import _wp_side, _wp_pressed, _wp_fire_primary, _wp_fire_special

P_ENERGY    = 6
P_STATUS    = 8
P_PREV      = 9
P_WCNT      = 11
P_SCNT      = 12
P_SHIELD    = 15
P_CLOAKED   = 16
P_ACTIVE    = 4
P_BOOM      = 19
PD_WWAIT    = 11
PD_SWAIT    = 12
PD_WCOST    = 13
PD_SCOST    = 14
B_SFX       = 1435

        .bss
pp_so:  .res 1

        .code
_weapons64_postprocess:
        sta _wp_side
        jsr popax                   ; (b: g_battle)
        ldx _wp_side
        lda gv_soff,x
        sta pp_so
        tax
        lda SH + P_PREV,x           ; special newly pressed
        eor #$FF
        and SH + P_STATUS,x
        and #IN_SPECIAL
        lsr a                       ; 0 / 1
        lsr a
        lsr a
        lsr a
        sta _wp_pressed
        lda SH + P_SHIELD,x
        beq :+
        dec SH + P_SHIELD,x
:       ; primary weapon
        lda SH + P_WCNT,x
        beq :+
        dec SH + P_WCNT,x
        jmp @special
:       lda SH + P_STATUS,x
        and #IN_WEAPON
        beq @special
        jsr pp_dptr
        ldy #PD_WCOST
        lda SH + P_ENERGY,x
        cmp (ptr2),y
        bcc @special
        jsr _wp_fire_primary
        tay
        beq @wwait
        jsr pp_dptr
        ldx pp_so
        ldy #PD_WCOST
        lda SH + P_ENERGY,x
        sec
        sbc (ptr2),y
        sta SH + P_ENERGY,x
        lda #0                      ; firing reveals Ilwrath
        sta SH + P_CLOAKED,x
        ldy _wp_side
        lda pp_sfx,y
        ora _g_battle + B_SFX
        sta _g_battle + B_SFX
@wwait: jsr pp_dptr
        ldx pp_so
        ldy #PD_WWAIT
        lda (ptr2),y
        sta SH + P_WCNT,x
@special:
        ldx pp_so
        lda SH + P_SCNT,x
        beq :+
        dec SH + P_SCNT,x
        rts
:       lda SH + P_STATUS,x
        and #IN_SPECIAL
        beq @out
        jsr pp_dptr
        ldy #PD_SCOST
        lda SH + P_ENERGY,x
        cmp (ptr2),y
        bcc @out
        jsr _wp_fire_special
        tay
        beq @out
        jsr pp_dptr
        ldx pp_so
        lda SH + P_ACTIVE,x
        beq @swait
        lda SH + P_BOOM,x
        bne @swait
        ldy #PD_SCOST
        lda SH + P_ENERGY,x
        sec
        sbc (ptr2),y
        sta SH + P_ENERGY,x
        lda pp_so                   ; SFX_SPECIAL = $10, side 1: | $80
        beq :+                      ; (SFX_SPEC1)
        lda #$80
:       ora #IN_SPECIAL
        ora _g_battle + B_SFX
        sta _g_battle + B_SFX
@swait: ldy #PD_SWAIT
        lda (ptr2),y
        sta SH + P_SCNT,x
@out:   rts

pp_dptr:
        ldx pp_so
        lda SH,x
        sta ptr2
        lda SH+1,x
        sta ptr2+1
        rts

        .rodata
pp_sfx: .byte 1, 2                  ; SFX_FIRE0, SFX_FIRE1


; ---------------------------------------------------------------------------
; void __fastcall__ b64_inertialess (ph_u8 side): a DF_INERTIALESS ship
; (the Arilou) after gravity: full speed ahead while thrusting
; (b64_thrust), else stopped (velocity 0, not at max).  Same as
; b64_inertialess() in battle64.c.
D_FLAGS     = 23                    ; b64_ship_desc.flags (battle64.c checks)
        .export _b64_inertialess

_b64_inertialess:
        tax
        lda gv_soff,x
        clc
        adc #<(_g_battle + 1344)
        sta ptr1
        lda #>(_g_battle + 1344)
        adc #0
        sta ptr1+1
        ldy #0                      ; d->flags & DF_INERTIALESS
        lda (ptr1),y
        sta ptr2
        iny
        lda (ptr1),y
        sta ptr2+1
        ldy #D_FLAGS
        lda (ptr2),y
        lsr a
        bcc @out
        ldy #S_ACTIVE_W
        lda (ptr1),y
        beq @out
        ldy #S_HYPER_W
        lda (ptr1),y
        ldy #S_BOOM_W
        ora (ptr1),y
        bne @out
        ldy #S_STATUS_T
        lda (ptr1),y
        and #$04                    ; SS_THRUST
        beq @stop
        lda ptr1
        ldx ptr1+1
        jmp _b64_thrust             ; (sets the vector)
@stop:  lda (ptr1),y
        and #<~TS_AT_MAX
        sta (ptr1),y
        ldy #S_ELEM_T
        lda (ptr1),y
        tax
        lda el_lo,x
        clc
        adc #E_VEL
        sta ptr2
        lda el_hi,x
        adc #0
        sta ptr2+1
        lda #0
        ldy #VEL_SIZE - 1
:       sta (ptr2),y
        dey
        bpl :-
@out:   rts
