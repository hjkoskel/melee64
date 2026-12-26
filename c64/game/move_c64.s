;
;  move_c64.s - MELEE64 per-step element loop (6502, C64 build only).
;
;  Same algorithm as the C reference b64_move_all() in battle64.c (used by
;  the host build and its tests).  For every element: finite lives count
;  down (expired -> EL_FREE), UQM GetNextVelocityComponents for one frame,
;  move with wrap-around, asteroid spin counter, and the collision
;  candidate list (c_el/c_t/c_s/c_x/c_y/c_r, c_n entries).
;
;  b64_element field offsets: checked against the C struct at compile time
;  in battle64.c (cc65 build), keep both in step.
;
        .export _b64_move_all, _b64_grav_list
        .export _b64_el_top, _b64_el_top_set, _b64_alloc
        .export c_rmax
        .import _g_battle
        .import _grav_px, _grav_py, _grav_list, _grav_n
        .import _c_el, _c_t, _c_s, _c_x, _c_y, _c_r, _c_n
        .import _mv_skip, _mv_asteroids
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

EL_SIZE     = 42
MAX_EL      = 32
E_TYPE      = 0
E_SIDE      = 1
E_FLAGS     = 2
E_RADIUS    = 6
E_AUX       = 12
E_PX        = 13
E_PY        = 14
E_LIFE      = 15
E_X         = 19
E_Y         = 21
E_VECTOR_W  = 26
E_VECTOR_H  = 28
E_FRACT_W   = 30
E_FRACT_H   = 32
E_ERROR_W   = 34
E_ERROR_H   = 36
E_INCR_W    = 38
E_INCR_H    = 40

EL_FREE     = 0
EL_SHIP     = 1
EL_PLANET   = 2
EL_ASTEROID = 3
EL_WEAPON   = 4
EL_FIGHTER  = 5
EL_BLAST    = 6
GRAV_MASK   = (1 << EL_SHIP) | (1 << EL_ASTEROID) | (1 << EL_FIGHTER)
GRAV_BOX    = 65            ; display px; UQM GRAVITY_THRESHOLD = 64 px
ARENA_H     = 200
EF_FINITE   = 1
ASTEROID_SPIN = 42          ; 2 * B64_ASTEROID_FRAMES
WORLD_H     = 3200

; g_battle.el is the first member of b64_battle
EL_BASE     = _g_battle

        .importzp ptr3, ptr4
; (zero page: used for every element)
idx     = ptr2
n       = ptr2+1
dxl     = ptr3
dxh     = ptr3+1
dyl     = ptr4
dyh     = ptr4+1

        .bss
lastact: .res 1
c_rmax: .res 1                      ; largest radius in the candidate list

        .code
; void b64_move_all (void)
_b64_move_all:
        lda #<EL_BASE
        sta ptr1
        lda #>EL_BASE
        sta ptr1+1
        lda #0
        sta idx
        sta n
        sta _mv_asteroids
        sta lastact
        sta c_rmax

@elem:
        ldy #E_TYPE
        lda (ptr1),y
        bne :+
        jmp @next
:       sta tmp1                    ; tmp1 = type

        ; --- finite life -------------------------------------------------
        ldy #E_FLAGS
        lda (ptr1),y
        and #EF_FINITE
        beq @alive
        ldy #E_LIFE+1
        lda (ptr1),y
        bne @declife                ; life >= 256
        dey
        lda (ptr1),y
        cmp #2
        bcs @declife                ; life >= 2
        ldy #E_TYPE                 ; life <= 1: expire
        lda #EL_FREE
        sta (ptr1),y
        jmp @next
@declife:
        ldy #E_LIFE
        lda (ptr1),y
        sec
        sbc #1
        sta (ptr1),y
        iny
        lda (ptr1),y
        sbc #0
        sta (ptr1),y
@alive:
        ldx idx                     ; still in play after this step
        inx
        stx lastact
        lda tmp1
        cmp #EL_PLANET
        bne :+
        jmp @list
:
        ; --- velocity: dx ------------------------------------------------
        ldy #E_VECTOR_W
        lda (ptr1),y
        sta dxl
        iny
        lda (ptr1),y
        sta dxh
        ldy #E_ERROR_W
        lda (ptr1),y
        ldy #E_FRACT_W
        clc
        adc (ptr1),y                ; e = error + fract (< 64)
        cmp #32
        bcc @wdone
        sbc #32                     ; carry set
        ldy #E_ERROR_W
        sta (ptr1),y                ; (the high byte is always 0)
        ldy #E_INCR_W               ; dx += (signed char) incr_w low byte
        lda (ptr1),y
        bpl :+
        dec dxh
:       clc
        adc dxl
        sta dxl
        bcc @hvel
        inc dxh
        jmp @hvel
@wdone: ldy #E_ERROR_W
        sta (ptr1),y                ; (the high byte is always 0)
@hvel:

        ; --- velocity: dy ------------------------------------------------
        ldy #E_VECTOR_H
        lda (ptr1),y
        sta dyl
        iny
        lda (ptr1),y
        sta dyh
        ldy #E_ERROR_H
        lda (ptr1),y
        ldy #E_FRACT_H
        clc
        adc (ptr1),y
        cmp #32
        bcc @hdone
        sbc #32
        ldy #E_ERROR_H
        sta (ptr1),y                ; (the high byte is always 0)
        ldy #E_INCR_H
        lda (ptr1),y
        bpl :+
        dec dyh
:       clc
        adc dyl
        sta dyl
        bcc @vdone
        inc dyh
        jmp @vdone
@hdone: ldy #E_ERROR_H
        sta (ptr1),y                ; (the high byte is always 0)
@vdone:

        ; --- move (only if dx | dy) --------------------------------------
        lda dxl
        ora dxh
        ora dyl
        ora dyh
        bne :+
        jmp @moved
:       ldy #E_X                    ; x = (x + dx) & $0FFF
        lda (ptr1),y
        clc
        adc dxl
        sta (ptr1),y
        tax
        iny
        lda (ptr1),y
        adc dxh
        and #$0F
        sta (ptr1),y
        tay                         ; px = x >> 4
        lda shr4,x
        ora shl4,y
        ldy #E_PX
        sta (ptr1),y

        ldy #E_Y                    ; y += dy, wrap into 0 .. 3199
        lda (ptr1),y
        clc
        adc dyl
        tax
        iny
        lda (ptr1),y
        adc dyh
        bpl @ypos
        sta tmp3                    ; y < 0: y += 3200
        txa
        clc
        adc #<WORLD_H
        tax
        lda tmp3
        adc #>WORLD_H
        jmp @ystore
@ypos:  cmp #>WORLD_H               ; y >= 3200: y -= 3200
        bcc @ystore
        bne @ysub
        cpx #<WORLD_H
        bcc @ystore
@ysub:  sta tmp3
        txa
        sec
        sbc #<WORLD_H
        tax
        lda tmp3
        sbc #>WORLD_H
@ystore:                            ; (Y = E_Y + 1)
        sta (ptr1),y
        sta tmp3                    ; hi
        dey
        txa
        sta (ptr1),y
        lda shr4,x                  ; py = y >> 4
        ldx tmp3
        ora shl4,x
        ldy #E_PY
        sta (ptr1),y
@moved:
        ; --- per type ----------------------------------------------------
        lda tmp1
        cmp #EL_BLAST
        beq @next
        cmp #EL_ASTEROID
        bne @notast
        inc _mv_asteroids
        ldy #E_AUX
        lda (ptr1),y
        clc
        adc #1
        cmp #ASTEROID_SPIN
        bcc :+
        lda #0
:       sta (ptr1),y
        jmp @list
@notast:
        cmp #EL_SHIP
        bne @list
        ldy #E_SIDE                 ; exploding / in hyperspace: no list
        lda (ptr1),y
        tax
        lda _mv_skip,x
        bne @next

        ; --- collision candidate list ------------------------------------
@list:  ldx n
        lda idx
        sta _c_el,x
        lda tmp1
        sta _c_t,x
        ldy #E_SIDE
        lda (ptr1),y
        sta _c_s,x
        ldy #E_PX
        lda (ptr1),y
        sta _c_x,x
        iny                         ; E_PY
        lda (ptr1),y
        sta _c_y,x
        ldy #E_RADIUS
        lda (ptr1),y
        sta _c_r,x
        cmp c_rmax
        bcc :+
        sta c_rmax
:       inc n

@next:  lda ptr1
        clc
        adc #EL_SIZE
        sta ptr1
        bcc :+
        inc ptr1+1
:       inc idx
        lda idx
        cmp _b64_el_top             ; (all elements from the top up are free)
        bcs :+
        jmp @elem
:       lda n
        sta _c_n
        lda lastact                 ; the top may come down
        jmp _b64_el_top_set

; ---------------------------------------------------------------------------
; void b64_grav_list (void): indices of the ships, asteroids and fighters
; within GRAV_BOX display px of the planet (grav_px, grav_py) on both axes
; -> grav_list[0 .. grav_n-1].  Same as the C reference in battle64.c.
_b64_grav_list:
        lda #0
        sta n
        tax
@g_scan:
        lda #GRAV_MASK
        jsr el_scan
        cpx #MAX_EL
        bcs @g_done
        stx gidx
        lda el_lo,x
        sta ptr1
        lda el_hi,x
        sta ptr1+1
        ldy #E_PX                   ; |dx| on the 256-wide grid
        lda _grav_px
        sec
        sbc (ptr1),y
        bpl :+
        eor #$FF
        clc
        adc #1
:       cmp #GRAV_BOX + 1
        bcs @g_next
        iny                         ; E_PY: |dy|, near either edge too
        lda _grav_py
        sec
        sbc (ptr1),y
        bcs :+
        eor #$FF
        adc #1
:       cmp #GRAV_BOX + 1
        bcc @g_take
        cmp #ARENA_H - GRAV_BOX
        bcc @g_next
@g_take:
        lda gidx
        ldy n
        sta _grav_list,y
        inc n
@g_next:
        ldx gidx
        inx
        jmp @g_scan
@g_done:
        lda n
        sta _grav_n
        rts

; ---------------------------------------------------------------------------
; void b64_wp_list (void): indices of the g_battle elements
; weapons64_preprocess has work for (fighters, and weapons that home,
; fade or accelerate) into b64_wp_idx[], b64_wp_n of them.  Same as the
; C reference in weapons64.c.
        .export _b64_wp_list, _b64_wp_idx, _b64_wp_n

WP_FLAGS    = $02 | $08 | $10 | $20 ; EF_HOMING | EF_FADE | EF_ACCEL | EF_RACE
WP_MASK     = $30                   ; types: weapon, fighter
T_WEAPON    = 4
T_FIGHTER   = 5

        .bss
_b64_wp_idx:    .res 32
_b64_wp_n:      .res 1

        .code
_b64_wp_list:
        lda #0
        sta _b64_wp_n
        tax
@scan:  lda #WP_MASK
        jsr el_scan
        cpx #MAX_EL
        bcs @done
        lda el_lo,x
        sta ptr1
        lda el_hi,x
        sta ptr1+1
        ldy #E_TYPE
        lda (ptr1),y
        cmp #T_FIGHTER
        beq @add
        ldy #E_FLAGS                ; weapon: only with behaviour
        lda (ptr1),y
        and #WP_FLAGS
        beq @next
@add:   ldy _b64_wp_n
        txa
        sta _b64_wp_idx,y
        inc _b64_wp_n
@next:  inx
        jmp @scan
@done:  rts

; ---------------------------------------------------------------------------
; el_scan: A = mask of element types (bit t = type t), X = first index ->
; X = index of the next g_battle element whose type is in the mask, or
; MAX_EL.  An unrolled chain entered at element X: 15 cycles an element
; it passes over (render_c64.s uses it too).
        .export el_scan, el_lo, el_hi

        .bss
smask:  .res 1
gidx:   .res 1

        .rodata
el_lo:
        .repeat MAX_EL, I
        .byte <(EL_BASE + I * EL_SIZE)
        .endrep
el_hi:
        .repeat MAX_EL, I
        .byte >(EL_BASE + I * EL_SIZE)
        .endrep
scan_lo:
        .repeat MAX_EL, I
        .byte <(scan_chain + I * 14)
        .endrep
        .byte <scan_end
scan_hi:
        .repeat MAX_EL, I
        .byte >(scan_chain + I * 14)
        .endrep
        .byte >scan_end
tbit:   .byte $01, $02, $04, $08, $10, $20, $40, $80
shr4:                               ; n >> 4
        .repeat 256, I
        .byte I >> 4
        .endrep
shl4:                               ; (n << 4) & $FF, n < 16
        .repeat 16, I
        .byte (I << 4) & $FF
        .endrep

        .code
el_scan:
        sta smask
        lda scan_lo,x
        sta scan_jmp+1
        lda scan_hi,x
        sta scan_jmp+2
scan_jmp:
        jmp $FFFF
scan_chain:
        .repeat MAX_EL, I
        ldy EL_BASE + I * EL_SIZE + E_TYPE      ; 3 bytes
        lda tbit,y                              ; 3
        and smask                               ; 3
        beq :+                                  ; 2
        ldx #I                                  ; 2
        rts                                     ; 1
:
        .endrep
scan_end:
        ldx #MAX_EL
        rts
        .assert scan_end - scan_chain = MAX_EL * 14, error, "el_scan block size"

; ---------------------------------------------------------------------------
; Elements in play all lie below b64_el_top (b64_alloc takes the lowest
; free slot and raises it; b64_move_all lowers it).  el_scan stops there:
; the scan chain's block at the top is patched into "jmp scan_end".
        .data
_b64_el_top:    .byte MAX_EL        ; (chain not patched)

        .code
; void __fastcall__ b64_el_top_set (ph_u8 top)
_b64_el_top_set:
        cmp _b64_el_top
        beq @same
        pha
        ldx _b64_el_top             ; restore the old block: ldy el,type
        cpx #MAX_EL
        bcs :+
        jsr blk_ptr
        ldy #0
        lda #$AC                    ; LDY abs
        sta (ptr2),y
        iny
        lda el_lo,x
        sta (ptr2),y
        iny
        lda el_hi,x
        sta (ptr2),y
:       pla
        sta _b64_el_top
        tax
        cpx #MAX_EL
        bcs @same
        jsr blk_ptr                 ; new top: jmp scan_end
        ldy #0
        lda #$4C                    ; JMP abs
        sta (ptr2),y
        iny
        lda #<scan_end
        sta (ptr2),y
        iny
        lda #>scan_end
        sta (ptr2),y
@same:  rts

blk_ptr:
        lda scan_lo,x
        sta ptr2
        lda scan_hi,x
        sta ptr2+1
        rts

; b64_element *__fastcall__ b64_alloc (b64_battle *b): lowest free slot
; of g_battle, cleared, or NULL.  Same as the C reference in battle64.c.
_b64_alloc:
        lda #$01                    ; tbit[EL_FREE]
        ldx #0
        jsr el_scan                 ; (stops at the top: that one is free)
        cpx #MAX_EL
        bcc :+
        ldx _b64_el_top
        cpx #MAX_EL
        bcc :+
        lda #0                      ; full
        tax
        rts
:       lda el_lo,x
        sta ptr1
        lda el_hi,x
        sta ptr1+1
        inx                         ; above the top: raise it
        cpx _b64_el_top
        bcc :+
        txa
        jsr _b64_el_top_set
:       lda #0
        ldy #EL_SIZE - 1
:       sta (ptr1),y
        dey
        bpl :-
        lda ptr1
        ldx ptr1+1
        rts
