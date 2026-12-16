;
;  unpack_c64.s - the self-unpacking start of a program packed by
;  tools/pack.py (its format is described there).  pack.py assembles it
;  with pack.inc (PACK_LEN, PACK_END, ENTRY, OUT_START) and packed.bin.
;
;  RUN: the stub (SYS 2061) switches all RAM in, copies the unpacker to
;  $0334 (the cassette buffer, unused at start-up), moves the packed data
;  up to end at PACK_END and jumps to the unpacker, which writes the
;  program back to $0801 (upward, below the data still to be read:
;  pack.py checks), switches the ROMs back in and starts it as its own
;  SYS line would.  Zero page: $F7-$FE (the RS-232 and free bytes; the
;  boot drive at $BA is kept).
;
        .include "pack.inc"

src     = $FB                       ; packed data to read
dst     = $FD                       ; program to write
cp      = $F9                       ; the source of a copy
lenlo   = $F7
lenhi   = $F8
bitbuf  = $02                       ; (unused by BASIC and the KERNAL)
UNPACKER = $0334

        .segment "LOADADDR"
        .word $0801

        .code
        .word line_end, 10          ; 10 SYS 2061
        .byte $9E, "2061", 0
line_end:
        .word 0

start:  sei
.ifdef TESTDUMP
        lda #$FF                    ; CIA #2 timers A + B count cycles
        sta $DD04                   ; (B the underflows of A) for the
        sta $DD05                   ; test build: unpacking's time
        sta $DD06
        sta $DD07
        lda #$51
        sta $DD0F
        lda #$11
        sta $DD0E
.endif
        lda #$34                    ; all RAM: the data reaches $CFFF
        sta $01
        ldx #0                      ; the unpacker to $0334
:       lda unp_load,x
        sta UNPACKER,x
        inx
        cpx #unp_size
        bne :-
.ifdef TESTDUMP
        ldx #tail_size - 1
:       lda tail_load,x
        sta $02A7,x
        dex
        bpl :-
.endif

        ; the packed data up to end at PACK_END, from the top down
        ; (source and destination overlap; the destination is higher)
        lda #<(data + PACK_LEN)
        sta src
        lda #>(data + PACK_LEN)
        sta src+1
        lda #<PACK_END
        sta dst
        lda #>PACK_END
        sta dst+1
        ldx #>PACK_LEN              ; whole pages, then the rest
        ldy #0
        lda #<PACK_LEN
        beq @pages
        ; the odd bytes first: move both pointers down by them
        sec
        lda src
        sbc #<PACK_LEN
        sta src
        bcs :+
        dec src+1
:       sec
        lda dst
        sbc #<PACK_LEN
        sta dst
        bcs :+
        dec dst+1
:       ldy #<PACK_LEN
:       dey
        lda (src),y
        sta (dst),y
        cpy #0
        bne :-
@pages: cpx #0
        beq @moved
@page:  dec src+1
        dec dst+1
        ldy #0
:       dey
        lda (src),y
        sta (dst),y
        cpy #0
        bne :-
        dex
        bne @page
@moved: lda #<(PACK_END - PACK_LEN)
        sta src
        lda #>(PACK_END - PACK_LEN)
        sta src+1
        lda #<OUT_START
        sta dst
        lda #>OUT_START
        sta dst+1
        jmp UNPACKER

.ifdef TESTDUMP
; the test build (pack.py --test): the unpacker ends here, at $02A7
; (free RAM), instead of in the program: the unpacked program becomes
; BASIC's ($2D: its end) and SAVE"D",8 waits in the keyboard buffer, so
; the C64 writes $0801..OUT_END to the disk for tools/packtest.sh
tail_load:
        .org $02A7
tail:   lda #0                      ; the timers stop; their counts
        sta $DD0E                   ; follow the program (A lo, A hi,
        sta $DD0F                   ; B lo, B hi)
        ldx #3
:       lda $DD04,x
        sta OUT_END,x
        dex
        bpl :-
        lda #<(OUT_END + 4)
        sta $2D
        lda #>(OUT_END + 4)
        sta $2E
        ldx #9
:       lda keys,x
        sta $0277,x
        dex
        bpl :-
        lda #10
        sta $C6
        jmp $A474                   ; READY.
keys:   .byte "SAVE", $22, "D", $22, ",8", 13
tail_end:
        .reloc
tail_size = tail_end - tail
.endif

; the unpacker, run at $0334.  Y is 0 outside the copy loops (the bit
; reads use (src),y).
.macro GETBIT                       ; the next bit to C
        asl bitbuf
        bne :+
        jsr reload
:
.endmacro

unp_load:
        .org UNPACKER
unpack: lda #$80                    ; no bits yet
        sta bitbuf
next:   ldy #0
        GETBIT
        bcs match
        jsr gamma                   ; literal run: its length, 1..256
        lda src                     ; copied from the stream itself
        sta cp
        lda src+1
        sta cp+1
        jsr copy
        lda cp
        sta src
        lda cp+1
        sta src+1                   ; (never 0)
        bne next

match:  jsr gamma                   ; offset high byte + 1 (256: the end)
        lda lenhi
        bne done
        ldx lenlo
        dex
        stx cp+1                    ; (the high byte, for now)
        lda (src),y                 ; offset low byte
        inc src
        bne :+
        inc src+1
:       eor #$FF                    ; cp = dst - (hi * 256 + lo) - 1:
        clc                         ; dst + (255 - lo), its carry the
        adc dst                     ; borrow of dst - lo - 1
        sta cp
        lda dst+1
        sbc cp+1
        sta cp+1
        jsr gamma                   ; length - 1
        inc lenlo
        bne :+
        inc lenhi
:       jsr copy
        lda dst+1                   ; (never 0)
        bne next

done:   lda #$37                    ; the ROMs back, as after loading
        sta $01
        cli
        jmp ENTRY

; copy lenhi * 256 + lenlo bytes from (cp) to (dst), upward one by one
; (a match may overlap what it writes), advancing both
copy:   ldx lenhi
        beq @rest
@page:  lda (cp),y
        sta (dst),y
        iny
        bne @page
        inc cp+1
        inc dst+1
        dex
        bne @page
@rest:  lda lenlo
        beq @out
@byte:  lda (cp),y
        sta (dst),y
        iny
        cpy lenlo
        bne @byte
        tya
        clc
        adc cp
        sta cp
        bcc :+
        inc cp+1
:       tya
        clc
        adc dst
        sta dst
        bcc @out
        inc dst+1
@out:   rts

; a gamma code to lenlo / lenhi
gamma:  ldx #0
        stx lenhi
        inx
        stx lenlo
        dex
@zero:  GETBIT                      ; the zeros before the leading 1
        bcs @ones
        inx
        bne @zero
@ones:  cpx #0
        beq @out
@bit:   GETBIT
        rol lenlo
        rol lenhi
        dex
        bne @bit
@out:   rts

; the next bit byte (GETBIT's), its top bit to C
reload: lda (src),y
        inc src
        bne :+
        inc src+1
:       sec
        rol a
        sta bitbuf
        rts
unp_end:
        .reloc
unp_size = unp_end - unpack
        .assert unp_size <= 200, error, "the unpacker does not fit at $0334"

data:   .incbin "packed.bin"
