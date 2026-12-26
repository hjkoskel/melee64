;
;  ctext_c64.s - the dialogue's tokens expanded (tools/mktext.py: byte
;  pair coding; the dictionary data/commdict64.h, main_comm.c's): a
;  code c with comm_dict_a[c] != 0 is the pair a, b (each a code again,
;  b may be a phrase's 0); ESC (a 0, b 1) is the next byte itself; any
;  other code is itself.
;
;  void __fastcall__ comm_expand (ph_u8 *dst, const ph_u8 *src,
;                                 const ph_u8 *end);
;      the tokens src .. end - 1 to dst (the player part, expanded over
;      its own room as the overlay loads: mktext.py makes the room)
;  void __fastcall__ comm_phrase (ph_u8 *dst, const ph_u8 *src);
;      the phrase at src (a bank in the RAM under the I/O, read with the
;      I/O out for each byte) to dst, until its 0
;
        .export _comm_expand, _comm_phrase
        .import _comm_dict_a, _comm_dict_b, popax
        .importzp ptr1, ptr2, ptr3, tmp1

src     = ptr1
dst     = ptr2
end     = ptr3
last    = tmp1

        .bss
mode:   .res 1                      ; bit 7: src is under the I/O

        .code
_comm_expand:
        sta end
        stx end+1
        jsr popax
        sta src
        stx src+1
        jsr popax
        sta dst
        stx dst+1
        lda #0
        sta mode
@loop:  lda src
        cmp end
        bne @go
        lda src+1
        cmp end+1
        beq @done
@go:    jsr get
        jsr top
        jmp @loop
@done:  rts

_comm_phrase:
        sta src
        stx src+1
        jsr popax
        sta dst
        stx dst+1
        lda #$80
        sta mode
@loop:  jsr get
        jsr top
        lda last
        bne @loop
        rts

; A = the next byte at src
get:    ldy #0
        bit mode
        bpl @plain
        sei
        lda #$34                    ; RAM everywhere (irq_c64.s: $35)
        sta $01
        lda (src),y
        ldx #$35
        stx $01
        cli
        jmp @next
@plain: lda (src),y
@next:  inc src
        bne :+
        inc src+1
:       rts

; the code in A, read at the top: ESC takes the next byte
top:    tax
        lda _comm_dict_a,x
        bne pair
        lda _comm_dict_b,x
        beq lit
        jsr get                     ; ESC
        tax
lit:    txa
        ldy #0
        sta (dst),y
        sta last
        inc dst
        bne :+
        inc dst+1
:       rts

; the code in X (a pair's part: never ESC)
sym:    lda _comm_dict_a,x
        beq lit
pair:   tay                         ; A = its first
        lda _comm_dict_b,x
        pha
        tya
        tax
        jsr sym
        pla
        tax
        jmp sym
