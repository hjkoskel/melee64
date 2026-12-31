;
;  boot_c64.s - the first file on the disk (LOAD"*",8 and RUN): it puts
;  the resident block in place and starts the first mode program
;  (game/res64.h, C64FULLUQMPORT.md §5).  Assembled with res.bin (the
;  resident code, game/res_c64.s) and FIRST_PRG (the PRG_ID_* to start).
;
;  UQM defined: UQM64's boot (resuqm.bin), else MELEE64's (res.bin).
;  Assembled for the drive its disk goes in (DRIVE: 1541 for a D64, 1581
;  for a D81): with that drive (its ROM's "1541" at $E5C4, or "1581" at
;  $A6E7) it puts the fast loader's drive code in it (drive.bin or
;  drive81.bin, game/drive.s) and sets res_state.fast; any other drive
;  loads with the KERNAL.
;
;  PAL only: on an NTSC machine it prints a message and stops (the game
;  is paced by a 50 Hz raster interrupt; MELEE64 section 3).
;
RES_BASE  = $B200                   ; res64.h
RES_STATE = $B680
RES_END   = $C000
RS_DEVICE = 2                       ; offsetof (res_state, device)
RS_NEXT   = 3                       ; offsetof (res_state, next)
RS_FAST   = 43                      ; offsetof (res_state, fast)
RES_MAGIC0 = $55
RES_MAGIC1 = $51
CHROUT    = $FFD2
LISTEN    = $FFB1
SECOND    = $FF93
CIOUT     = $FFA8
UNLSN     = $FFAE
TALK      = $FFB4
TKSA      = $FF96
ACPTR     = $FFA5
UNTLK     = $FFAB
STATUS    = $90
DRV_BASE  = $0500                   ; game/drive.s
.ifndef DRIVE
DRIVE = 1541
.endif

ptr     = $FB

        .segment "LOADADDR"
        .word $0801

        .code
        .word line_end, 10          ; 10 SYS 2061
        .byte $9E, "2061", 0
line_end:
        .word 0

start:  lda $02A6                   ; KERNAL: 1 on PAL, 0 on NTSC
        bne pal
        ldx #0
:       lda ntsc,x
        beq *
        jsr CHROUT
        inx
        bne :-

pal:    sei
        lda #$36                    ; BASIC out: RES_BASE.. is RAM to read
        sta $01                     ; too (the KERNAL stays)
        lda #<res_bin               ; the resident code to RES_BASE
        sta ptr
        lda #>res_bin
        sta ptr+1
        lda #<RES_BASE
        sta ptr+2
        lda #>RES_BASE
        sta ptr+3
        ldx #RES_PAGES
        ldy #0
:       lda (ptr),y
        sta (ptr+2),y
        iny
        bne :-
        inc ptr+1
        inc ptr+3
        dex
        bne :-
        lda #0                      ; the state cleared: the rest of
        ldy #<-RES_STATE            ; RES_STATE's page (its first part is
:       dey                         ; the resident code's) ...
        sta RES_STATE,y
        bne :-
        lda #>RES_STATE + 1         ; ... then the pages to RES_END (ptr+2
        sta ptr+3                   ; is 0, RES_BASE's low byte)
        ldx #>(RES_END - RES_STATE)
        tya
:       sta (ptr+2),y
        iny
        bne :-
        inc ptr+3
        dex
        bne :-
        .assert <RES_BASE = 0 && <RES_END = 0, error, "page-aligned"
        lda #RES_MAGIC0
        sta RES_STATE
        lda #RES_MAGIC1
        sta RES_STATE + 1
        lda $BA                     ; the drive we came from
        cmp #8
        bcs :+
        lda #8
:       sta RES_STATE + RS_DEVICE
        lda #FIRST_PRG
        sta RES_STATE + RS_NEXT
        jsr detect                  ; the DRIVE: the fast loader
        bcs :+
        jsr upload
        lda #1
        sta RES_STATE + RS_FAST
:
        jmp RES_BASE                ; res_switch

; open the command channel of the drive for a command: C set if there
; is no such device
cmdopen:
        lda #0
        sta STATUS
        lda RES_STATE + RS_DEVICE
        jsr LISTEN
        lda #$6F
        jsr SECOND
        lda STATUS
        bmi :+
        clc
        rts
:       jsr UNLSN
        sec
        rts

; C clear: the drive is the DRIVE (M-R of 2 bytes of its ROM: "54" of
; "1541" at $E5C5, "58" of "1581" at $A6E8)
detect: jsr cmdopen
        bcs @no
        ldx #0
:       lda mr_cmd,x
        jsr CIOUT
        inx
        cpx #6
        bne :-
        jsr UNLSN
        lda RES_STATE + RS_DEVICE
        jsr TALK
        lda #$6F
        jsr TKSA
        jsr ACPTR
        sta ptr
        jsr ACPTR
        sta ptr+1
        jsr UNTLK
        lda STATUS
        and #$83                    ; a time-out or no device
        bne @no
        lda ptr
        cmp #$35                    ; "5"
        bne @no
        lda ptr+1
        cmp mr_cmd + 6              ; "4" or "8"
        bne @no
        clc
        rts
@no:    sec
        rts

; the drive code to DRV_BASE, DRV_CHUNKS M-W commands of 32 bytes
upload: lda #<drv_bin
        sta ptr
        lda #>drv_bin
        sta ptr+1
        lda #DRV_CHUNKS
        sta ptr+4
        lda #<DRV_BASE
        sta ptr+2
        lda #>DRV_BASE
        sta ptr+3
@chunk: jsr cmdopen
        lda #$4D                    ; "M-W" (ASCII)
        jsr CIOUT
        lda #$2D
        jsr CIOUT
        lda #$57
        jsr CIOUT
        lda ptr+2
        jsr CIOUT
        lda ptr+3
        jsr CIOUT
        lda #32
        jsr CIOUT
        ldy #0
:       lda (ptr),y
        jsr CIOUT
        iny
        cpy #32
        bne :-
        jsr UNLSN
        lda ptr
        clc
        adc #32
        sta ptr
        bcc :+
        inc ptr+1
:       lda ptr+2
        clc
        adc #32
        sta ptr+2
        bcc :+
        inc ptr+3
:       dec ptr+4
        bne @chunk
        rts

mr_cmd:                             ; "M-R" of 2 bytes, then the 2nd
.if DRIVE = 1581
        .byte $4D, $2D, $52, $E8, $A6, 2, $38    ; $A6E8: "58"
.else
        .byte $4D, $2D, $52, $C5, $E5, 2, $34    ; $E5C5: "54"
.endif

ntsc:   .byte 13, "THIS GAME NEEDS A PAL C64", 13
        .byte "(NTSC IS NOT SUPPORTED)", 13, 0

drv_bin:
.if DRIVE = 1581
        .incbin "drive81.bin"
.else
        .incbin "drive.bin"
.endif
drv_bin_end:
DRV_CHUNKS = (drv_bin_end - drv_bin + 31) / 32
.if DRIVE = 1581
        .assert DRV_BASE + DRV_CHUNKS * 32 <= $07A0, error, "the drive code over $07A0 (its cache)"
.else
        .assert DRV_BASE + DRV_CHUNKS * 32 <= $0700, error, "the drive code over $0700"
.endif
        ; (the last chunk sends what follows too: harmless, not padded)

res_bin:
.ifdef UQM
        .incbin "resuqm.bin"                ; (all the programs' names)
.else
        .incbin "res.bin"                   ; (MELEE64's 2)
.endif
res_bin_end:
        .assert res_bin_end - res_bin <= RES_STATE - RES_BASE, error, "res.bin over RES_STATE"
RES_PAGES = (res_bin_end - res_bin + 255) / 256
        ; (whole pages are copied: what follows the file too, harmless,
        ; not padded)
