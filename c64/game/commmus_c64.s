;
;  commmus_c64.s - the tunes in the COMM program itself (game/main_comm.c,
;  C64FULLUQMPORT.md section 7.16; tools/mkmusic.py): the starbase's menu
;  (starbase.c), in MUSCODE with the player ($CC00: prg.cfg), and the
;  red alert before an encounter (encount.c), in the program.  The
;  aliens' songs come in their scripts' overlays (tools/mkcomm.py), the
;  outfit's and the shipyard's in the starbase's (game/sbmus_c64.s).
;
        .export _comm_sb_tune, _comm_alert_tune

        .segment "MUSCODE"
_comm_sb_tune:
        .incbin "uqmmusic/starbase.bin"

        .rodata
_comm_alert_tune:
        .incbin "uqmmusic/redalert.bin"
