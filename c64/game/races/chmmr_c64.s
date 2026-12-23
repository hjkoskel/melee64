;
;  chmmr_c64.s - the ZapSat's point-defense scan (chmmr.c defense, the
;  host build's reference): the weakest enemy ship, shot or fighter
;  within DEFENSE_RANGE, from the collision candidate list.  Six
;  satellites scanning every frame were a fifth of a Chmmr battle in C.
;  Linked into the chmmr overlay (tools/mkovl.sh: races/<race>_c64.s).
;
;  b64_element * __fastcall__ chmmr_defense (b64_element *e)
;
        .include "zeropage.inc"
        .export _chmmr_defense
        .import _c_n, _c_el, _c_t, _c_s, _c_x, _c_y
        .import _b64_dist, _g_battle, el_lo, el_hi, pushax

E_TYPE   = 0                        ; b64_element (battle64.h)
E_SIDE   = 1
E_HP     = 3
E_PX     = 13
E_PY     = 14
EL_SHIP  = 1
EL_WEAPON = 4
SHIPS    = 1344                     ; b64_battle.ship[0]
SHIP_SIZE = 26                      ; sizeof (b64_ship)
S_CLOAKED = 16
NEAR     = 64 / 4 + 1               ; DEFENSE_RANGE on the display grid
RANGE    = 64                       ; DEFENSE_RANGE
ARENA_H  = 200

        .segment "RBSS"
cd_e:   .res 2
cd_o:   .res 2
cd_best: .res 2
cd_k:   .res 1
cd_os:  .res 1                      ; the enemy side
cd_t:   .res 1
cd_px:  .res 1
cd_py:  .res 1
cd_weak: .res 1                     ; best's hit points
cd_bd:  .res 1                      ; best's distance

        .segment "RCODE"
_chmmr_defense:
        sta cd_e
        stx cd_e+1
        sta ptr1
        stx ptr1+1
        ldy #E_SIDE
        lda (ptr1),y
        eor #1
        sta cd_os
        ldy #E_PX
        lda (ptr1),y
        sta cd_px
        iny
        lda (ptr1),y
        sta cd_py
        lda #255
        sta cd_weak
        lda #RANGE + 1
        sta cd_bd
        lda #0
        sta cd_best
        sta cd_best+1
        sta cd_k
@next:  ldx cd_k
        cpx _c_n
        bcc :+
        lda cd_best
        ldx cd_best+1
        rts
:       inc cd_k
        lda _c_s,x                  ; the enemy's ...
        cmp cd_os
        bne @next
        lda _c_t,x                  ; ... ship, shot or fighter
        cmp #EL_SHIP
        beq :+
        cmp #EL_WEAPON
        bcc @next
:       sta cd_t
        lda _c_x,x                  ; |dx| on the display, x wraps at 256
        sec
        sbc cd_px
        bpl :+
        eor #$FF
        clc
        adc #1
:       cmp #NEAR + 1
        bcs @next
        lda _c_y,x                  ; |dy|, the short way round
        sec
        sbc cd_py
        bcs :+
        eor #$FF
        adc #1
:       cmp #ARENA_H / 2 + 1
        bcc :+
        sta tmp1
        lda #ARENA_H
        sec
        sbc tmp1
:       cmp #NEAR + 1
        bcs @next
        ldy _c_el,x                 ; o: still that type?
        lda el_lo,y
        sta cd_o
        sta ptr1
        lda el_hi,y
        sta cd_o+1
        sta ptr1+1
        ldy #E_TYPE
        lda (ptr1),y
        cmp cd_t
        bne @far
        cmp #EL_SHIP                ; a cloaked ship: not seen
        bne @dist
        ldy #E_SIDE
        lda (ptr1),y
        beq :+
        lda #SHIP_SIZE
:       tax
        lda _g_battle + SHIPS + S_CLOAKED,x
        beq @dist
@far:   jmp @next                   ; (the loop is too long to branch)
@dist:  lda cd_e
        ldx cd_e+1
        jsr pushax
        lda cd_o
        ldx cd_o+1
        jsr _b64_dist
        cpx #0
        bne @far
        cmp #RANGE + 1
        bcs @far
        sta tmp4                    ; d
        lda cd_o
        sta ptr1
        lda cd_o+1
        sta ptr1+1
        ldy #E_HP
        lda (ptr1),y
        cmp cd_weak                 ; weaker, or as weak and nearer
        bcc @take
        bne @far
        lda tmp4
        cmp cd_bd
        bcs @far
        lda (ptr1),y
@take:  sta cd_weak
        lda tmp4
        sta cd_bd
        lda cd_o
        sta cd_best
        lda cd_o+1
        sta cd_best+1
        jmp @next
