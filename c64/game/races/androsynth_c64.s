;
;  androsynth_c64.s - the Androsynth bubble's tick (bubble_preprocess,
;  androsynth.c; the C there is the host build's reference): a battle
;  full of bubbles spent a quarter of its time here.  Same calls in the
;  same order as the C (b64_rand first), so `make vice-race` checks it.
;  Linked into the androsynth overlay (tools/mkovl.sh: races/<race>_c64.s).
;
;  void __fastcall__ bubble_tick (b64_element *e)
;
        .include "zeropage.inc"
        .export _bubble_tick
        .import _b64_rand, _b64_enemy, _b64_wrap_dx, _b64_wrap_dy
        .import _ph_arctan, _ph_velocity_travel_angle, _g_battle, _wp_fvel
        .import pushax

E_SIDE   = 1                        ; b64_element (battle64.h)
E_TRACK  = 8
E_X      = 19
E_Y      = 21
E_VEL    = 25                       ; ph_velocity: travel_angle, then
                                    ; vector_w .. incr_h (16 bytes)
TRACK_WAIT = 2

        .segment "RBSS"
bt_e:   .res 2
bt_t:   .res 2
bt_r:   .res 1                      ; b64_rand, low byte
bt_f:   .res 1

        .segment "RCODE"
_bubble_tick:
        sta ptr1
        stx ptr1+1
        ldy #E_TRACK
        lda (ptr1),y
        beq @turn
        sec                         ; --track_wait
        sbc #1
        sta (ptr1),y
        rts
@turn:  lda #TRACK_WAIT
        sta (ptr1),y
        lda ptr1
        sta bt_e
        stx bt_e+1
        lda #<_g_battle
        ldx #>_g_battle
        jsr _b64_rand
        sta bt_r
        jsr ld_e
        ldy #E_SIDE
        lda (ptr1),y
        jsr _b64_enemy
        sta bt_t
        stx bt_t+1
        lda bt_e                    ; f = facing of travel
        clc
        adc #E_VEL
        tay
        lda bt_e+1
        adc #0
        tax
        tya
        jsr _ph_velocity_travel_angle
        jsr facing
        sta bt_f
        lda bt_t
        ora bt_t+1
        bne @track
        lda bt_r                    ; no enemy: any facing
        jmp set
@track: ldy #E_X                    ; arctan (wrap_dx (t->x - e->x),
        jsr t_minus_e               ;         wrap_dy (t->y - e->y))
        jsr _b64_wrap_dx
        jsr pushax
        ldy #E_Y
        jsr t_minus_e
        jsr _b64_wrap_dy
        jsr _ph_arctan
        jsr facing
        sec                         ; delta = (want - f) & 15
        sbc bt_f
        and #15
        beq @lo                     ; 0: no step, f + (r & 7)
        cmp #8
        beq @lo
        bcs @hi
        inc bt_f                    ; 1..7: ++f, f + (r & 7)
@lo:    lda bt_r
        and #7
        clc
        adc bt_f
        jmp set
@hi:    dec bt_f                    ; 9..15: --f, f - (r & 7)
        lda bt_r
        and #7
        sta tmp1
        lda bt_f
        sec
        sbc tmp1
; e->vel = the velocity at facing A & 15, speed 8 px (race64.h r_set_vel8)
set:    and #15
        asl a
        asl a
        sta tmp1                    ; the angle
        lsr a                       ; wp_fvel + angle * 16
        lsr a
        lsr a
        lsr a
        clc
        adc #>_wp_fvel
        sta ptr2+1
        lda tmp1
        asl a
        asl a
        asl a
        asl a
        clc
        adc #<_wp_fvel
        sta ptr2
        bcc :+
        inc ptr2+1
:       lda bt_e
        clc
        adc #E_VEL
        sta ptr1
        lda bt_e+1
        adc #0
        sta ptr1+1
        ldy #0
        lda tmp1
        sta (ptr1),y                ; travel_angle
        ldy #15
:       lda (ptr2),y
        iny
        sta (ptr1),y
        dey
        dey
        bpl :-
        rts

; ptr1 = e
ld_e:   lda bt_e
        sta ptr1
        lda bt_e+1
        sta ptr1+1
        rts

; A (an angle, 0..63) -> its facing (ANGLE_TO_FACING)
facing: clc
        adc #2
        lsr a
        lsr a
        and #15
        rts

; A/X = t->[Y] - e->[Y] (16 bits)
t_minus_e:
        lda bt_t
        sta ptr2
        lda bt_t+1
        sta ptr2+1
        jsr ld_e
        lda (ptr2),y
        sec
        sbc (ptr1),y
        sta tmp1
        iny
        lda (ptr2),y
        sbc (ptr1),y
        tax
        lda tmp1
        rts
