;
;  drive1541.s - the fast loader's drive side (1541), run in the drive at
;  $0500 (its buffers 2 and 3; buffer 4 at $0700 holds the BAM and is
;  left alone).  Linked with drive.cfg into drive.bin, which the boot
;  program (game/boot_c64.s) uploads once with M-W; the resident block
;  (game/res_c64.s) starts it per file: M-W of the file name to
;  FL_NAME, then M-E of $0500.  C64FULLUQMPORT.md section 4.
;
;  It finds the file in the directory and sends it, sector by sector, as
;  a count byte (1..254) and that many bytes (the first two of the file
;  are its load address); a count of 0 ends the file, $FF is an error
;  (no such file, or a sector that cannot be read).  Then it returns to
;  the DOS (RTS), which ends the M-E command.
;
;  Sectors are read with the DOS job queue (job 0, buffer $0300), with
;  the drive's interrupts on (the jobs run in its IRQ).  While a job runs
;  the drive holds CLK low (busy); it lets CLK go when the next byte is
;  ready.  Bytes go 2 bits at a time on CLK and DATA, clocked by the C64
;  on ATN: each change of ATN makes the drive put the next 2 bits out,
;  which stay until the next change.  So the C64 side may be late by
;  any amount (bad lines, interrupts); it reads a fixed time after it
;  changed ATN (res_c64.s rbyte: 18 cycles, the drive needs at most 13).
;  The drive's interrupts are off while it sends, and the ATN interrupt
;  is off throughout (the DOS would take ATN for a bus command); the
;  ATN acknowledge bit (ATNA) follows ATN, or the drive's hardware would
;  pull DATA.
;
;  2 bits p = b1 b0 go out as b1 on DATA ($1800 bit 1) and b0 on CLK
;  (bit 3), a 1 pulling the line low; the C64 reads them inverted in
;  bits 7 and 6 of $DD00.  A byte goes out as bits 1-0 (ATN low), 3-2
;  (ATN high), 5-4 (low), 7-6 (high).
;
VIA1_PB  = $1800                    ; serial bus
VIA1_PA  = $1801                    ; (reading it clears the ATN flag)
VIA1_IER = $180E
JOB0     = $00                      ; job of buffer 0, and its track and
JOB0_T   = $06                      ; sector
JOB0_S   = $07
BUF0     = $0300
HDR_ID   = $16                      ; the ID of the last header read
DISK_ID  = $12                      ; the ID the jobs expect
JOB_READ = $80
JOB_SEEK = $B0
OK       = 1
ID_MISMATCH = $0B                   ; (error 29)
BUSY     = $08                      ; CLK low, DATA free
ATNA     = $10                      ; ATN acknowledge (while ATN is low)
RETRIES  = 5

        .code
        jmp start                   ; M-E $0500
FL_SIG:  .byte $46, $4C            ; $0503 ("FL"): res_load checks it
FL_NAME: .res 16, $A0               ; $0505: the file name, $A0-padded

tmpb:   .byte 0
endy:   .byte 0
eoff:   .byte 0
tries:  .byte 0

start:  lda #$02                    ; the ATN interrupt off
        sta VIA1_IER
        lda #BUSY
        sta VIA1_PB
        lda #18                     ; the directory
        ldx #1
dir:    jsr readsec
        bcs fail
        ldx #0                      ; 8 entries of 32 bytes
@ent:   lda BUF0 + 2,x              ; a closed file (type bit 7)
        bpl @next
        stx eoff
        ldy #0
@cmp:   lda BUF0 + 5,x
        cmp FL_NAME,y
        bne @nomat
        inx
        iny
        cpy #16
        bne @cmp
        ldx eoff                    ; found: its first sector
        lda BUF0 + 3,x
        pha
        lda BUF0 + 4,x
        tax
        pla
        jmp file
@nomat: ldx eoff
@next:  txa
        clc
        adc #32
        tax
        bne @ent
        lda BUF0                    ; the next directory sector
        beq fail
        ldx BUF0 + 1
        jmp dir

fail:   lda #$FF                    ; error: count $FF
        jsr send1
        jmp exit

; send the file from track A, sector X
file:   jsr readsec
        bcs fail
        ldx #254                    ; bytes in this sector
        lda BUF0
        bne :+
        ldx BUF0 + 1                ; the last: up to the link's index
        dex
:       txa
        clc                         ; the index after the last byte
        adc #2                      ; (0 for a whole sector)
        sta endy
        txa
        jsr send1                   ; the count, then the bytes
        ldy #2
; Each pair goes out at most 13 cycles after the C64's ATN change (the
; loop polls every 7 cycles).  The C64 reads 18 cycles after its change
; and makes the next change at least 25 cycles after it, more after the
; last pair: enough for this loop to get the next value (the most: 18
; cycles, before pair 2; 21 from pair 3 to the next byte's pair 0).
@byte:  lda BUF0,y
        and #$0F
        tax
        lda tlo,x
:       bit VIA1_PB                 ; ATN low (bit 7 set)
        bpl :-
        sta VIA1_PB                 ; bits 1-0
        lda thi,x
:       bit VIA1_PB                 ; ATN high
        bmi :-
        sta VIA1_PB                 ; bits 3-2
        lda BUF0,y
        lsr
        lsr
        lsr
        lsr
        tax
        lda tlo,x
:       bit VIA1_PB
        bpl :-
        sta VIA1_PB                 ; bits 5-4
        lda thi,x
:       bit VIA1_PB
        bmi :-
        sta VIA1_PB                 ; bits 7-6
        iny
        cpy endy
        bne @byte
        jsr busy                    ; (the C64 acknowledges the last bits)
        lda BUF0
        beq done
        ldx BUF0 + 1
        jmp file
done:   lda #0                      ; the end: count 0
        jsr send1
exit:   lda #0                      ; all lines free, ATN interrupt back
        sta VIA1_PB
        lda VIA1_PA
        lda #$82
        sta VIA1_IER
        cli
        rts

; after a sector's last byte: the C64 acknowledges it (ATN low, then
; high, at least 26 cycles later): busy (CLK low) from the first change
; (within 13 cycles) on.  Until then the last bits stay out: the C64 may
; read them late (a bad line).
busy:
:       bit VIA1_PB                 ; ATN low
        bpl :-
        lda #BUSY | ATNA
        sta VIA1_PB
:       bit VIA1_PB                 ; ATN high
        bmi :-
        lda #BUSY
        sta VIA1_PB
        rts

; ready (CLK free), then send byte A: the first after a job
send1:  sta tmpb
        and #$0F
        tax
        lda #0
        sta VIA1_PB
        lda tlo,x
:       bit VIA1_PB
        bpl :-
        sta VIA1_PB
        lda thi,x
:       bit VIA1_PB
        bmi :-
        sta VIA1_PB
        lda tmpb
        lsr
        lsr
        lsr
        lsr
        tax
        lda tlo,x
:       bit VIA1_PB
        bpl :-
        sta VIA1_PB
        lda thi,x
:       bit VIA1_PB
        bmi :-
        sta VIA1_PB
        rts

; read track A, sector X into BUF0 (busy meanwhile); C set on an error.
; A disk with another ID (swapped): a seek takes its ID, then again.
readsec:
        sta JOB0_T
        stx JOB0_S
        lda #RETRIES
        sta tries
@again: lda #BUSY
        sta VIA1_PB
        lda #JOB_READ
        jsr job
        cmp #OK
        beq @ok
        cmp #ID_MISMATCH
        bne @retry
        lda #JOB_SEEK
        jsr job
        lda HDR_ID
        sta DISK_ID
        lda HDR_ID + 1
        sta DISK_ID + 1
@retry: dec tries
        bne @again
        sec
        rts
@ok:    clc
        rts

; run job A on buffer 0 (interrupts on while it runs): its result in A
job:    sta JOB0
        cli
:       lda JOB0
        bmi :-
        sei
        rts

; the $1800 values of 2 bits p (b1 -> DATA, bit 1; b0 -> CLK, bit 3):
; tlo[n] of n's bits 1-0 with ATNA (sent while ATN is low), thi[n] of
; its bits 3-2 without.  (Written out: ca65's .define with .repeat
; computed them wrong.)
tlo:    .byte $10, $18, $12, $1A, $10, $18, $12, $1A
        .byte $10, $18, $12, $1A, $10, $18, $12, $1A
thi:    .byte $00, $00, $00, $00, $08, $08, $08, $08
        .byte $02, $02, $02, $02, $0A, $0A, $0A, $0A

        .assert * <= $0700, error, "the drive code is over $0700 (the BAM)"
