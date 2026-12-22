;
;  hyaddr_c64.s - the load addresses of the HYPER program's own files
;  (hyper.cfg): both load to $E000.
;
        .segment "SPRADDR"
        .word $E000
        .segment "HIADDR"
        .word $E000
