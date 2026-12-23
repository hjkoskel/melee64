; ssovl_c64.s - a special-generator overlay's head (game/sysspec64.c,
; ssovl.cfg): the PRG load address, then the jump to its spec_get at
; the slot's start, which SOLARSYS calls.
        .import __SLOT_START__, _spec_get
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp _spec_get
