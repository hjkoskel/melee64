;
;  sbmus_c64.s - the starbase overlay's tunes (game/sbovl64.c; tools/
;  mkcomm.py --sb; tools/mkmusic.py): the outfit's and the shipyard's
;  (outfit.c, shipyard.c).
;
        .export _sb_outfit_tune, _sb_shipyard_tune

        .rodata
_sb_outfit_tune:
        .incbin "uqmmusic/outfit.bin"
_sb_shipyard_tune:
        .incbin "uqmmusic/shipyard.bin"
