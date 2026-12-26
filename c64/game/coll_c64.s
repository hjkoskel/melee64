;
;  coll_c64.s - MELEE64 collision pair scan (6502, C64 build only).
;
;  Same algorithm as the C reference b64_coll_next() in battle64.c (used
;  by the host build and its tests).  Resumes the scan of the collision
;  candidate list (c_t/c_s/c_x/c_y/c_r, c_n entries, built by
;  b64_move_all) after the pair (coll_i, coll_j) and stops at the next
;  pair whose circles overlap on the display grid and that may interact:
;  returns 1 with the pair in coll_i, coll_j, or 0 when the list is done.
;  Start with coll_i = coll_j = 0.
;
        .export _b64_coll_next
        .import _c_t, _c_s, _c_x, _c_y, _c_r, _c_n
        .import _coll_i, _coll_j
        .import c_rmax
        .importzp tmp1, tmp2, tmp3, tmp4, ptr1, ptr2

EL_FREE     = 0
EL_ASTEROID = 3
EL_WEAPON   = 4             ; EL_WEAPON, EL_FIGHTER (and above)
ARENA_H     = 200

ti      = tmp1
ri      = tmp2
r       = tmp3
adx     = tmp4

xi      = ptr1                      ; (zero page: read for every pair)
cn      = ptr1+1
k1      = ptr2                      ; x pre-test: xj + k1 + 1 < k2
k2      = ptr2+1

        .bss
tj:     .res 1
yi:     .res 1
si:     .res 1
ady:    .res 1
sum:    .res 1

        .rodata
sqlo:
        .repeat 32, I
        .byte <(I * I)
        .endrep
sqhi:
        .repeat 32, I
        .byte >(I * I)
        .endrep

        .code
_b64_coll_next:
@outer:
        ldx _coll_i
        cpx _c_n
        bcc :+
        jmp @none
:       lda _c_t,x
        bne :+
        jmp @advance
:       sta ti
        lda _c_r,x
        sta ri
        lda _c_x,x
        sta xi
        lda ri                      ; pre-test: |xj - xi| <= K with K =
        clc                         ; ri + the largest radius - 1 (<= 127):
        adc c_rmax                  ; (xj + K - xi) & 255 < 2K + 1
        sec
        sbc #1
        cmp #128
        bcc :+
        lda #127
:       sta k2
        clc                         ; (K - xi - 1: the loop adds its carry)
        sbc xi
        sta k1
        lda k2
        asl a
        ora #1
        sta k2
        lda _c_y,x
        sta yi
        lda _c_s,x
        sta si
        ldy _c_n                    ; the end: a candidate at xi, which
        sty cn                      ; passes the pre-test (c_x has one
        lda xi                      ; more entry for it)
        sta _c_x,y
        ldy _coll_j
@rej:   sec
@inner: iny                         ; (carry set: the pre-test's + 1)
        lda _c_x,y                  ; the pre-test (no pair passes the
        adc k1                      ; full test that fails it)
        cmp k2
        bcs @inner
        cpy cn                      ; (the end's candidate)
        bcc @full
        jmp @advance
@full:  lda xi                      ; |dx|, 256 px wide: wraps
        sec
        sbc _c_x,y
        bpl :+
        eor #$FF
        clc
        adc #1
:       sta adx
        lda _c_r,y                  ; r = sum of the radii
        clc
        adc ri
        cmp adx                     ; |dx| >= r: apart
        bcc @rej
        beq @rej
        sta r
        lda _c_t,y                  ; (freed by a collision this step)
        beq @rej
        sta tj
        lda yi                      ; |dy|, 200 px high: wraps
        sec
        sbc _c_y,y
        bcs :+
        eor #$FF
        adc #1                      ; carry clear: negate
:       cmp #ARENA_H / 2 + 1
        bcc :+
        eor #$FF                    ; 200 - |dy|
        sec
        adc #ARENA_H
:       cmp r
        bcs @rej
        sta ady
        lda ti                      ; asteroids don't hit each other
        cmp #EL_ASTEROID
        bne :+
        lda tj
        cmp #EL_ASTEROID
        beq @rej
:       lda ti                      ; own weapons / fighters pass
        cmp #EL_WEAPON
        bcs @own
        lda tj
        cmp #EL_WEAPON
        bcc @dist
@own:   lda si
        cmp _c_s,y
        beq @rej
@dist:  ldx adx                     ; dx*dx + dy*dy < r*r ?
        lda sqlo,x
        ldx ady
        clc
        adc sqlo,x
        sta sum
        ldx adx
        lda sqhi,x
        ldx ady
        adc sqhi,x
        ldx r
        cmp sqhi,x
        bcc @hit
        bne @reject
        lda sum
        cmp sqlo,x
        bcc @hit
@reject:
        jmp @rej
@hit:   sty _coll_j
        lda #1
        ldx #0
        rts
@advance:
        inc _coll_i
        lda _coll_i
        sta _coll_j
        jmp @outer
@none:  lda #0
        tax
        rts

; ---------------------------------------------------------------------------
; ph_u8 __fastcall__ b64_threat (ph_u8 side): distance (display px,
; octagonal estimate) from (b64_thr_x, b64_thr_y) to the nearest enemy
; weapon or fighter of the candidate list; $FF for none.  Same as the C
; reference in battle64.c.
        .export _b64_threat, _b64_thr_x, _b64_thr_y

T_WEAPON  = 4                       ; EL_WEAPON, EL_FIGHTER (battle64.h)
T_FIGHTER = 5

        .bss
_b64_thr_x:     .res 1
_b64_thr_y:     .res 1
th_side:        .res 1
th_best:        .res 1
th_ax:          .res 1

        .code
_b64_threat:
        sta th_side
        lda #$FF
        sta th_best
        ldx _c_n
        beq @done
@loop:  dex
        lda _c_t,x
        cmp #T_WEAPON
        bcc @next
        cmp #T_FIGHTER + 1
        bcs @next
        lda _c_s,x
        cmp th_side
        beq @next
        lda _c_x,x                  ; ax = |x - mx| (8-bit arena wrap)
        sec
        sbc _b64_thr_x
        bpl :+
        eor #$FF
        clc
        adc #1
:       sta th_ax
        lda _c_y,x                  ; ay = |y - my|, wrapped at 100
        sec
        sbc _b64_thr_y
        bcs :+
        eor #$FF
        adc #1                      ; carry is clear
:       cmp #ARENA_H / 2 + 1
        bcc :+
        eor #$FF                    ; 200 - ay
        sec
        adc #ARENA_H
:       cmp th_ax                   ; A = ay
        bcc @axmax                  ; ay < ax
        tay                         ; ay + ax / 2
        lda th_ax
        lsr a
        sty th_ax
        clc
        adc th_ax
        jmp @cmp
@axmax: lsr a                       ; ax + ay / 2
        clc
        adc th_ax
@cmp:   cmp th_best
        bcs @next
        sta th_best
@next:  txa
        bne @loop
@done:  lda th_best
        ldx #0
        rts

; ---------------------------------------------------------------------------
; void b64_c_refresh (void): type and position of candidates coll_i and
; coll_j again from their elements (after a collision changed them)
        .export _b64_c_refresh
        .import _c_el, el_lo, el_hi
        .importzp ptr1

_b64_c_refresh:
        ldx _coll_i
        jsr @one
        ldx _coll_j
@one:   ldy _c_el,x
        lda el_lo,y
        sta ptr1
        lda el_hi,y
        sta ptr1+1
        ldy #0                      ; type
        lda (ptr1),y
        sta _c_t,x
        ldy #13                     ; px, py
        lda (ptr1),y
        sta _c_x,x
        iny
        lda (ptr1),y
        sta _c_y,x
        rts
