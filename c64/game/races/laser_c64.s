;
;  laser_c64.s - b64_laser (race64.h) for the race code overlays that
;  fire a straight laser every frame (Chmmr, Mmrnmhrm, VUX): the C
;  reference (weapons64.c, the host build) compiled by cc65 cost a
;  third of a Chmmr battle.  Same 16-bit math and floor shifts as the C,
;  so `make vice-race` checks it.  Linked into each of those overlays
;  (tools/mkovl.sh); it calls only the main program's exports.
;
;  b64_element *b64_laser (ph_u8 side, ph_u8 angle, signed char perp_off,
;          ph_u8 range, ph_u8 color)
;
        .include "zeropage.inc"
        .export _b64_laser
        .import _b64_enemy, _b64_add_line, _b64_place, _b64_wrap_dx
        .import _b64_wrap_dy, _ph_sine, _ph_mul16s, _g_battle
        .import el_lo, el_hi, pusha, pushax, popax, incsp4

E_RADIUS = 6                        ; b64_element (battle64.h)
E_X      = 19
E_Y      = 21
SHIPS    = 1344                     ; b64_battle.ship[0]
SHIP_SIZE = 26                      ; sizeof (b64_ship)
S_ELEM   = 3                        ; b64_ship.elem

        .segment "RBSS"
lz_col: .res 1
lz_rng: .res 1
lz_prp: .res 1
lz_ang: .res 1
lz_t:   .res 2                      ; the enemy, or 0
lz_me:  .res 2                      ; the beam's origin element
lz_c:   .res 2                      ; cosine, sine of angle (x 64)
lz_s:   .res 2
lz_dx:  .res 2
lz_dy:  .res 2
lz_v:   .res 2
lz_lim: .res 2
lz_org: .res 24                     ; a b64_element up to .y (b64_place)

        .segment "RCODE"
; A/X >> Y, rounding down (races/rmath.h r_asr)
lz_asr: cpy #0
        beq @out
        sta tmp1
:       cpx #$80
        txa
        ror a
        tax
        ror tmp1
        dey
        bne :-
        lda tmp1
@out:   rts

; A/X * (lz_c if Y = 0, lz_s if Y = 2) -> A/X (the low 16 bits)
lz_mul: sty tmp3                    ; (pushax changes Y)
        jsr pushax
        ldy tmp3
        lda lz_c+1,y
        tax
        lda lz_c,y
        jmp _ph_mul16s

; sine (A = angle) x 64 -> A/X
lz_sin: jsr pusha
        lda #64
        ldx #0
        jmp _ph_sine

; A/X >> 4, plus (lz_me)->[Y], pushed
lz_end: sty tmp3
        ldy #4
        jsr lz_asr
        sta tmp1
        stx tmp2
        ldy tmp3
; push (lz_me)->[Y] + tmp1/tmp2
lz_add: lda lz_me
        sta ptr1
        lda lz_me+1
        sta ptr1+1
        clc
        lda (ptr1),y
        adc tmp1
        pha
        iny
        lda (ptr1),y
        adc tmp2
        tax
        pla
        jmp pushax

; (lz_t)->[Y] - (lz_me)->[Y] -> A/X
lz_del: lda lz_t
        sta ptr1
        lda lz_t+1
        sta ptr1+1
        lda lz_me
        sta ptr2
        lda lz_me+1
        sta ptr2+1
        sec
        lda (ptr1),y
        sbc (ptr2),y
        pha
        iny
        lda (ptr1),y
        sbc (ptr2),y
        tax
        pla
        rts

; A/X = -(A/X)
lz_neg: eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
        rts

_b64_laser:
        sta lz_col
        ldy #0
        lda (sp),y
        sta lz_rng
        iny
        lda (sp),y
        sta lz_prp
        iny
        lda (sp),y
        sta lz_ang
        iny
        lda (sp),y                  ; side
        pha
        jsr incsp4
        pla
        pha                         ; me = the side's ship element
        tax
        beq :+
        lda #SHIP_SIZE
:       tax
        ldy _g_battle + SHIPS + S_ELEM,x
        lda el_lo,y
        sta lz_me
        lda el_hi,y
        sta lz_me+1
        pla
        jsr _b64_enemy
        sta lz_t
        stx lz_t+1
        lda lz_ang                  ; c = cosine (angle, 64)
        clc
        adc #16
        jsr lz_sin
        sta lz_c
        stx lz_c+1
        lda lz_ang                  ; sn = sine (angle, 64)
        jsr lz_sin
        sta lz_s
        stx lz_s+1

        lda lz_prp                  ; origin perp_off px to the right
        beq @org
        ldx #0
        cmp #$80
        bcc :+
        dex
:       sta lz_v
        stx lz_v+1
        lda #<lz_org
        ldx #>lz_org
        jsr pushax
        lda lz_v                    ; x = me->x - (sn * perp >> 4)
        ldx lz_v+1
        ldy #2
        jsr lz_mul
        ldy #4
        jsr lz_asr
        jsr lz_neg
        sta tmp1
        stx tmp2
        ldy #E_X
        jsr lz_add
        lda lz_v                    ; y = me->y + (c * perp >> 4)
        ldx lz_v+1
        ldy #0
        jsr lz_mul
        ldy #E_Y
        jsr lz_end
        jsr popax                   ; (b64_place takes y in A/X)
        jsr _b64_place
        lda #<lz_org
        sta lz_me
        lda #>lz_org
        sta lz_me+1

@org:   lda lz_t
        ora lz_t+1
        bne :+
        jmp @draw
:       ldy #E_X                    ; the enemy relative to the beam, in
        jsr lz_del                  ; 2 px steps
        jsr _b64_wrap_dx
        ldy #3
        jsr lz_asr
        sta lz_dx
        stx lz_dx+1
        ldy #E_Y
        jsr lz_del
        jsr _b64_wrap_dy
        ldy #3
        jsr lz_asr
        sta lz_dy
        stx lz_dy+1
        lda lz_dx                   ; along = (dx c + dy sn) >> 5
        ldx lz_dx+1
        ldy #0
        jsr lz_mul
        sta lz_v
        stx lz_v+1
        lda lz_dy
        ldx lz_dy+1
        ldy #2
        jsr lz_mul
        clc
        adc lz_v
        pha
        txa
        adc lz_v+1
        tax
        pla
        ldy #5
        jsr lz_asr
        cpx #0                      ; 0 <= along <= range
        bne @miss
        cmp lz_rng
        beq :+
        bcs @miss
:       sta lz_v                    ; (along)
        lda lz_dy                   ; perp = |(dx sn - dy c) >> 5|
        ldx lz_dy+1
        ldy #0
        jsr lz_mul
        sta lz_dy                   ; (dy c)
        stx lz_dy+1
        lda lz_dx
        ldx lz_dx+1
        ldy #2
        jsr lz_mul
        sec
        sbc lz_dy
        pha
        txa
        sbc lz_dy+1
        tax
        pla
        ldy #5
        jsr lz_asr
        cpx #$80
        bcc :+
        jsr lz_neg
:       sta tmp3                    ; perp <= radius * 4 + 2
        stx tmp4
        lda lz_t
        sta ptr1
        lda lz_t+1
        sta ptr1+1
        ldy #E_RADIUS
        lda (ptr1),y
        ldx #0
        stx tmp2
        asl a
        rol tmp2
        asl a
        rol tmp2
        clc
        adc #2
        bcc :+
        inc tmp2
:       cmp tmp3                    ; limit - perp >= 0 (both < 32768)
        lda tmp2
        sbc tmp4
        bcc @miss
        lda lz_v
        sta lz_rng
        jmp @draw
@miss:  lda #0
        sta lz_t
        sta lz_t+1

@draw:  lda lz_me                   ; add_line (me, me->x + (c r >> 4),
        ldx lz_me+1                 ;   me->y + (sn r >> 4), color)
        jsr pushax
        lda lz_rng
        ldx #0
        ldy #0
        jsr lz_mul
        ldy #E_X
        jsr lz_end
        lda lz_rng
        ldx #0
        ldy #2
        jsr lz_mul
        ldy #E_Y
        jsr lz_end
        lda lz_col
        jsr _b64_add_line
        lda lz_t
        ldx lz_t+1
        rts
