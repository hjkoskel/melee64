;
;  ssmus_c64.s - SOLARSYS's tune (game/main_solarsys.c; C64FULLUQMPORT.md
;  section 7.16): UQM's space.mod (solarsys.c SpaceMusic), whole.
;
        .export _ss_tune

        .rodata
_ss_tune:
        .incbin "uqmmusic/space.bin"
