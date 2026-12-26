;
;  slmus_c64.s - the presentations' music (game/main_slides.c, the
;  scripts' MUSIC: tools/mkslides.py TUNES): UQM's intro and ending
;  tunes, converted by tools/mkmusic.py (make uqmmusic/stamp).
;
        .export _sl_tunes

        .rodata
_sl_tunes:
        .addr intro, final
intro:  .incbin "uqmmusic/intro.bin"
final:  .incbin "uqmmusic/victoryf.bin"
