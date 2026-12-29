;
;  hymusovl_c64.s - HYPER's music files (tools/mkhymus.sh, ssovl.cfg):
;  the player (music_c64.s, MUS_LITE) and one of UQM's tunes, the
;  hyperspace one (hymus) or, QUASI, the QuasiSpace one (qumus), linked
;  for the rare game events' slot, which they share (main_hyper.c
;  mus_load: loaded again after an event's file took it).  HYPER calls
;  the jumps at the slot's start: +0 the SID's volume and the tune from
;  its start, +3 a tick (irq_c64.s HY_MUSIC, each frame while main's
;  mus_in says it is there), +6 all voices off (before HYPER loads).
;  The player's variables are zeros in the file (ssovl.cfg).
;
        .import __SLOT_START__, _mus_start, _mus_tick, _mus_stop
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp start
        jmp _mus_tick
        jmp _mus_stop

        .code
start:  lda #$0F                    ; the SID's volume (irq_c64.s
        sta $D418                   ; MUS_MODE's, for the others)
        lda #<tune
        ldx #>tune
        jmp _mus_start

        .rodata
tune:
.ifdef QUASI
        .incbin "uqmmusic/quasi.bin"
.else
        .incbin "uqmmusic/hyper.bin"
.endif
