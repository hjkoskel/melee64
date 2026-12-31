;
;  dsave_c64.s - writing to the disk, for the COMM program's saved games
;  (game/save64.h): a file written from parts of memory, and a command
;  to the drive (scratch), each with the drive's status after.
;
;  As disk_c64.s's load: the raster IRQ stopped, zero page and
;  $0200-$03FF saved to SAVE (COMM's $C400) and cleared, the KERNAL
;  banked in (BASIC out: $A000-$BFFF is RAM, the resident block's game
;  state can be written from where it is), its vectors from its ROM.
;
;  A write or a scratch takes DOS buffers in the drive, where the fast
;  loader's drive code and its directory cache are (game/drive.s,
;  $0500-$09FF, put there by the boot with M-W and not allocated): so
;  when the boot put it there (res_state.fast), it is put there again
;  after each call, as the boot does (game/boot_c64.s upload), which
;  empties the cache (the directory changed).
;
;  ph_u8 __fastcall__ disk_write (const char *name, const disk_part *p):
;    the file name (PETSCII; a PRG with secondary address 1), its bytes
;    the parts' (address, length; a length of 0 ends the list) one
;    after the other; a part may be in the RAM under the KERNAL (each
;    byte is read with it out); then the 1581's track cache written to
;    the disk (flush, below).  Returns the drive's error number (0: OK),
;    or $FF if the drive did not answer.
;  ph_u8 __fastcall__ disk_cmd (const char *cmd):
;    the command ("" none) on channel 15, then the drive's error number
;    (0 OK, 1 files scratched, 62 file not found, ...).
;

        .export _disk_write, _disk_cmd
        .import popax, _disk_device

SAVE      = $C400                   ; (commrt64.h: the loader's save)
RES_STATE = $B680                   ; res64.h
RS_FAST   = 43                      ; offsetof (res_state, fast)
DRV_BASE  = $0500                   ; game/drive.s

SETMSG  = $FF90
READST  = $FFB7
SETLFS  = $FFBA
SETNAM  = $FFBD
OPEN    = $FFC0
CLOSE   = $FFC3
CHKIN   = $FFC6
CHKOUT  = $FFC9
CLRCHN  = $FFCC
CHRIN   = $FFCF
CHROUT  = $FFD2
LISTEN  = $FFB1
SECOND  = $FF93
CIOUT   = $FFA8
UNLSN   = $FFAE

; free while the KERNAL is in (the game's zero page is saved)
src     = $FB                       ; the part's bytes; the upload's
lst     = $FD                       ; the parts' list; the drive address

        .bss
dw_name:    .res 2
dw_len:     .res 1
dw_parts:   .res 2
dw_cnt:     .res 2
dw_err:     .res 1
dw_fast:    .res 1
dw_chunks:  .res 1

        .code
; the name at A/X: its address and length
setname:
        sta dw_name
        stx dw_name+1
        sta src
        stx src+1
        ldy #0
:       lda (src),y
        beq :+
        iny
        bne :-
:       sty dw_len
        rts

; ph_u8 __fastcall__ disk_cmd (const char *cmd)
_disk_cmd:
        jsr setname
        jsr kin
        jsr status
        jmp kout

; ph_u8 __fastcall__ disk_write (const char *name, const disk_part *p)
_disk_write:
        sta dw_parts
        stx dw_parts+1
        jsr popax
        jsr setname
        jsr kin
        lda #$FF
        sta dw_err
        lda dw_len
        ldx dw_name
        ldy dw_name+1
        jsr SETNAM
        lda #2
        ldx _disk_device
        ldy #1                      ; secondary address 1: a PRG to write
        jsr SETLFS
        jsr OPEN
        bcc :+
        jmp kout
:
        ldx #2
        jsr CHKOUT
        bcs @close
        lda dw_parts
        sta lst
        lda dw_parts+1
        sta lst+1
@part:  ldy #0
        lda (lst),y
        sta src
        iny
        lda (lst),y
        sta src+1
        iny
        lda (lst),y
        sta dw_cnt
        iny
        lda (lst),y
        sta dw_cnt+1
        ora dw_cnt
        beq @close
@byte:  ldy #0
        ldx #$35                    ; (the RAM under the KERNAL too:
        stx $01                     ; interrupts are off, kin)
        lda (src),y
        ldx #$36
        stx $01
        jsr CHROUT
        inc src
        bne :+
        inc src+1
:       lda dw_cnt
        bne :+
        dec dw_cnt+1
:       dec dw_cnt
        lda dw_cnt
        ora dw_cnt+1
        bne @byte
        lda lst
        clc
        adc #4
        sta lst
        bcc @part
        inc lst+1
        bne @part
@close: jsr CLRCHN
        lda #2
        jsr CLOSE
        lda #0                      ; the status: no command
        sta dw_len
        jsr status
        lda dw_err                  ; written: the 1581's track cache
        cmp #2                      ; to the disk now (flush), before
        bcs @out                    ; the game asks for another disk
        lda #<flush
        sta dw_name
        lda #>flush
        sta dw_name+1
        lda #flush_end - flush
        sta dw_len
        jsr status
@out:   jmp kout

; "U0" and the burst command $1C (the 1581's ROM, $BF02: the track
; cache written back if it holds changes, done before the drive answers;
; the cache is otherwise written only when another track is read or the
; drive has idled a while, so a disk swapped at once lost the last
; writes: the slot list's file left open, 0 blocks).  Its burst status
; byte waits for the fast serial's clock, which never comes: the
; status's TALK (ATN) ends that wait, as the ROM allows (LBF87).
flush:  .byte $55, $30, $1C          ; "U0" (ASCII: ca65 would make "U" PETSCII $D5)
flush_end:

; the command channel opened with dw_name (dw_len), the status read
; into dw_err (its two digits), closed
status: lda #$FF
        sta dw_err
        lda dw_len
        ldx dw_name
        ldy dw_name+1
        jsr SETNAM
        lda #15
        ldx _disk_device
        ldy #15
        jsr SETLFS
        jsr OPEN
        bcs @out
        ldx #15
        jsr CHKIN
        bcs @close
        jsr CHRIN                   ; the tens ("00, OK,00,00")
        and #$0F
        sta dw_err
        asl a
        asl a
        adc dw_err
        asl a
        sta dw_err
        jsr CHRIN
        and #$0F
        clc
        adc dw_err
        sta dw_err
        ldx #40                     ; the rest of the line
:       jsr READST
        bne @close
        jsr CHRIN
        cmp #13
        beq @close
        dex
        bne :-
@close: jsr CLRCHN
        lda #15
        jsr CLOSE
@out:   rts                         ; (no answer at all: dw_err $FF)

; the KERNAL in, the game's memory saved (disk_c64.s)
kin:    lda RES_STATE + RS_FAST
        sta dw_fast
        sei
        lda #0                      ; raster IRQ off
        sta $D01A
        lda #$FF
        sta $D019
        ldx #2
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
        lda #0
:       sta $0200,x
        sta $0300,x
        inx
        bne :-
        ldx #$90
:       sta $00,x
        inx
        bne :-
        lda #$36                    ; KERNAL + I/O in, BASIC out
        sta $01
        ldy #$1F                    ; its vectors from its ROM table
:       lda $FD30,y
        sta $0314,y
        dey
        bpl :-
        lda #0
        sta $90
        sta $98
        jmp SETMSG

; the drive code again (if the boot put it there), the game's memory
; back, the KERNAL out; A: dw_err
kout:   lda dw_fast
        beq @back
        jsr upload
        lda #1
        sta RES_STATE + RS_FAST
@back:  sei
        lda #$35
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
        lda dw_err
        ldx #0
        rts

; the drive code to DRV_BASE, M-W commands of 32 bytes (boot_c64.s)
upload: lda #<drv_bin
        sta src
        lda #>drv_bin
        sta src+1
        lda #<DRV_BASE
        sta lst
        lda #>DRV_BASE
        sta lst+1
        lda #DRV_CHUNKS
        sta dw_chunks
@chunk: lda #0
        sta $90
        lda _disk_device
        jsr LISTEN
        lda #$6F
        jsr SECOND
        lda #$4D                    ; "M-W" (ASCII)
        jsr CIOUT
        lda #$2D
        jsr CIOUT
        lda #$57
        jsr CIOUT
        lda lst
        jsr CIOUT
        lda lst+1
        jsr CIOUT
        lda #32
        jsr CIOUT
        ldy #0
:       lda (src),y
        jsr CIOUT
        iny
        cpy #32
        bne :-
        jsr UNLSN
        lda src
        clc
        adc #32
        sta src
        bcc :+
        inc src+1
:       lda lst
        clc
        adc #32
        sta lst
        bcc :+
        inc lst+1
:       dec dw_chunks
        bne @chunk
        rts

drv_bin:
        .incbin "drive81.bin"       ; (UQM64's disks are D81s)
drv_bin_end:
DRV_CHUNKS = (drv_bin_end - drv_bin + 31) / 32
        .assert DRV_BASE + DRV_CHUNKS * 32 <= $0740, error, "the drive code over $0740 (its cache)"
