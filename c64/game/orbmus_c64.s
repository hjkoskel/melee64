;
;  orbmus_c64.s - ORBIT's tune (game/main_orbit.c; C64FULLUQMPORT.md
;  section 7.16): UQM's orbit.mod, as long as fits in the program
;  (tools/mkmusic.py orbit_o; LANDER plays it whole: lndmus_c64.s).
;
        .export _orb_tune

        .rodata
_orb_tune:
        .incbin "uqmmusic/orbit_o.bin"
