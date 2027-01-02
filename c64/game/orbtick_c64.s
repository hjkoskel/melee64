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
.ifdef OR_GLOW
        jsr glow
.endif
_orb_tick_now:
        sei
        lda #$34
        sta $01
        jsr ORB_REND
        lda #$35
        sta $01
        cli
done:   rts

.ifdef OR_GLOW
; the shield glow's throb (game/orbr64.c orbr_halo; UQM's
; SetShieldThrobEffect): every 8th frame its cells' colour, the next of
; 8 (a throb in 64 frames, 1.3 s; a turn: about 9)
        .importzp ptr1
        .import _orb_glow_n, _orb_glow_lo, _orb_glow_hi
glow:   ldx _orb_glow_n
        beq @r
        tay                         ; (the frame count)
        and #7
        bne @r
        tya
        lsr a
        lsr a
        lsr a
        and #7
        tay
        lda ramp,y
        ldy #0
@l:     pha
        lda _orb_glow_lo - 1,x
        sta ptr1
        lda _orb_glow_hi - 1,x
        sta ptr1 + 1
        pla
        sta (ptr1),y
        dex
        bne @l
@r:     rts

        .rodata
ramp:   .byte $90, $90, $20, $A0, $A0, $A0, $20, $90    ; brown, red,
                                    ; light red (the foreground; black)
.endif
