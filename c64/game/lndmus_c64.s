;
;  lndmus_c64.s - the lander's music (UQM's: the orbit's tune plays on
;  as it lands), converted by tools/mkmusic.py (make uqmmusic/stamp),
;  and its sound effects (music_c64.s MUS_SFX; UQM's LanderSounds, made
;  on the SID: C64FULLUQMPORT.md section 7.16), in SFXCODE at $0580.
;
        .export _lnd_tune, _sfx_tab, _sfx_map

        .rodata
_lnd_tune:
        .incbin "uqmmusic/orbit.bin"

        .segment "SFXCODE"
; control, attack / decay, sustain / release, frequency high, frames,
; sweep; the number is the importance (game/main_lander.c LS_*)
_sfx_tab:
        .byte $21, $04, $00, $38,  6, $FA   ; 0 LANDER_SHOOTS: a zap down
        .byte $81, $04, $00, $50,  6, $FC   ; 1 LANDER_HITS: a creature stunned
        .byte $11, $06, $00, $20, 12, $03   ; 2 LIFEFORM_CANNED
        .byte $41, $05, $00, $30,  8, $05   ; 3 LANDER_PICKUP: a blip up
        .byte $41, $08, $00, $0C, 14, $00   ; 4 LANDER_FULL: a low buzz
        .byte $81, $09, $00, $A0, 30, $FA   ; 5 LIGHTNING, LAVASPOT: a crack
        .byte $81, $0A, $00, $03, 60, $00   ; 6 EARTHQUAKE: a rumble
        .byte $21, $09, $00, $18, 30, $FF   ; 7 LANDER_INJURED: a crew lost
        .byte $11, $8A, $00, $06, 60, $01   ; 8 LANDER_DEPARTS: rising
        .byte $11, $8A, $00, $30, 50, $FF   ; 9 LANDER_RETURNS: falling
        .byte $81, $0B, $00, $06, 90, $00   ; 10 LANDER_DESTROYED
; lander64.h's LE_* bits (bit 0 first) to their effects
_sfx_map:
        .byte 1, 2, 3, 4, 7, 0, 6, 5
