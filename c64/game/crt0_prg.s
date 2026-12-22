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
        lda #<(__MAIN_START__ + __MAIN_SIZE__)
        sta sp
        lda #>(__MAIN_START__ + __MAIN_SIZE__)
        sta sp+1
        jsr initlib                 ; constructors (stack_c64.s): first,
        jsr zerobss                 ; they are in ONCE, which BSS overlaps
        jsr callmain
_exit:  jmp _exit                   ; (main never returns)
