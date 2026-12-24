;
;  res_c64.s - the resident block's code (game/res64.h): it stays at
;  RES_BASE while the mode programs come and go (C64FULLUQMPORT.md §5).
;  Linked alone with res.cfg into res.bin, which the boot program
;  (game/boot_c64.s) copies to RES_BASE.
;
;  res_switch (RES_BASE + 0): start program g_res.next.
;    1. Stop the machine: interrupts, sprites, the SID.  The screen the
;       program left stays on show (it is in VIC bank 3, above $C000,
;       which no program file reaches).
;    2. Bank the KERNAL in and make its work area sane: $0200-$03FF
;       cleared (the programs keep data there; the serial code waits
;       forever on stray RS-232 flags at $02A1, see disk_c64.s), its
;       vectors restored.
;    3. LOAD the program's file (tools/pack.py --stream RES_BASE) to its
;       own address: it must end exactly at RES_BASE.  An error, or a
;       file that ends elsewhere, flashes the border until fire (either
;       joystick) or SPACE, then the load is tried again (another disk
;       may be in the drive meanwhile).
;    4. Unpack it in place to $0801 (game/unpack.inc) and jump to its
;       entry (game/crt0_prg.s), with the stack reset.
;
;  res_load (RES_BASE + 3): the KERNAL's LOAD (same arguments: SETNAM,
;  SETLFS before, A = 0, X/Y the address for secondary address 0; same
;  results), through the fast loader when the boot program found a 1541
;  or a 1581 (res_state.fast, game/drive.s), else the KERNAL's own.  The
;  KERNAL must be banked in (disk_c64.s does it for the battle's ship
;  files).
;
;  Zero page: only while switching (the old program is gone) or loading
;  (disk_c64.s saves the zero page around it): $02-$0B and $F7-$FE (the
;  unpacker's, as the self-unpacking programs use, tools/unpack_c64.s).
;
        .export res_switch, res_load

RES_BASE  = $B200                   ; res64.h
RES_STATE = $B680
RS_DEVICE = 2                       ; offsetof (res_state, device)
RS_NEXT   = 3                       ; offsetof (res_state, next)
RS_PREV   = 4                       ; offsetof (res_state, prev)
RS_SWITCHES = 5                     ; offsetof (res_state, switches)
RS_SW_TIME = 6                      ; offsetof (res_state, sw_time)
RS_FAST   = 43                      ; offsetof (res_state, fast)
PRG_ID_COUNT = 9                    ; res64.h
.ifndef RES_PRGS                    ; the programs named here: MELEE64's
RES_PRGS = PRG_ID_COUNT             ; res.bin has its 2 (melee, battle),
.endif                              ; UQM64's resuqm.bin all

src     = $FB                       ; packed data to read
dst     = $FD                       ; program to write
cp      = $F9                       ; the source of a copy
lenlo   = $F7
lenhi   = $F8
bitbuf  = $02
; the fast loader's: free while switching (the old program is gone) and
; while loading (disk_c64.s saves the zero page)
fptr    = $03                       ; where the next byte goes
facc    = $05                       ; rbyte's bits so far
fhdr    = $06                       ; load address bytes still to come
faon    = $07                       ; $DD00 with ATN low / high
faoff   = $08
feof    = $09                       ; 1: the whole file is there
fstart  = $0A                       ; the load address (secondary 1)

RESTOR  = $FD15
SETMSG  = $FF90
SETLFS  = $FFBA
SETNAM  = $FFBD
LOAD    = $FFD5
LISTEN  = $FFB1
SECOND  = $FF93
CIOUT   = $FFA8
UNLSN   = $FFAE
TALK    = $FFB4
TKSA    = $FF96
ACPTR   = $FFA5
UNTLK   = $FFAB
K_LEN   = $B7                       ; SETNAM's length, SETLFS's secondary
K_SA    = $B9                       ; address and device, SETNAM's name
K_DEV   = $BA
K_NAME  = $BB
K_ADDR  = $C3                       ; LOAD's X/Y
FL_ENTRY = $0500                    ; game/drive.s
FL_SIG   = $0503
FL_NAME  = $0505

        .code
        jmp res_switch              ; RES_JMP_SWITCH
        jmp res_load                ; RES_JMP_LOAD

res_switch:
        sei
        cld
        ldx #$FF
        txs
        lda #$7F                    ; CIA interrupts off (the digis' NMI)
        sta $DC0D
        sta $DD0D
        lda $DC0D
        lda $DD0D
        lda #0
        sta $D01A                   ; raster IRQ off
        sta $D015                   ; sprites off
        lda #$0B                    ; the screen blank: no bad lines while
        sta $D011                   ; loading (each program turns it on)
        lda #$FF
        sta $D019
        sta $DD04                   ; CIA #2 timers A + B (B counting the
        sta $DD05                   ; underflows of A) time the switch
        sta $DD06                   ; (RS_SW_TIME); the KERNAL's serial
        sta $DD07                   ; code uses CIA #1 only
        lda #$51
        sta $DD0F
        lda #$11
        sta $DD0E
        inc RES_STATE + RS_SWITCHES
        lda #0                      ; the SID silent
        ldx #$18
:       sta $D400,x
        dex
        bpl :-
        lda #$36                    ; KERNAL + I/O in, BASIC out
        sta $01
        lda #0                      ; the KERNAL's variables cleared, $90-
        ldx #$90                    ; $FF and $0200-$03FF: the old
:       sta $00,x                   ; program's values there wedge the
        inx                         ; serial bus ($94 bit 7: LISTEN first
        bne :-                      ; sends a byte "still waiting"; $91
:       sta $0200,x                 ; $7F: STOP pressed).  (This order:
        sta $0300,x                 ; MELEE64's boot packs to 7 blocks,
        inx                         ; its disk has no block free)
        bne :-
        jsr RESTOR

load:   ldx #$FF                    ; (again after an error)
        txs
        lda #0
        sta $90                     ; status
        sta $98                     ; no open files
        sta feof
        jsr SETMSG                  ; no "SEARCHING / LOADING"
        ldx RES_STATE + RS_NEXT
        cpx #RES_PRGS
        bcc :+
        ldx #0                      ; (no such program: the first one)
        stx RES_STATE + RS_NEXT
:       lda name_len,x
        ldy name_hi,x
        pha
        lda name_lo,x
        tax
        pla
        jsr SETNAM
        lda #1
        ldx RES_STATE + RS_DEVICE
        ldy #1                      ; to the file's own address
        jsr SETLFS
        lda RES_STATE + RS_FAST
        beq @kernal
        jsr fl_open                 ; the fast loader: the first sector,
        bcs @kernal                 ; then unpack while the rest comes
        jsr fl_sector               ; (UNP_STREAM)
        bcs @fail
        lda feof
        beq @unp
@fail:  jmp error
@kernal:
        lda #0                      ; load, not verify
        jsr LOAD
        bcs @fail
        cpx #<RES_BASE              ; it must end at RES_BASE
        bne @fail
        cpy #>RES_BASE
        bne @fail
        stx fptr                    ; all of it is there
        sty fptr + 1
        inc feof
        lda RES_BASE - 2            ; L, the start (tools/pack.py)
        sta fstart
        lda RES_BASE - 1
        sta fstart + 1
@unp:   sei
        ldy #0                      ; L: the entry, then the packed data
        lda (fstart),y
        sta entry
        iny
        lda (fstart),y
        sta entry+1
        lda fstart
        clc
        adc #2
        sta src
        lda fstart + 1
        adc #0
        sta src+1
        lda #<$0801
        sta dst
        lda #>$0801
        sta dst+1
        jmp unpack

UNP_STREAM = 1
.if RES_PRGS = PRG_ID_COUNT         ; (UQM64: a program's part for $C000,
UNP_SEGS = 1                        ; crt0_prg.s IO_STAGE; MELEE64's block
.endif                              ; stays as small as its disk needs)
        .include "unpack.inc"
        ; (unp_done) the program is in place: the rest of the file (its
        ; last bytes, the end), then go
:       lda feof
        bne :+
        jsr fl_sector
        bcc :-
        jmp error
:       lda #0                      ; the time it took
        sta $DD0E
        sta $DD0F
        ldx #3
:       lda $DD04,x
        sta RES_STATE + RS_SW_TIME,x
        dex
        bpl :-
        ldx #$FF
        txs
entry = * + 1
        jmp $FFFF                   ; (self-modified: the entry)


; a load failed: flash the border until fire or SPACE, then load again
error:  sei
        lda $D020
        pha
@wait:  inc $D020
        ldx #0                      ; a little delay between the colours
        ldy #8
:       dex
        bne :-
        dey
        bne :-
        jsr pressed
        bne @wait
@rel:   jsr pressed                 ; until it is let go
        beq @rel
        pla
        sta $D020
        jmp load

; Z set if fire (joystick 1 or 2) or SPACE is down
pressed:
        lda #$7F                    ; keyboard column 7: SPACE is row 4
        sta $DC00
        lda $DC01
        and #$10
        beq @out
        lda #$FF                    ; no column: the joysticks alone
        sta $DC00
        lda $DC00
        and $DC01
        and #$10
@out:   rts

; ---------------------------------------------------------------------------
; the fast loader's C64 side (zero page above)

; res_load: LOAD (see the top), fast when it can be
res_load:
        stx fptr                    ; (secondary address 0: here)
        sty fptr + 1
        lda RES_STATE + RS_FAST
        beq @kernal
        lda #0
        sta feof
        jsr fl_open
        bcs @kernal
:       jsr fl_sector
        bcs @out                    ; (A = 4: file not found)
        lda feof
        beq :-
        ldx fptr
        ldy fptr + 1
        clc
@out:   rts
@kernal:
        lda #0
        ldx fptr
        ldy fptr + 1
        jmp LOAD

; start the file of SETNAM's name: C set if the drive code is gone (then
; RS_FAST is 0: the KERNAL from now on)
fl_open:
        lda K_DEV                   ; is the drive code still there?  (A
        jsr LISTEN                  ; KERNAL load, or a reset, puts DOS
        lda #$6F                    ; buffers over it.)  M-R its "FL"
        jsr SECOND
        ldx #0
:       lda mr_cmd,x
        jsr CIOUT
        inx
        cpx #6
        bne :-
        jsr UNLSN
        lda K_DEV
        jsr TALK
        lda #$6F
        jsr TKSA
        jsr ACPTR
        sta facc
        jsr ACPTR
        sta fhdr
        jsr UNTLK
        lda facc
        cmp #$46
        bne @gone
        lda fhdr
        cmp #$4C
        beq @there
@gone:  lda #0
        sta RES_STATE + RS_FAST
        sta $90
        sec
        rts
@there: lda K_DEV                   ; M-W the name (16 bytes, $A0-padded)
        jsr LISTEN
        lda #$6F
        jsr SECOND
        ldx #0
:       lda mw_cmd,x
        jsr CIOUT
        inx
        cpx #6
        bne :-
        ldy #0
@name:  lda #$A0
        cpy K_LEN
        bcs :+
        lda (K_NAME),y
:       jsr CIOUT
        iny
        cpy #16
        bne @name
        jsr UNLSN
        lda K_DEV                   ; M-E: the drive sends the file
        jsr LISTEN
        lda #$6F
        jsr SECOND
        ldx #0
:       lda me_cmd,x
        jsr CIOUT
        inx
        cpx #5
        bne :-
        jsr UNLSN
        sei
        lda $DD00                   ; (the VIC bank bits stay)
        and #$07
        sta faoff
        ora #$08                    ; ATN out
        sta faon
        lda #2
        sta fhdr
:       bit $DD00                   ; the drive busy (CLK low)
        bvs :-
        clc
        rts

; the next sector of the file to (fptr), acknowledged at once (the drive
; reads the one after meanwhile).  feof set at the end; C set on an
; error (A = 4).
fl_sector:
:       bit $DD00                   ; ready (CLK free)
        bvc :-
        jsr rbyte                   ; the count: 0 the end, $FF an error
        tax
        beq @end
        inx
        beq @err
        dex
@byte:  jsr rbyte
        ldy fhdr
        bne @hdr
        sta (fptr),y                ; (Y = 0)
        inc fptr
        bne @next
        inc fptr + 1
@next:  dex
        bne @byte
        lda faon                    ; acknowledge (ATN low: the drive goes
        sta $DD00                   ; busy within 13 cycles; ATN high 33
        ldy #5                      ; cycles later)
:       dey
        bne :-
        lda faoff
        sta $DD00
        clc
        rts
@hdr:   dec fhdr                    ; the load address: lo, then hi
        ldy K_SA
        beq @next                   ; (secondary address 0: X/Y's)
        ldy fhdr
        beq :+
        sta fptr
        sta fstart
        bne @next                   ; (Y = 1)
:       sta fptr + 1
        sta fstart + 1
        jmp @next
@end:   inc feof
        lda faoff                   ; (the drive lets the lines go)
        sta $DD00
        lda #$40                    ; status: the end of the file, as the
        sta $90                     ; KERNAL's
        clc
        rts
@err:   lda faoff
        sta $DD00
        lda #4                      ; "file not found"
        sec
        rts

; the unpacker's input as it comes (unpack.inc UNP_STREAM): wait until
; the next byte (unp_need1) or the next lenhi * 256 + lenlo bytes
; (unp_needn) from src are there.  X and Y kept.
unp_need1:
        lda src+1
        cmp fptr + 1
        bcc @ok
        bne @more
        lda src
        cmp fptr
        bcc @ok
@more:  jsr fl_more
        jmp unp_need1
@ok:    rts

unp_needn:
        lda src                     ; src + n <= fptr (cp: free here)
        clc
        adc lenlo
        sta cp
        lda src+1
        adc lenhi
        sta cp+1
        lda fptr
        cmp cp
        lda fptr + 1
        sbc cp+1
        bcs @ok
        jsr fl_more
        jmp unp_needn
@ok:    rts

fl_more:
        lda feof                    ; (the file ended too early)
        bne @bad
        txa
        pha
        tya
        pha
        jsr fl_sector
        bcs @bad
        pla
        tay
        pla
        tax
        rts
@bad:   jmp error


; a byte from the drive in A (X kept, Y not).  4 times: change ATN,
; read 2 bits 18 cycles later (the drive puts them out within 13 of the
; change), change ATN again 25 cycles after the last change.  Being late
; anywhere (a bad line) does no harm: the drive waits for each change
; and holds its bits until the next.  The cycles between a write to
; $DD00 and the next read of it are counted in brackets (the read is
; the 4th cycle of LDA abs: the instructions between take 14).
rbyte:  lda faon
        sta $DD00                   ; ATN low
        nop                         ; [14]
        nop
        nop
        nop
        nop
        nop
        nop
        lda $DD00                   ; bits 1-0 (inverted, in bits 7-6)
        ldy faoff
        sty $DD00                   ; ATN high
        and #$C0                    ; [2+2+2+3+2+3 = 14]
        lsr
        lsr
        sta facc
        nop
        bit facc
        lda $DD00                   ; bits 3-2
        ldy faon
        sty $DD00
        and #$C0                    ; [2+3+2+2+3+2 = 14]
        ora facc
        lsr
        lsr
        sta facc
        nop
        lda $DD00                   ; bits 5-4
        ldy faoff
        sty $DD00
        and #$C0                    ; [14]
        ora facc
        lsr
        lsr
        sta facc
        nop
        lda $DD00                   ; bits 7-6
        and #$C0
        ora facc
        eor #$FF
        rts

mw_cmd: .byte "m-w", <FL_NAME, >FL_NAME, 16
me_cmd: .byte "m-e", <FL_ENTRY, >FL_ENTRY
mr_cmd: .byte "m-r", <FL_SIG, >FL_SIG, 2

; the programs' file names, by PRG_ID_* (res64.h)
name_0: .byte "melee"
name_1: .byte "battle"
.if RES_PRGS > 2
name_2: .byte "starmap"
name_3: .byte "hyper"
name_4: .byte "solarsys"
name_5: .byte "orbit"
name_6: .byte "comm"
name_7: .byte "lander"
name_8: .byte "slides"
.endif
name_end:
.if RES_PRGS = 2
name_lo:  .byte <name_0, <name_1
name_hi:  .byte >name_0, >name_1
name_len: .byte name_1 - name_0, name_end - name_1
.elseif RES_PRGS = PRG_ID_COUNT
name_lo:  .byte <name_0, <name_1, <name_2, <name_3, <name_4, <name_5
          .byte <name_6, <name_7, <name_8
name_hi:  .byte >name_0, >name_1, >name_2, >name_3, >name_4, >name_5
          .byte >name_6, >name_7, >name_8
name_len: .byte name_1 - name_0, name_2 - name_1, name_3 - name_2
          .byte name_4 - name_3, name_5 - name_4, name_6 - name_5
          .byte name_7 - name_6, name_8 - name_7, name_end - name_8
.else
.error "RES_PRGS: 2 or PRG_ID_COUNT"
.endif

        .assert * <= RES_STATE, error, "the resident code is over RES_STATE"
