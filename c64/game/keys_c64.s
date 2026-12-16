;
;  keys_c64.s - the keyboard for the menu (input64.h in_keys): cursor
;  keys (with SHIFT: up / left), RETURN and SPACE as IN_* bits; and
;  RUN/STOP, back to the menu from a battle (in_stop).
;
;  CIA #1: $DC00 (PA) selects keyboard columns (active low), $DC01 (PB)
;  reads the rows; joystick port 1 shares PB, so with any port-1 line
;  low (nothing selected) the keyboard is not read at all.  In assembler:
;  cc65's optimizer does not honour "volatile" (input_c64.c).
;
        .include "zeropage.inc"
        .export _in_keys, _in_stop

CIA_PA = $DC00
CIA_PB = $DC01

IN_UP    = $01
IN_DOWN  = $02
IN_LEFT  = $04
IN_RIGHT = $08
IN_FIRE  = $10

        .code
; A = PB with column mask A selected, inverted (1 = pressed)
col:    sta CIA_PA
        lda CIA_PB
        eor #$FF
        rts

_in_keys:
        lda #$FF                    ; nothing selected: port 1 idle?
        jsr col
        bne @none
        lda #$FD                    ; column 1: row 7 LEFT SHIFT
        jsr col
        and #$80
        sta tmp2
        lda #$BF                    ; column 6: row 4 RIGHT SHIFT
        jsr col
        and #$10
        ora tmp2
        sta tmp2                    ; non-zero: shifted
        lda #$7F                    ; column 7: row 4 SPACE
        jsr col
        and #$10                    ; (= IN_FIRE)
        sta tmp1
        lda #$FE                    ; column 0: row 1 RETURN, row 2
        jsr col                     ; CRSR LEFT/RIGHT, row 7 CRSR UP/DOWN
        tax
        and #$02
        beq :+
        lda #IN_FIRE
        ora tmp1
        sta tmp1
:       txa
        and #$80
        beq :+
        lda tmp2
        beq @dn
        lda #IN_UP
        bne @ud
@dn:    lda #IN_DOWN
@ud:    ora tmp1
        sta tmp1
:       txa
        and #$04
        beq :+
        lda tmp2
        beq @rt
        lda #IN_LEFT
        bne @lr
@rt:    lda #IN_RIGHT
@lr:    ora tmp1
        sta tmp1
:       lda #$FF                    ; deselect (joystick port 2 reads PA)
        sta CIA_PA
        lda tmp1
        ldx #0
        rts
@none:  lda #0
        tax
        rts

; unsigned char in_stop (void): 1 while RUN/STOP is held (column 7, row
; 7: PB7, which joystick port 1 does not use; joystick 2 low lines add
; columns 0-4, whose row 7 keys are CRSR DOWN, LEFT SHIFT, X, V, N)
_in_stop:
        lda #$7F
        jsr col
        ldx #$FF                    ; deselect (joystick port 2 reads PA)
        stx CIA_PA
        ldx #0
        asl a                       ; PB7 pressed -> C
        txa
        rol a
        rts
