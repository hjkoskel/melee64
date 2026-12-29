;
;  sbmus_c64.s - the starbase overlay's tunes (game/sbovl64.c; tools/
;  mkcomm.py --sb; tools/mkmusic.py): the outfit's (outfit.c).  The
;  shipyard's is a file of its own, ydtune (sbovl64.c yard_screen).
;
        .export _sb_outfit_tune

        .rodata
_sb_outfit_tune:
        .incbin "uqmmusic/outfit.bin"
