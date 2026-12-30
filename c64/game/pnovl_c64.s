;
;  pnovl_c64.s - SOLARSYS's panel file's head (game/sspanel64.c,
;  tools/mkspnl.sh, ssovl.cfg): the PRG load address, then the jump to
;  pn_draw at the slot's start (main_solarsys.c pn_load).
;
        .import __SLOT_START__, _pn_draw
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp _pn_draw
