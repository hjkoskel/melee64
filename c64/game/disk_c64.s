;
;  disk_c64.s - load a file with the KERNAL while the game runs with the
;  KERNAL banked out (race64.h code slots, the ships' sprites).
;
;  The game owns all of zero page and $0200-$03FF (cc65 and LOWBSS,
;  melee64.cfg), and runs its raster IRQ with the ROMs out.  For the load
;  it stops that IRQ, saves zero page and $0200-$03FF to the hidden
;  screen ($C400-$C6FF; the caller shows screen A and redraws all after),
;  banks the KERNAL in, restores its vectors (from its ROM table: not
;  RESTOR, which also writes them to the RAM under it) and loads with
;  messages off.  Then everything goes back.  Plain KERNAL LOAD: works
;  with any drive, and cartridge / JiffyDOS / SD2IEC fast loaders speed it
;  up on their own.  In a mode program (BATTLE: RESIDENT) it is the
;  resident block's LOAD (res_c64.s res_load): the fast loader with a
;  1541, else the KERNAL's.
;

        .export _disk_load, _disk_device, _disk_status

.ifdef DISK_SAVE
SAVE    = DISK_SAVE                 ; (HYPER: $C000, its screen, blank
.else                               ; while it loads; $C400 holds sprites)
SAVE    = $C400                     ; hidden screen B (render64.h)
.endif

SETMSG  = $FF90
SETLFS  = $FFBA
SETNAM  = $FFBD
.ifdef RESIDENT
RES_JMP_LOAD = $B203                ; res64.h (make chkasm checks it): the
LOAD    = RES_JMP_LOAD              ; KERNAL's LOAD, or the fast loader's
.else                               ; (a mode program, C64FULLUQMPORT.md
LOAD    = $FFD5                     ; section 5)
.endif

        .importzp ptr1
.ifdef MUS_MODE
        .import _mus_pause          ; music_c64.s
.endif
.ifndef NO_BATTLE
        .import _dig_stop           ; digi_c64.s
.endif

        .data
_disk_device:   .byte 8             ; main_c64.c: the boot drive ($BA)

        .bss
dl_name:    .res 2
dl_addr:    .res 2
dl_len:     .res 1
dl_err:     .res 1
_disk_status: .res 1                ; KERNAL status ($90) of the last load

        .code
; ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr):
; load file `name` (PETSCII, NUL-terminated) to addr, or to the address
; in its first two bytes if addr is 0.  Returns 0, or the KERNAL error
; (4 = file not found, 5 = device not present, ...).
        .import popax
_disk_load:
.ifndef NO_BATTLE
        pha
        txa
        pha
        jsr _dig_stop               ; no NMI while the KERNAL is in
        pla
        tax
        pla
.endif
        sta dl_addr
        stx dl_addr+1
.ifdef MUS_MODE
        lda #1                      ; the music paused: the IRQ stops
        jsr _mus_pause              ; (no note hangs while it loads)
.endif
        jsr popax
        sta dl_name
        stx dl_name+1
        sta ptr1
        stx ptr1+1
        ldy #0
:       lda (ptr1),y
        beq :+
        iny
        bne :-
:       sty dl_len

        sei
        lda #0                      ; raster IRQ off
        sta $D01A
        lda #$FF
        sta $D019
        ldx #2                      ; save zero page, $0200-$03FF
:       lda $00,x
        sta SAVE,x
        inx
        bne :-
:       lda $0200,x
        sta SAVE + $100,x
        lda $0300,x
        sta SAVE + $200,x
        inx
        bne :-
        lda #0                      ; then clear it: the KERNAL reads its
:       sta $0200,x                 ; variables there (in the game's data
        sta $0300,x                 ; meanwhile), e.g. the serial code
        inx                         ; waits while the RS-232 flags at
        bne :-                      ; $02A1 are set: forever
        ldx #$90                    ; and its zero page, $90-$FF (the
:       sta $00,x                   ; game's ptr2 at $94, C3PO, with bit 7
        inx                         ; set: LISTEN first sends a byte
        bne :-                      ; "still waiting", the bus is wedged)

        lda #$36                    ; KERNAL + I/O in, BASIC out
        sta $01
        ldy #$1F                    ; KERNAL vectors $0314-$0333, from
:       lda $FD30,y                 ; its ROM table: not RESTOR, whose
        sta $0314,y                 ; VECTOR stores each byte back to the
        dey                         ; table, into the RAM under the ROM
        bpl :-                      ; ($FD30-$FD4F: SOLARSYS's ENTRY)
        lda #0
        sta $90                     ; status
        sta $98                     ; no open files
        jsr SETMSG                  ; no "SEARCHING / LOADING"
        lda dl_len
        ldx dl_name
        ldy dl_name+1
        jsr SETNAM
        lda dl_addr                 ; SA 0: to addr, 1: the file's own
        ora dl_addr+1
        cmp #1
        lda #0
        rol a
        eor #1
        tay
        lda #1
        ldx _disk_device
        jsr SETLFS
.ifdef LD_BLINK
        lda $D020                   ; UQM64: the border as it was after
        pha                         ; the loading blink (res_c64.s)
.endif
        lda #0                      ; load, not verify
        ldx dl_addr
        ldy dl_addr+1
        jsr LOAD
        bcs :+
        lda #0
:       sta dl_err
        lda $90
        sta _disk_status
.ifdef LD_BLINK
        pla
        sta $D020
.endif

        sei
        lda #$35                    ; KERNAL out again (irq_c64.s)
        sta $01
        ldx #2
:       lda SAVE,x
        sta $00,x
        inx
        bne :-
:       lda SAVE + $100,x
        sta $0200,x
        lda SAVE + $200,x
        sta $0300,x
        inx
        bne :-
        lda #$FF
        sta $D019
        lda #1                      ; raster IRQ on
        sta $D01A
        cli
.ifdef MUS_MODE
        lda #0
        jsr _mus_pause
.endif
        lda dl_err
        ldx #0
        rts
