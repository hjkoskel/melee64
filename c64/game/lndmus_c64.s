;
;  lndmus_c64.s - the lander's music (UQM's: the orbit's tune plays on
;  as it lands), converted by tools/mkmusic.py (make uqmmusic/stamp).
;
        .export _lnd_tune

        .rodata
_lnd_tune:
        .incbin "uqmmusic/orbit.bin"
