;
;  unpack.inc - the unpacker of tools/pack.py's format (described there),
;  shared by the self-unpacking programs (tools/unpack_c64.s) and the
;  resident block's mode switch (game/res_c64.s).
;
;  The includer defines the zero page src, dst, cp, lenlo, lenhi and
;  bitbuf, sets src (packed data) and dst (output) and jumps to `unpack`.
;  At the end marker the unpacker goes on after the include (unp_done).  Y is 0
;  outside the copy loops (the bit reads use (src),y).
;
;  With UNP_STREAM defined the input may still be coming in: before it
;  reads from src it calls the includer's unp_need1 (one byte) or
;  unp_needn (lenhi * 256 + lenlo bytes), which return once they are
;  there (X, Y kept).
;
;  With UNP_SEGS defined the stream may have more segments (tools/pack.py
;  --hi): the marker gamma(257) in place of the end's gamma(256), then a
;  whole byte, the page the next segment goes to, unpacked from there with
;  no bits left over and its own history.
;
.macro GETBIT                       ; the next bit to C
        asl bitbuf
        bne :+
        jsr reload
:
.endmacro

; copy lenhi * 256 + lenlo bytes from (cp) to (dst), upward one by one
; (a match may overlap what it writes), advancing both
copy:   ldx lenhi
        beq @rest
@page:  lda (cp),y
        sta (dst),y
        iny
        bne @page
        inc cp+1
        inc dst+1
        dex
        bne @page
@rest:  lda lenlo
        beq @out
@byte:  lda (cp),y
        sta (dst),y
        iny
        cpy lenlo
        bne @byte
        tya
        clc
        adc cp
        sta cp
        bcc :+
        inc cp+1
:       tya
        clc
        adc dst
        sta dst
        bcc @out
        inc dst+1
@out:   rts

; a gamma code to lenlo / lenhi
gamma:  ldx #0
        stx lenhi
        inx
        stx lenlo
        dex
@zero:  GETBIT                      ; the zeros before the leading 1
        bcs @ones
        inx
        bne @zero
@ones:  cpx #0
        beq @out
@bit:   GETBIT
        rol lenlo
        rol lenhi
        dex
        bne @bit
@out:   rts

; the next bit byte (GETBIT's), its top bit to C
reload:
.ifdef UNP_STREAM
        jsr unp_need1
.endif
        lda (src),y
        inc src
        bne :+
        inc src+1
:       sec
        rol a
        sta bitbuf
        rts

unpack: lda #$80                    ; no bits yet
        sta bitbuf
next:   ldy #0
        GETBIT
        bcs match
        jsr gamma                   ; literal run: its length, 1..256
.ifdef UNP_STREAM
        jsr unp_needn
.endif
        lda src                     ; copied from the stream itself
        sta cp
        lda src+1
        sta cp+1
        jsr copy
        lda cp
        sta src
        lda cp+1
        sta src+1                   ; (never 0)
        bne next

match:  jsr gamma                   ; offset high byte + 1 (256: the end)
        lda lenhi
.ifdef UNP_SEGS
        beq @off
        lda lenlo                   ; 256: the end; 257: the next segment
        beq unp_done
.ifdef UNP_STREAM
        jsr unp_need1
.endif
        lda (src),y                 ; its page (Y = 0)
        sta dst+1
        sty dst
        inc src
        bne :+
        inc src+1
:       jmp unpack
@off:
.else
        bne unp_done
.endif
        ldx lenlo
        dex
        stx cp+1                    ; (the high byte, for now)
.ifdef UNP_STREAM
        jsr unp_need1
.endif
        lda (src),y                 ; offset low byte
        inc src
        bne :+
        inc src+1
:       eor #$FF                    ; cp = dst - (hi * 256 + lo) - 1:
        clc                         ; dst + (255 - lo), its carry the
        adc dst                     ; borrow of dst - lo - 1
        sta cp
        lda dst+1
        sbc cp+1
        sta cp+1
        jsr gamma                   ; length - 1
        inc lenlo
        bne :+
        inc lenhi
:
.ifdef UNP_SEGS
        lda #$35                    ; a match reads what it wrote, which
        sta $01                     ; above $E000 (--ent) is the RAM under
        jsr copy                    ; the KERNAL (IRQs are off; the
        lda #$36                    ; loader's $01 back after)
        sta $01
.else
        jsr copy
.endif
        lda dst+1                   ; (never 0)
        bne next
unp_done:                          ; the end: the includer's code goes on
