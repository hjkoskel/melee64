;
; lndovl_c64.s - the head of the LANDER program's overlay lndtopo
; (lndovl.cfg): the PRG's load address, then its entry (topo64.h
; TOPO_OVL): topo_generate.
;
        .import __SLOT_START__, _topo_generate
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp _topo_generate
