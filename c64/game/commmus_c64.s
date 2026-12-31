;
;  commmus_c64.s - the tunes in the COMM program itself (game/main_comm.c,
;  C64FULLUQMPORT.md section 7.16; tools/mkmusic.py): the starbase's menu
;  (starbase.c), in MUSCODE with the player ($CC00: prg.cfg), and the
;  red alert before an encounter (encount.c), in the program.  The
;  aliens' songs come in their scripts' overlays (tools/mkcomm.py), the
;  outfit's and the shipyard's in the starbase's (game/sbmus_c64.s).
;
        .export _comm_sb_tune, _comm_alert_tune

        ; (COMM's LOWBSS, main_comm.c and commglue64.c: below the
        ; sound effects' code, SFXCODE; the linker does not see them meet)
        .import __LOWBSS_RUN__, __LOWBSS_SIZE__, __SFX_RUN__
.assert __LOWBSS_RUN__ + __LOWBSS_SIZE__ <= __SFX_RUN__, lderror, "COMM: LOWBSS over the sound effects"

        .segment "MUSCODE"
_comm_sb_tune:
        .incbin "uqmmusic/starbase.bin"

        .rodata
_comm_alert_tune:
        .incbin "uqmmusic/redalert.bin"

; the menus' sounds (music_c64.s MUS_SFX; UQM's MenuSounds: a move, a
; choice made, one refused), in SFXCODE at $0580 (prg.cfg): control,
; attack / decay, sustain / release, frequency high, frames, sweep
        .export _sfx_tab
        .segment "SFXCODE"
_sfx_tab:
        .byte $41, $02, $00, $40,  3, $00   ; 0 MENU_SOUND_MOVE: a tick
        .byte $41, $04, $00, $30,  6, $06   ; 1 MENU_SOUND_SUCCESS: up
        .byte $21, $06, $00, $0C, 10, $FF   ; 2 MENU_SOUND_FAILURE: a buzz
