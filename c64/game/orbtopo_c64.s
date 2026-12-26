;
;  orbtopo_c64.s - ORBIT's overlay orbtopo's row (game/orbtopo64.c take):
;
;  void __fastcall__ orb_pack (const ph_s8 *cells): the half row's 121
;      cells' levels (orb_level, 0 .. 2), 4 a byte, the first highest, at
;      orb_out (31 bytes, the last cell's alone); orb_out on past them.
;
        .export _orb_pack
        .import _orb_level, _orb_out

        .bss
oi:     .res 1                      ; the byte

        .code
_orb_pack:
        sta c0 + 1                  ; the cells into the reads
        sta c1 + 1
        sta c2 + 1
        sta c3 + 1
        sta c4 + 1
        stx c0 + 2
        stx c1 + 2
        stx c2 + 2
        stx c3 + 2
        stx c4 + 2
        lda _orb_out                ; ... the bytes' place into the writes
        sta st + 1
        sta st2 + 1
        lda _orb_out + 1
        sta st + 2
        sta st2 + 2
        lda #0
        sta oi
        tay
four:
c0:     ldx $FFFF,y
        lda _orb_level,x
        asl a
        asl a
        iny
c1:     ldx $FFFF,y
        ora _orb_level,x
        asl a
        asl a
        iny
c2:     ldx $FFFF,y
        ora _orb_level,x
        asl a
        asl a
        iny
c3:     ldx $FFFF,y
        ora _orb_level,x
        iny
        ldx oi
st:     sta $FFFF,x
        inc oi
        cpy #120
        bne four
c4:     ldx $FFFF,y                 ; cell 120: v << 6 (v 0 .. 2)
        lda _orb_level,x
        lsr a
        ror a
        ror a
        ldx oi
st2:    sta $FFFF,x
        clc
        lda _orb_out
        adc #31
        sta _orb_out
        bcc :+
        inc _orb_out + 1
:       rts
