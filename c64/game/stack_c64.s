;
;  stack_c64.s - put the cc65 C (argument) stack at $0700-$07FF.
;
;  That is the end of the KERNAL's text screen, unused here (the VIC shows
;  bank 3, render64.h), so the 1 KB the stock layout reserves below
;  __HIMEM__ goes to the program instead (melee64.cfg: __STACKSIZE__ = 0).
;  256 bytes is plenty: the deepest use measured in the benchmark battle
;  is 70 bytes (the page is pre-filled with $A5 to measure it).  A
;  constructor runs from the cc65 start-up code before main() is called,
;  while nothing is on the C stack yet.
;
        .constructor set_c_stack
        .importzp sp

STACK_TOP = $0800

        .segment "ONCE"
set_c_stack:
        lda #$A5                ; fill pattern: shows the stack depth used
        ldx #0
:       sta $0700,x
        inx
        bne :-
        lda #<STACK_TOP
        sta sp
        lda #>STACK_TOP
        sta sp+1
        rts
