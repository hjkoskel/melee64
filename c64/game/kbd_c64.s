;
;  kbd_c64.s - the whole keyboard, for the programs that need more than
;  the menu keys (keys_c64.s): the starmap, later name entry.
;
;  unsigned char kb_scan (void): the matrix code (column * 8 + row) of
;  the first key down other than the two SHIFTs, or $FF if none.  Not
;  while a joystick is in use: joystick port 2 shares the column lines
;  (CIA #1 PA) and port 1 the row lines (PB), and either makes keys
;  appear that are not pressed.
;  unsigned char kb_shift (void): a SHIFT key down (1) or not (0).
;
;  CIA #1 PA: output (input64.h in_init), PB: input.
;
        .include "zeropage.inc"
        .export _kb_scan, _kb_shift

CIA_PA = $DC00
CIA_PB = $DC01

        .code
_kb_scan:
        lda #$FF                    ; no column: port 1 idle?
        sta CIA_PA
        lda CIA_PB
        cmp #$FF
        bne @none
        lda CIA_PA                  ; port 2 idle?  (PA, output $FF,
        and #$1F                    ; reads low where the stick pulls)
        cmp #$1F
        bne @none
        ldx #0                      ; column
@col:   lda colsel,x
        sta CIA_PA
        lda CIA_PB
        eor #$FF
        and shiftmask,x             ; not the SHIFTs
        bne @found
        inx
        cpx #8
        bne @col
@none:  lda #$FF
        sta CIA_PA
        ldx #0
        lda #$FF
        rts
@found: ldy #$FF                    ; the lowest row set
@row:   iny
        lsr
        bcc @row
        stx tmp1
        tya
        sta tmp2
        lda #$FF
        sta CIA_PA
        lda tmp1                    ; column * 8 + row
        asl
        asl
        asl
        ora tmp2
        ldx #0
        rts

_kb_shift:
        lda #$FD                    ; column 1, row 7: LEFT SHIFT
        sta CIA_PA
        lda CIA_PB
        and #$80
        beq @yes
        lda #$BF                    ; column 6, row 4: RIGHT SHIFT
        sta CIA_PA
        lda CIA_PB
        and #$10
        beq @yes
        lda #$FF
        sta CIA_PA
        lda #0
        tax
        rts
@yes:   lda #$FF
        sta CIA_PA
        lda #1
        ldx #0
        rts

        .rodata
colsel:    .byte $FE, $FD, $FB, $F7, $EF, $DF, $BF, $7F
shiftmask: .byte $FF, $7F, $FF, $FF, $FF, $FF, $EF, $FF
