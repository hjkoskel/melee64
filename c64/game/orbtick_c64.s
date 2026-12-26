;
;  orbtick_c64.s - ORBIT's turning planet's tick (game/orbsph64.h
;  orb_tick): once a frame, from its waits, the turn's code under the
;  I/O (game/orbrend_c64.s at ORB_REND, its tick first): interrupts off,
;  the I/O out while it runs (a half picture: about 9,000 cycles).
;  orb_tick_now: the same, now (the check: main_orbit.c OR_RCHK).
;
        .export _orb_tick, _orb_tick_now
        .import _orb_sp, _frame_count

ORB_REND = $DED0                    ; (orbsph64.h ORB_REND)

_orb_tick:
        lda _orb_sp                 ; shown
        beq done
        lda _frame_count
        cmp _orb_sp + 1             ; last
        beq done
        sta _orb_sp + 1
_orb_tick_now:
        sei
        lda #$34
        sta $01
        jsr ORB_REND
        lda #$35
        sta $01
        cli
done:   rts
