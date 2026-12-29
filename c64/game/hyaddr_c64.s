;
;  hyaddr_c64.s - the load address of the HYPER program's own file hyhi
;  (hyper.cfg): $E000.  (The sprites, hyper.cfg SPR, are a segment of
;  the packed program: no address of their own.)
;
        .segment "HIADDR"
        .word $E000
