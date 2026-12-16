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
