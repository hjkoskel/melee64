;
;  crt0_prg.s - the start-up code of a mode program (game/res64.h), in
;  place of cc65's c64 crt0.  The resident block's switch jumps here
;  (the BASIC line's SYS address) with the KERNAL banked in.
;
;  cc65's crt0 calls the KERNAL's CHROUT (to pick the lower-case
;  character set), and after a switch the KERNAL screen editor's zero
;  page is whatever the previous program left there: a stray quote mode
;  or cursor pointer would write anywhere.  This one never calls the
;  KERNAL.  Interrupts stay off until the program installs its own
;  (irq_install); the ROM vectors are used until then ($01 = $36), so a
;  stray NMI goes to the KERNAL.  A program never returns.
;
;  Linking this object exports __STARTUP__, so ld65 takes no crt0 from
;  c64.lib.
;
        .export __STARTUP__ : absolute = 1
        .export _exit
        .import initlib, zerobss, callmain
        .import __MAIN_START__, __MAIN_SIZE__
        .importzp sp

        .segment "STARTUP"
        sei
        cld
        lda #$36                    ; KERNAL + I/O in, BASIC out
        sta $01
        ldx #$FF
        txs
.ifdef IO_STAGE
        .import __IODATA_RUN__, __IODATA_SIZE__
        ; the file's part for the RAM under the I/O (prg.cfg IOSTAGE),
        ; unpacked to $C000: moved there, whole pages
        .assert <__IODATA_RUN__ = 0, error, "IODATA starts a page"
        lda #$34                    ; RAM everywhere
        sta $01
        ldx #>(__IODATA_SIZE__ + 255)
        ldy #0
@io:    lda $C000,y
@io_to: sta __IODATA_RUN__,y
        iny
        bne @io
        inc @io + 2
        inc @io_to + 2
        dex
        bne @io
        lda #$36
        sta $01
.endif
.ifdef MUS_HIGH
        .import __MUSCODE_LOAD__, __MUSCODE_RUN__, __MUSCODE_SIZE__
        ; the music player (prg.cfg MUSCODE): from the file's ENTRY part
        ; (under the KERNAL: the ROMs out meanwhile) to its RAM (whole
        ; pages: the bytes after it in its RAM are free)
        lda #$35
        sta $01
        ldx #>(__MUSCODE_SIZE__ + 255)
        ldy #0
@mu:    lda __MUSCODE_LOAD__,y
@mu_to: sta __MUSCODE_RUN__,y
        iny
        bne @mu
        inc @mu + 2
        inc @mu_to + 2
        dex
        bne @mu
        lda #$36
        sta $01
.endif
.ifdef SFX_HIGH
        .import __SFXCODE_LOAD__, __SFXCODE_RUN__, __SFXCODE_SIZE__
        ; the sound effects (prg.cfg SFXCODE): as MUSCODE, byte by byte
        ldx #0
@sf:    lda __SFXCODE_LOAD__,x
        sta __SFXCODE_RUN__,x
        inx
        cpx #<__SFXCODE_SIZE__
        bne @sf
        .assert __SFXCODE_SIZE__ < 256, error, "SFXCODE: a page at most"
.endif
        lda #<(__MAIN_START__ + __MAIN_SIZE__)
        sta sp
        lda #>(__MAIN_START__ + __MAIN_SIZE__)
        sta sp+1
        jsr initlib                 ; constructors (stack_c64.s): first,
        jsr zerobss                 ; they are in ONCE, which BSS overlaps
        jsr callmain
_exit:  jmp _exit                   ; (main never returns)
