;
;  gevovl_c64.s - the rare game events' file's head (game/gameevr64.c,
;  tools/mkgev.sh, ssovl.cfg): the PRG load address, then the jump to
;  gev_rare at the slot's start, which EventHandler calls (gameev64.c
;  GEV_LOAD).
;
        .import __SLOT_START__, _gev_rare
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp _gev_rare
