;
;  perf_c64.s - benchmark build helper (melee64_perf.prg): perf_mark()
;  charges the cycles since the previous mark to a phase.  In assembly so
;  that measuring costs little (the C version took ~12% of the time).
;  The clock: CIA #1 timer B counting timer A underflows every 256
;  cycles (set up by perf_clock in game64.c).
;
        .export _perf_mark, _g_perf_t, _g_perf_last, _g_perf_max, _g_perf_at
        .import _g_perf_framep      ; game64.c: &g_battle.frame
        .importzp ptr1

        .bss
_g_perf_t:      .res 4 * 10         ; unsigned long per phase
_g_perf_last:   .res 2
_g_perf_max:    .res 2 * 10         ; largest single delta per phase
_g_perf_at:     .res 2 * 10         ; sim frame of that step (after max)
mx:     .res 1
dl:     .res 1
dh:     .res 1
tl:     .res 1
th:     .res 1

        .code
; void __fastcall__ perf_mark (unsigned char phase)
_perf_mark:
        asl a
        sta mx                      ; phase * 2 (max), * 4 (sum)
        asl a
        tax
@rd:    ldy $DC07                   ; the two bytes can't be read at once:
        lda $DC06                   ; re-read if the high byte moved
        cpy $DC07
        bne @rd
        eor #$FF                    ; timer counts down: t = ~timer
        sta tl
        tya
        eor #$FF
        sta th
        sec                         ; d = t - last
        lda tl
        sbc _g_perf_last
        sta dl
        lda th
        sbc _g_perf_last+1
        sta dh
        clc                         ; added to the phase's sum
        lda dl
        adc _g_perf_t,x
        sta _g_perf_t,x
        lda dh
        adc _g_perf_t+1,x
        sta _g_perf_t+1,x
        lda _g_perf_t+2,x
        adc #0
        sta _g_perf_t+2,x
        lda _g_perf_t+3,x
        adc #0
        sta _g_perf_t+3,x
        ldx mx                      ; and its maximum
        lda dl
        cmp _g_perf_max,x
        lda dh
        sbc _g_perf_max+1,x
        bcc :+
        lda dl
        sta _g_perf_max,x
        lda dh
        sta _g_perf_max+1,x
        lda _g_perf_framep
        sta ptr1
        lda _g_perf_framep+1
        sta ptr1+1
        ldy #0
        lda (ptr1),y
        sta _g_perf_at,x
        iny
        lda (ptr1),y
        sta _g_perf_at+1,x
:       lda tl
        sta _g_perf_last
        lda th
        sta _g_perf_last+1
        rts
;
; ---------------------------------------------------------------------------
; ph_u16 __fastcall__ b64_checksum (const b64_battle *b): the battle's
; checksum (battle64.c's C, the host's, is the reference: vicebench.sh
; compares the two), in assembly as the race benchmarks take it every 16
; steps (the C: about 55,000 cycles).  Each value mixed in: h = (h <<< 5)
; ^ v, from h = $1234; each element's type, then a used one's x, y,
; vector_w, vector_h, error_w ^ error_h << 8, life, hit_points | aux << 8;
; each ship's crew | energy << 8, facing | type << 8, fleet_next.
        .export _b64_checksum

E_TYPE     = 0                      ; b64_element (battle64.h)
E_HP       = 3
E_AUX      = 12
E_LIFE     = 15
E_X        = 19
E_Y        = 21
E_VECTOR_W = 26
E_VECTOR_H = 28
E_ERROR_W  = 34
E_ERROR_H  = 36
EL_SIZE    = 42
MAX_EL     = 32
SHIPS      = 1344                   ; offsetof (b64_battle, ship)
SHIP_SIZE  = 26
S_TYPE     = 2                      ; b64_ship
S_CREW     = 5
S_ENERGY   = 6
S_FACING   = 7
S_FLEETNXT = 23

        .bss
ck_hl:  .res 1
ck_hh:  .res 1
ck_vl:  .res 1
ck_vh:  .res 1
ck_n:   .res 1

        .code
_b64_checksum:
        sta ptr1
        stx ptr1 + 1
        lda #$34
        sta ck_hl
        lda #$12
        sta ck_hh
        lda #MAX_EL
        sta ck_n
@el:    ldy #E_TYPE
        lda (ptr1),y
        pha
        ldx #0
        jsr ck_mix
        pla
        beq @next                   ; EL_FREE: its type only
        ldy #E_X
        jsr ck_word
        ldy #E_Y
        jsr ck_word
        ldy #E_VECTOR_W
        jsr ck_word
        ldy #E_VECTOR_H
        jsr ck_word
        ldy #E_ERROR_H
        lda (ptr1),y
        ldy #E_ERROR_W + 1
        eor (ptr1),y
        tax
        dey
        lda (ptr1),y
        jsr ck_mix
        ldy #E_LIFE
        jsr ck_word
        ldy #E_AUX
        lda (ptr1),y
        tax
        ldy #E_HP
        lda (ptr1),y
        jsr ck_mix
@next:  clc
        lda ptr1
        adc #EL_SIZE
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       dec ck_n
        bne @el
        lda #2                      ; (ptr1: b + SHIPS, the ships)
        sta ck_n
@ship:  ldy #S_ENERGY
        lda (ptr1),y
        tax
        ldy #S_CREW
        lda (ptr1),y
        jsr ck_mix
        ldy #S_TYPE
        lda (ptr1),y
        tax
        ldy #S_FACING
        lda (ptr1),y
        jsr ck_mix
        ldy #S_FLEETNXT
        lda (ptr1),y
        ldx #0
        jsr ck_mix
        clc
        lda ptr1
        adc #SHIP_SIZE
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       dec ck_n
        bne @ship
        lda ck_hl
        ldx ck_hh
        rts

; the word at (ptr1),Y mixed in
ck_word:
        lda (ptr1),y
        pha
        iny
        lda (ptr1),y
        tax
        pla
; h = (h <<< 5) ^ A/X: the bytes swapped (<<< 8), then >>> 3
ck_mix: sta ck_vl
        stx ck_vh
        ldx ck_hl
        lda ck_hh
        sta ck_hl
        stx ck_hh
        lsr a                       ; (A = the low byte)
        ror ck_hh
        ror ck_hl
        lda ck_hl
        lsr a
        ror ck_hh
        ror ck_hl
        lda ck_hl
        lsr a
        ror ck_hh
        ror ck_hl
        lda ck_hl
        eor ck_vl
        sta ck_hl
        lda ck_hh
        eor ck_vh
        sta ck_hh
        rts
