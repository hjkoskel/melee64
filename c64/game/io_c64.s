;
;  io_c64.s - reading the data in the RAM under the I/O (prg.cfg IODATA,
;  game/crt0_prg.s IO_STAGE): the interplanetary masks (data/ip64.h with
;  IP64_MASK_IO, game/ipdraw64.h), the planet data (game/plan64.c with
;  PLAN64_IO, game/sysgen64.h).  Interrupts are held off while the I/O
;  is out (the raster IRQ's handler writes the VIC).
;
;  IO_NO_MASK (ORBIT: no masks, its turning planet instead): the planet
;  data's alone.
;
        .export _io_byte, _io_copy
        .import popax
.ifndef IO_NO_MASK
        .export _ip_mask_row, _ip_mask_byte
        .import _ip_mask
.endif
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3

        .bss
row:    .res 8

        .code
.ifndef IO_NO_MASK
; const ph_u8 *__fastcall__ ip_mask_row (ph_u16 off): ip_mask[off ..
; off + 7] copied to row
_ip_mask_row:
        jsr at
        ldy #7
:       lda (ptr1),y
        sta row,y
        dey
        bpl :-
        jsr back
        lda #<row
        ldx #>row
        rts

; ph_u8 __fastcall__ ip_mask_byte (ph_u16 off): ip_mask[off]
_ip_mask_byte:
        jsr at
        ldy #0
        lda (ptr1),y
        tay
        jsr back
        tya
        ldx #0
        rts
.endif

; ph_u8 __fastcall__ io_byte (const void *p): *p
_io_byte:
        sta ptr1
        stx ptr1+1
        jsr out
        ldy #0
        lda (ptr1),y
        tay
        jsr back
        tya
        ldx #0
        rts

; void io_copy (void *d, const void *s, ph_u8 n): n (1..255) bytes
_io_copy:
        sta tmp3                    ; n
        jsr popax
        sta ptr1
        stx ptr1+1                  ; s
        jsr popax
        sta ptr2
        stx ptr2+1                  ; d
        jsr out
        ldy tmp3
:       dey
        lda (ptr1),y
        sta (ptr2),y
        tya
        bne :-
        jmp back

.ifndef IO_NO_MASK
; ptr1 = ip_mask + A/X; interrupts off, the I/O out (tmp1: as it was)
at:     clc
        adc #<_ip_mask
        sta ptr1
        txa
        adc #>_ip_mask
        sta ptr1+1
.endif
out:    php
        pla
        sta tmp2                    ; the flags
        sei
        lda $01
        sta tmp1
        lda #$34
        sta $01
        rts

back:   lda tmp1
        sta $01
        lda tmp2
        pha
        plp
        rts
