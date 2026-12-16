; race code overlay: the PRG load address (ovl.cfg, race64.h)
        .import __SLOT_START__
        .segment "LOADADDR"
        .addr __SLOT_START__
