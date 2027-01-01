; reloc_c64.s - UQM64's campaign BATTLE (battlec, UQM_CAMP): a race's
; code file R<nn>A (linked for code slot 0, $E000) moved into slot 1
; ($EBC0) by its relocation table (tools/mkreloc.py: the game disk holds
; no R<nn>B; game/render64.c r64_load_ship).
;
; void __fastcall__ r64_reloc (const ph_u8 *table);
;
; The table: a byte an entry, type << 6 | gap (the bytes passed over
; since the last entry's end): 0 the byte + $C0, 1 the byte + $0B, 2 the
; byte + $0C, 3 the word + $0BC0; $3F 63 bytes passed alone; $FF the end.

        .export _r64_reloc
        .importzp ptr1, ptr2

RACE_SLOT1 = $EBC0                  ; race64.h (tools/chkasm.py)

_r64_reloc:
        sta ptr1
        stx ptr1+1
        lda #<RACE_SLOT1
        sta ptr2
        lda #>RACE_SLOT1
        sta ptr2+1
@next:  ldy #0
        lda (ptr1),y
        inc ptr1
        bne :+
        inc ptr1+1
:       cmp #$FF
        beq @done
        tax
        and #$3F                    ; the gap
        clc
        adc ptr2
        sta ptr2
        bcc :+
        inc ptr2+1
:       cpx #$3F
        beq @next                   ; 63 passed alone
        txa
        asl a                       ; C: bit 7, N: bit 6
        bmi @b6
        bcs @hi                     ; 2: + $0B + C = + $0C
        lda (ptr2),y                ; 0: + $C0 (C clear)
        adc #$C0
        sta (ptr2),y
        jmp @step
@b6:    bcs @word                   ; 3
@hi:    lda (ptr2),y                ; 1: + $0B (C clear)
        adc #$0B
        sta (ptr2),y
        jmp @step
@word:  clc
        lda (ptr2),y
        adc #<$0BC0
        sta (ptr2),y
        iny
        lda (ptr2),y
        adc #>$0BC0
        sta (ptr2),y
@step:  iny                         ; past the entry's byte(s)
        tya
        clc
        adc ptr2
        sta ptr2
        bcc @next
        inc ptr2+1
        bne @next                   ; (always)
@done:  rts
