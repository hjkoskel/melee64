;
;  slmus_c64.s - the presentations' music (game/main_slides.c, the
;  scripts' MUSIC: tools/mkslides.py TUNES): UQM's intro and ending
;  tunes (the ending's: the victory sequences' two, the slides'),
;  converted by tools/mkmusic.py (make uqmmusic/stamp).
;
        .export _sl_tunes

        .rodata
_sl_tunes:
        .addr intro, final, vict1, vict2
intro:  .incbin "uqmmusic/intro.bin"
final:  .incbin "uqmmusic/victoryf.bin"
vict1:  .incbin "uqmmusic/victory1.bin"
vict2:  .incbin "uqmmusic/victory2.bin"
