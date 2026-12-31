;
;  ls_c64.s - UQM64's loading message (C64FULLUQMPORT.md section 7.17):
;  a program that works for seconds with nothing to show says what it
;  does, so the player sees that the game has not crashed (ORBIT's
;  planet: "Going into orbit"; LANDER's world: "Launching the lander").
;  The loads between programs show it with the border instead (the
;  resident block's blink, game/res_c64.s fl_sector): a text in every
;  program cost too much RAM and disk.
;
;  void ls_show (void): the VIC's bank 0, text at $0400 with the
;  character ROM's lower case set (no RAM of its own), black.  Every
;  colour RAM cell is black but the message's, so whatever the screen's
;  RAM holds (LOWRAM, $0200-$06FF, and the C stack) does not show.  The
;  message is on row 19, within columns 8-32 ($0700-$0718): the C
;  stack's deepest bytes (game/stack_c64.s), which no program's calls
;  reach, above LOWRAM: it stays as it is while the program works (in
;  bank 3's RAM too) and loads, until the program sets up its own screen
;  (bm_init and the like: bank 3, all of the VIC's modes).  The program
;  must not blank the screen meanwhile.  The screen costs the CPU the
;  bad lines' cycles (about 5%) while it shows.
;
;  LSM_ORBIT or LSM_LANDER (an assembler define): the message.
;
        .export _ls_show

LS_LINE   = $0400 + 19 * 40         ; the message's row
LS_CLINE  = $D800 + 19 * 40
LS_GREY   = 15                      ; its colour (light grey)

; the screen codes of the ROM's lower case set (.strat gives the c64
; target's PETSCII: lower case $41-$5A, upper case $C1-$DA)
.macro lsmsg s
        .repeat .strlen (s), i
        .byte .strat (s, i) - $40 * (.strat (s, i) >= $41 && .strat (s, i) <= $5A) - $80 * (.strat (s, i) >= $C1)
        .endrepeat
.endmacro

        .rodata
ls_text:
.ifdef LSM_ORBIT
        lsmsg "Going into orbit"
.endif
.ifdef LSM_LANDER
        lsmsg "Launching the lander"
.endif
LS_LEN    = * - ls_text
LS_COL    = (41 - LS_LEN) / 2       ; (within columns 8-32)
        .assert LS_LEN > 0 && LS_LEN <= 25, error, "ls_c64.s: one message, 25 at most"

        .code
_ls_show:
        lda #$0B                    ; off while it changes
        sta $D011
        lda $01
        pha
        lda #$35                    ; the I/O in (the colour RAM)
        sta $01
        lda #0
        sta $D015                   ; no sprites
        sta $D020
        sta $D021
        tay
:       sta $D800,y                 ; every cell black
        sta $D900,y
        sta $DA00,y
        sta $DB00,y
        iny
        bne :-
        ldx #LS_LEN - 1
:       lda ls_text,x
        sta LS_LINE + LS_COL,x
        lda #LS_GREY
        sta LS_CLINE + LS_COL,x
        dex
        bpl :-
        lda $DD00                   ; the VIC's bank 0
        ora #3
        sta $DD00
        lda #$16                    ; the screen $0400, the ROM's lower
        sta $D018                   ; case set
        lda #$08                    ; 40 columns, hires
        sta $D016
        lda #$1B                    ; text, on
        sta $D011
        pla
        sta $01
        rts
