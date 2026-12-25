;
;  unlzb.inc - the unpacker of tools/lzb.py's byte format (described
;  there), UQM64's resident block's (game/res_c64.s; MELEE64's and the
;  self-unpacking programs keep game/unpack.inc's bit format).  About 35
;  cycles an output byte.
;
;  The includer defines the zero page src, dst, cp, lenlo, lenhi, lit and
;  tok, sets src (packed data) and dst (output), $01 to $35 (what a match
;  copies may be in the RAM under the KERNAL: a part for $E300,
;  tools/pack.py --ent; I/O stays in, the unpacker writes none of
;  $D000-$DFFF) and jumps to `unpack`.  At the end token the unpacker
;  goes on after the include (unp_done).
;
;  The input may still be coming in: each time src enters a page (and
;  at the start) the unpacker calls the includer's unp_page, which makes
;  sure the input is there up to 2 pages on (the longest token: 247
;  bytes) and may take more meanwhile.  unp_page keeps X and returns
;  Y = 0.
;
;  A token's bytes are read at (src),Y and src advanced after; its
;  literals and a short match are copied with one index for (src) or
;  (cp) and (dst), dst advanced once at the end (lzb.py keeps a token's
;  literals to 240: with a short match Y stays below 256).
;

unpack: jsr unp_page                ; (Y = 0: dst += 0)
unp_dadd:  tya                         ; dst += Y (a token's end)
        clc
        adc dst
        sta dst
        bcc next
        inc dst+1
next:   ldy #0
        lda (src),y                 ; O LLL MMMM
        sta tok
        and #$70
        beq @nolit
        cmp #$70
        beq @lext
        lsr
        lsr
        lsr
        lsr
        sta lit                     ; L (1..6)
        lda #1
        bne @lsrc                   ; (always)
@lext:  iny                         ; 7 + n (C set by the cmp)
        lda (src),y
        adc #6
        sta lit
        lda #2
@lsrc:  clc                         ; src past the token's head
        adc src
        sta src
        bcc :+
        inc src+1
        jsr unp_page
:       ldx lit
        ldy #0
@lit:   lda (src),y                 ; the literals
        sta (dst),y
        iny
        dex
        bne @lit
        lda tok                     ; Y = L: the match's head at (src),Y
        and #$0F                    ; and its bytes at (dst),Y on
        bne @match
        sty lit                     ; literals only: src, dst += L
        jsr advs
        ldy lit
        bne unp_dadd                   ; (always)

@nolit: inc src                     ; no literals: src past the token
        bne :+
        inc src+1
        jsr unp_page
:       lda tok
        and #$0F
        bne @match
        jmp @none
@match: sty lit                     ; (dst),lit on: the match's bytes
        tax                         ; MMMM
        lda (src),y                 ; the offset less 1, its low byte
        iny
        eor #$FF                    ; cp = dst - (hi * 256 + lo) - 1:
        clc                         ; dst + (255 - lo), its carry the
        adc dst                     ; borrow of dst - lo - 1 (the bytes
        sta cp                      ; at (dst),lit on: (cp),lit on)
        lda dst+1
        bit tok
        bmi @far
        sbc #0
@hi:    sta cp+1
        cpx #15
        bcs @long
        inx                         ; MMMM + 1
        tya                         ; src past the token
        clc
        adc src
        sta src
        bcc :+
        inc src+1
        jsr unp_page
:       ldy lit
@copy:  lda (cp),y                  ; the match: upward one by one (it
        sta (dst),y                 ; may overlap what it writes)
        iny
        dex
        bne @copy
        jmp unp_dadd

@far:   sbc (src),y                 ; its high byte
        iny
        jmp @hi

@long:  lda #0                      ; 16 + e, or (e = 255) a word
        sta lenhi
        lda (src),y
        iny
        cmp #255
        beq @word
        adc #16                     ; (C clear: e < 255)
        bcc @lset
        inc lenhi
        bcs @lset                   ; (always)
@word:  lda (src),y
        iny
        tax
        lda (src),y
        iny
        sta lenhi
        txa
@lset:  sta lenlo
        jsr advs                    ; src past the token
        ldy lit                     ; dst, cp += L: from (cp),0 to (dst),0
        ldx #dst
        jsr addy
        ldy lit
        ldx #cp
        jsr addy
        ldx lenhi                   ; lenhi pages, then lenlo bytes
        beq @rest
@page:  lda (cp),y
        sta (dst),y
        iny
        bne @page
        inc cp+1
        inc dst+1
        dex
        bne @page
@rest:  ldx lenlo
        beq @nx
        bne @copy                   ; (then dst += Y there)

@none:  lda tok                     ; no match, no literals: the end, or
        beq unp_done                ; a segment's end
        lda (src),y                 ; the next segment's page (Y = 0)
        sta dst+1
        sty dst
        iny
        jsr advs
@nx:    jmp next

; src += Y (entering a page: unp_page); then Y = 0
advs:   ldx #src
; (X) += Y; then Y = 0
addy:   tya
        clc
        adc 0,x
        sta 0,x
        bcc :+
        inc 1,x
        cpx #src
        beq unp_page                ; (its rts: Y = 0)
:       ldy #0
        rts
unp_done:                          ; the end: the includer's code goes on
