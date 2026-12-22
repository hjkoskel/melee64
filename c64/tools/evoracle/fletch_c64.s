;
;  fletch_c64.s - Fletcher-16 for the event oracle's C64 run (evc64.c):
;  the same sums as evhost.c, 20-odd cycles a byte instead of cc65's
;  hundred-odd.
;
;  void __fastcall__ ev_fletcher (const unsigned char *p, unsigned n);
;  updates ev_s1 / ev_s2 (mod 255 sums, 0..254).  n > 0.
;
        .include "zeropage.inc"
        .import popax
        .export _ev_fletcher, _ev_s1, _ev_s2

        .bss
_ev_s1: .res 1
_ev_s2: .res 1

        .code
_ev_fletcher:
        sta tmp1                ; n
        stx tmp2
        jsr popax
        sta ptr1
        stx ptr1+1
        ldy #0
@loop:  lda _ev_s1
        clc
        adc (ptr1),y
        bcs @sub1               ; > 255: subtract 255 = add 1
        cmp #255
        bcc @ok1
@sub1:  sbc #255                ; (carry set)
@ok1:   sta _ev_s1
        clc
        adc _ev_s2
        bcs @sub2
        cmp #255
        bcc @ok2
@sub2:  sbc #255
@ok2:   sta _ev_s2
        iny
        bne @next
        inc ptr1+1
@next:  lda tmp1
        bne @dec
        dec tmp2
@dec:   dec tmp1
        lda tmp1
        ora tmp2
        bne @loop
        rts
