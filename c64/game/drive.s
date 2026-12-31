;
;  drive.s - the fast loader's drive side, for a 1541 (DRIVE=1541:
;  drive.bin) or a 1581 (DRIVE=1581: drive81.bin).  It runs in the drive
;  at $0500, in buffers 2 and 3 of both (the DOS keeps the BAM higher
;  up: buffer 4 at $0700 of a 1541, $0A00-$0BFF of a 1581, where the
;  channels' buffers are $0700-$09FF and the track cache $0C00-$1FFF).
;  The boot program (game/boot_c64.s) tells the drives apart and uploads
;  the right one once with M-W; the resident block (game/res_c64.s)
;  starts it per file: M-W of the file name to FL_NAME, then M-E of
;  $0500.  C64FULLUQMPORT.md section 4.
;
;  It finds the file in the directory and sends it, sector by sector, as
;  a count byte (1..254) and that many bytes (the first two of the file
;  are its load address); a count of 0 ends the file, $FF is an error
;  (no such file, or a sector that cannot be read).  Then it returns to
;  the DOS (RTS), which ends the M-E command.
;
;  Sectors are read with the DOS job queue (job 0, buffer $0300), with
;  the drive's interrupts on (the jobs run in its IRQ; a 1581's run at
;  once, from a BRK: its ROM's $FF54).  While a job runs
;  the drive holds CLK low (busy); it lets CLK go when the next byte is
;  ready.  Bytes go 2 bits at a time on CLK and DATA, clocked by the C64
;  on ATN: each change of ATN makes the drive put the next 2 bits out,
;  which stay until the next change.  So the C64 side may be late by
;  any amount (bad lines, interrupts); it reads a fixed time after it
;  changed ATN (res_c64.s rbyte: 18 cycles, the drive needs at most 13).
;  The drive's interrupts are off while it sends, and the ATN interrupt
;  is off throughout (the DOS would take ATN for a bus command); the
;  ATN acknowledge bit (ATNA) is kept as the DOS keeps it while it
;  serves ATN, or the drive's hardware would pull DATA: a 1541's
;  follows ATN (set while ATN is low), a 1581's is the other way round
;  (its ROM clears it on ATN and sets it after).  A 1581's IRQ only
;  notes an ATN (bit 0 of $76) for its main loop: that note is cleared
;  at the end, unless ATN is low then (the C64's next command).
;
;  2 bits p = b1 b0 go out as b1 on DATA (bit 1 of the serial port,
;  a 1541's $1800 or a 1581's $4001: the same bits) and b0 on CLK (bit
;  3), a 1 pulling the line low; the C64 reads them inverted in bits 7
;  and 6 of $DD00.  A byte goes out as bits 1-0 (ATN low), 3-2 (ATN
;  high), 5-4 (low), 7-6 (high).
;
.ifndef DRIVE
DRIVE = 1541
.endif
BUF0     = $0300                    ; buffer 0 (job 0's)
JOB_READ = $80
BUSY     = $08                      ; CLK low, DATA free
RETRIES  = 5
.if DRIVE = 1581
PORT     = $4001                    ; serial bus (CIA port B)
CIA_ICR  = $400D                    ; (reading it clears the flags)
ICR_FLAG = $10                      ; the FLAG input: ATN
ATN_NOTE = $76                      ; bit 0: ATN seen (the IRQ's note)
JOB0_T   = $0B                      ; job 0's track and sector
JOB0_S   = $0C
STROBE   = $FF54                    ; job A on buffer X: its result in A
OK_BELOW = 2                        ; results 0 and 1: done
DIR_T    = 40                       ; the directory's first sector
DIR_S    = 3
ALO      = 0                        ; ATNA while ATN is low, and high
AHI      = $10
.elseif DRIVE = 1541
PORT     = $1800                    ; serial bus (VIA 1 port B)
VIA1_PA  = $1801                    ; (reading it clears the ATN flag)
VIA1_IER = $180E
JOB0     = $00                      ; job of buffer 0, and its track and
JOB0_T   = $06                      ; sector
JOB0_S   = $07
HDR_ID   = $16                      ; the ID of the last header read
DISK_ID  = $12                      ; the ID the jobs expect
JOB_SEEK = $B0
OK       = 1
ID_MISMATCH = $0B                   ; (error 29)
DIR_T    = 18
DIR_S    = 1
ALO      = $10
AHI      = 0
.else
.error "DRIVE: 1541 or 1581"
.endif

        .code
        jmp start                   ; M-E $0500
FL_SIG:  .byte $46, $4C            ; $0503 ("FL"): res_load checks it
FL_NAME: .res 16, $A0               ; $0505: the file name, $A0-padded
.if DRIVE = 1581
; The 1581's directory cache: the files, by a 16-bit hash of their
; names (tools/chkhash.py makes sure a disk's names have distinct
; hashes), with their first track and sector, so a file in it needs no
; directory search (a search reads track 40's two sides and seeks there
; and back: about 0.75 s each file).  The first miss fills it with the
; whole directory's files in one pass (fill: the first CMAX, the
; directory's order, which has the programs first), then looks again;
; a file not in it then (past CMAX) is searched for and put in it,
; over the entries from CKEEP on (the first CKEEP stay).  In buffer 1
; and the channels' buffers (no channel is open while this runs; the
; C64 sends this code again after it wrote with the KERNAL, which
; empties it).  FL_FLAG bit 7 (the C64's res_state.fast): empty it
; first (another disk may be in the drive).
        .include "hseed.inc"        ; HSEED
FL_FLAG: .byte 0                    ; $0515
ccount: .byte 0                     ; entries in the cache
cnext:  .byte 0                     ; where the next goes
filled: .byte 0                     ; bit 7: filled from the directory
hl:     .byte 0                     ; the name's hash
hh:     .byte 0
CMAX     = 202
CKEEP    = 40
CODE_END = $07A0                    ; (32-byte chunks: the C64's M-W)
CHLO     = $0400                    ; hash low bytes (buffer 1), high
CHHI     = CODE_END                 ; bytes, tracks, sectors
CTRK     = CHHI + CMAX
CSEC     = CTRK + CMAX
        .assert CSEC + CMAX <= $0A00, error, "the cache over the BAM"
.endif

tmpb:   .byte 0
endy:   .byte 0
eoff:   .byte 0
tries:  .byte 0

start:
.if DRIVE = 1581
        lda #ICR_FLAG               ; the ATN interrupt off
        sta CIA_ICR
.else
        lda #$02
        sta VIA1_IER
.endif
        lda #BUSY | AHI
        sta PORT
.if DRIVE = 1581
        bit FL_FLAG                 ; empty the cache?
        bpl :+
        lda #0
        sta ccount
        sta cnext
        sta filled
:       jsr hname                   ; the name's hash
look:   ldx ccount                  ; in the cache?
@look:  dex
        cpx #$FF
        beq @miss
        lda CHLO,x
        cmp hl
        bne @look
        lda CHHI,x
        cmp hh
        bne @look
        lda CTRK,x
        pha
        lda CSEC,x
        tax
        pla
        jmp file
@miss:  bit filled                  ; filled: a search
        bmi dsrch
        dec filled
        lda #DIR_T                  ; the whole directory's files
        ldx #DIR_S
@fsec:  jsr readsec
        bcs dsrch
        ldx #0
@fent:  lda ccount
        cmp #CMAX
        bcs @fend                   ; (full: the rest searched for)
        lda BUF0 + 2,x              ; a closed file
        bpl @fnxt
        stx eoff
        txa
        adc #<(BUF0 + 5)            ; (C clear: the cmp)
        jsr hash                    ; (its name in buffer 0)
        ldx eoff
        jsr cput
        ldx eoff
@fnxt:  txa
        clc
        adc #32
        tax
        bne @fent
        lda BUF0                    ; the next directory sector
        beq @fend
        ldx BUF0 + 1
        jmp @fsec
@fend:  jsr hname                   ; (the name's hash again)
        jmp look
dsrch:
.endif
        lda #DIR_T                  ; the directory
        ldx #DIR_S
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
.if DRIVE = 1581
        jsr cput
.else
        lda BUF0 + 3,x
        pha
        lda BUF0 + 4,x
        tax
        pla
.endif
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
.if DRIVE = 1581
; The last pair stays until the C64 has read it: 18 cycles after its ATN
; change, but a bad line and sprites may come between (about 60 cycles
; more), and the lines freed read as %00, $3F: a count of $3F, then
; garbage (the DOS answers its ATN changes) up past $FFFF into $0000-1
; (BASIC in: a crash; seen as a load meant to fail, ssfl2 on the save
; disk, with its screen on).  So 320 cycles (160 microseconds), also
; after the end's 0 (done).
        ldx #64
.else
        ldx #8                      ; the last pair stays until the C64
.endif
:       dex                         ; has read it (18 cycles after its
        bne :-                      ; ATN change; exit frees the lines:
        jmp exit                    ; they would read as %00, $3F)

.if DRIVE = 1581
; into the cache: the name's hash, the first track and sector of the
; directory entry at buffer 0 + X: those in A and X
cput:   ldy cnext
        lda BUF0 + 4,x
        sta CSEC,y
        lda BUF0 + 3,x
        sta CTRK,y
        pha
        lda hl
        sta CHLO,y
        lda hh
        sta CHHI,y
        iny
        cpy #CMAX
        bcc :+
        ldy #CKEEP
:       sty cnext
        lda ccount
        cmp #CMAX
        bcs :+
        inc ccount
:       lda BUF0 + 4,x
        tax
        pla
        rts
.endif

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
:       bit PORT                    ; ATN low (bit 7 set)
        bpl :-
        sta PORT                    ; bits 1-0
        lda thi,x
:       bit PORT                    ; ATN high
        bmi :-
        sta PORT                    ; bits 3-2
        lda BUF0,y
        lsr
        lsr
        lsr
        lsr
        tax
        lda tlo,x
:       bit PORT
        bpl :-
        sta PORT                    ; bits 5-4
        lda thi,x
:       bit PORT
        bmi :-
        sta PORT                    ; bits 7-6
        iny
        cpy endy
        bne @byte
        jsr busy                    ; (the C64 acknowledges the last bits)
        lda BUF0
        beq done
        ldx BUF0 + 1
        jmp file
done:   lda #0                      ; the end: count 0
.if DRIVE = 1581
        jmp fail + 2                ; (its send, then fail's wait)
.else
        jsr send1
.endif
exit:   lda #AHI                    ; all lines free, ATN interrupt back
        sta PORT
.if DRIVE = 1581
        bit CIA_ICR                 ; (the ATN changes: not commands)
        lda ATN_NOTE
        and #$FE
        sta ATN_NOTE
        lda #$80 | ICR_FLAG
        sta CIA_ICR
        lda PORT                    ; but ATN low now: the C64's next
        bpl :+                      ; command, for the main loop
        lda ATN_NOTE
        ora #$01
        sta ATN_NOTE
:
.else
        lda VIA1_PA
        lda #$82
        sta VIA1_IER
.endif
        cli
        rts

; after a sector's last byte: the C64 acknowledges it (ATN low, then
; high, at least 26 cycles later): busy (CLK low) from the first change
; (within 13 cycles) on.  Until then the last bits stay out: the C64 may
; read them late (a bad line).
busy:
:       bit PORT                    ; ATN low
        bpl :-
        lda #BUSY | ALO
        sta PORT
:       bit PORT                    ; ATN high
        bmi :-
        lda #BUSY | AHI
        sta PORT
        rts

; ready (CLK free), then send byte A: the first after a job
send1:  sta tmpb
        and #$0F
        tax
        lda #AHI
        sta PORT
        lda tlo,x
:       bit PORT
        bpl :-
        sta PORT
        lda thi,x
:       bit PORT
        bmi :-
        sta PORT
        lda tmpb
        lsr
        lsr
        lsr
        lsr
        tax
        lda tlo,x
:       bit PORT
        bpl :-
        sta PORT
        lda thi,x
:       bit PORT
        bmi :-
        sta PORT
        rts

; read track A, sector X into BUF0 (busy meanwhile); C set on an error.
; A 1541 disk with another ID (swapped): a seek takes its ID, then
; again.  (A 1581's sectors have no ID.)
readsec:
        sta JOB0_T
        stx JOB0_S
        lda #RETRIES
        sta tries
@again: lda #BUSY | AHI
        sta PORT
.if DRIVE = 1581
        lda #JOB_READ
        ldx #0
        jsr STROBE                  ; (it leaves the I flag as it found
        sei                         ; it: clear, from the DOS)
        cmp #OK_BELOW
        bcc @ok
.else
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
.endif
@retry: dec tries
        bne @again
        sec
        rts
@ok:    clc
        rts

.if DRIVE = 1541
; run job A on buffer 0 (interrupts on while it runs): its result in A
job:    sta JOB0
        cli
:       lda JOB0
        bmi :-
        sei
        rts

.endif

.if DRIVE = 1581
; the hash of FL_NAME (hname) or of the 16 bytes at buffer 0 + A (hash):
; CRC-16 ($1021) from HSEED (tools/chkhash.py), in hl, hh
hname:  lda #<FL_NAME
        ldx #>FL_NAME
        .byte $2C                   ; (bit abs: ldx skipped)
hash:   ldx #>BUF0
        sta @src + 1
        stx @src + 2
        lda #<HSEED
        sta hl
        lda #>HSEED
        sta hh
        ldy #0
@src:   lda FL_NAME,y
        eor hh
        sta hh
        ldx #8
@bit:   asl hl
        rol hh
        bcc :+
        lda hh
        eor #$10
        sta hh
        lda hl
        eor #$21
        sta hl
:       dex
        bne @bit
        iny
        cpy #16
        bne @src
        rts

.endif

; the port's values of 2 bits p (b1 -> DATA, bit 1; b0 -> CLK, bit 3):
; tlo[n] of n's bits 1-0 (sent while ATN is low: ATNA as ALO), thi[n] of
; its bits 3-2 (while ATN is high: AHI).  (Written out: ca65's .define
; with .repeat computed them wrong.)
tlo:    .byte ALO|$00, ALO|$08, ALO|$02, ALO|$0A, ALO|$00, ALO|$08, ALO|$02, ALO|$0A
        .byte ALO|$00, ALO|$08, ALO|$02, ALO|$0A, ALO|$00, ALO|$08, ALO|$02, ALO|$0A
thi:    .byte AHI|$00, AHI|$00, AHI|$00, AHI|$00, AHI|$08, AHI|$08, AHI|$08, AHI|$08
        .byte AHI|$02, AHI|$02, AHI|$02, AHI|$02, AHI|$0A, AHI|$0A, AHI|$0A, AHI|$0A

.if DRIVE = 1581
        .assert * <= CODE_END, error, "the drive code is over its cache"
.else
        .assert * <= $0700, error, "the drive code is over $0700 (the BAM)"
.endif
