;
;  digi_c64.s - digitized sound effects ("digis") of race code: 4-bit
;  samples played through the SID volume register by a CIA #2 timer NMI.
;
;  Each race has a file of sounds (D<nn>, tools/mkdigi.py) that
;  r64_load_ship loads with its code into the buffer of its code slot
;  (_g_digi, DIGI_BUF bytes a slot): the number of sounds (bit 7: the
;  race has a second list, below), then the weapon's, then any number
;  for the special (one picked at random each time, not the same twice
;  running).  The second list (E<nn>, the Pkunk's) lies in the code slot
;  after the race's code (TAIL_OFF): the number of sounds, the race's
;  extra sound (dig_extra's: the rebirth), then more of the special's,
;  picked among those of the first list.  A sound:
;
;      timer low, high     CIA #2 timer A latch: cycles per sample - 1
;      length low, high    bytes of samples (two per byte, high nibble first)
;      frames              its length in frames (PAL), rounded up
;      samples ...
;
;  snd_events (sound_c64.s) asks dig_event first: when the ship's race has
;  a sound for the event, it plays it instead of the SID effect.  A special's
;  sound is not cut off by a weapon's (the weapon then gets its SID effect).
;
;  While a sound plays, the third SID voice is held at a constant level
;  (frequency 0, sustain 15; pulse width 0: the pulse stays high, $FFF:
;  low) for the volume register to scale: that makes the samples audible
;  on the 8580 too.  The level that works depends on the chip, so
;  dig_init tells them apart at start-up: high on the 6581, low on the
;  8580 (high is the 8580's zero level).  Measured in VICE, a 0/15 volume
;  square wave, rms on the 6581 / 8580: no voice 4478 / 695, high 7991 /
;  613, low 3593 / 2704.  The voice is taken from the music meanwhile
;  (_mus_hold), like an effect.  The other two voices are scaled with the
;  samples.
;
;  Cost: 57 cycles for the first sample of a byte, 37 for the second (the
;  NMI included): ~19% of the CPU at 4 kHz, ~16% at 3.5 kHz, only while
;  a sound plays.  No
;  zero page in the NMI: its pointer is the operand of its own LDA.
;
;  disk_load stops the sound first (the KERNAL's NMI vector is in force
;  during the load), and so does dig_stop.
;
        .include "zeropage.inc"
        .export dig_event, _dig_stop, dig_init, _g_digi, _dig_extra
        .import _g_side_slot, _mus_hold, _frame_count

DIGI_BUF = 1536                     ; a slot's buffer (render64.c, mkdigi.py)
SLOT0    = $E000                    ; the code slots (race64.h)
SLOT1    = $EBC0
TAIL_OFF = $0600                    ; the second list (RACE_TAIL_OFFSET)
HDR      = 5                        ; header bytes of a sound
NMIVEC   = $FFFA
ICR2     = $DD0D
CRA2     = $DD0E
VOL      = $D418
V3FLO    = $D40E
V3FHI    = $D40F
V3PWLO   = $D410
V3PWHI   = $D411
V3CTRL   = $D412
V3AD     = $D413
V3SR     = $D414

        .bss
_g_digi:    .res 2 * DIGI_BUF       ; the slots' sounds
dig_on:     .res 1                  ; 1 while a sound plays
dig_prio:   .res 1                  ; its priority: 1 weapon, 2 special,
                                    ; 3 extra
dig_last:   .res 1                  ; last special picked (index)
dig_rnd:    .res 1
ev_a:       .res 1
ev_x:       .res 1
ev_y:       .res 1
cnt:        .res 1
flags:      .res 1                  ; the first list's count byte
n1:         .res 1                  ; the special's sounds in it
dig_pw:     .res 1                  ; voice 3 pulse width, high: 0 or $0F

; The NMI: dig_hi plays the high nibble of the byte at its LDA, keeps the
; byte for dig_lo, which plays the low nibble.  Each sets the vector's low
; byte to the other (both in one page: LOWCODE, near the program start).
        .segment "LOWCODE"
dig_hi: sta sa+1
        lda ICR2                    ; acknowledge
p:      lda $FFFF
        sta lo+1
        lsr a
        lsr a
        lsr a
        lsr a
        sta VOL
        lda #<dig_lo
        sta NMIVEC
        inc p+1
chk:    beq page                    ; last page: BNE last (start, page)
sa:     lda #0
        rti

page:   inc p+2                     ; a new page: the sound's last one?
        lda p+2
endhi:  cmp #0
        bne sa
endlo:  lda #0                      ; ends at the page boundary: done
        beq stop
        lda #BNE_LAST               ; else watch the low byte from now on
        sta chk
        lda #<(last - chk - 2)
        sta chk+1
        bne sa

last:   lda p+1
endlo2: cmp #0
        bne sa
stop:   lda #0
        sta CRA2                    ; timer off
        sta dig_on
        sta V3CTRL                  ; voice 3: gate off
        lda #$0F
        sta VOL
        lda #<dig_rti
        sta NMIVEC
        lda #>dig_rti
        sta NMIVEC+1
        jmp sa

dig_lo: sta sb+1
        lda ICR2
lo:     lda #0
        and #$0F
        sta VOL
        lda #<dig_hi
        sta NMIVEC
sb:     lda #0
dig_rti:
        rti

        .assert >dig_hi = >dig_lo, lderror, "digi NMI crosses a page"

BEQ_PAGE = $F0
BNE_LAST = $D0

        .code
; dig_init: which SID (irq_install, interrupts off): the oscillator 3
; output a few cycles after a sawtooth starts from the test bit at full
; frequency reads 3 on the 6581 and 2 on the 8580 (outside the bad lines)
dig_init:
        lda #$FF
:       cmp $D012
        bne :-
        sta V3CTRL
        sta V3FLO
        sta V3FHI
        lda #$20
        sta V3CTRL
        lda $D41B
        ldx #0
        stx V3CTRL
        lsr a
        bcs :+                      ; 6581: pulse width 0
        ldx #$FF                    ; 8580: $FFF (V3PWHI uses 4 bits)
:       stx dig_pw
        rts

; void dig_stop (void): stop the sound, if any
_dig_stop:
        lda #0
        sta CRA2
        lda #$7F
        sta ICR2
        lda ICR2
        lda dig_on
        beq :+
        lda #0
        sta dig_on
        sta V3CTRL
        lda #$0F
        sta VOL
:       lda #<dig_rti
        sta NMIVEC
        lda #>dig_rti
        sta NMIVEC+1
        rts

; void __fastcall__ dig_extra (ph_u8 side): the race's extra sound, if
; it has one (race code: the Pkunk's rebirth)
none1:  jmp none

; void __fastcall__ dig_extra (ph_u8 side): the race's extra sound, if
; it has one (race code: the Pkunk's rebirth)
_dig_extra:
        ldy #4

; dig_event: side A, event Y (0 weapon, 2 special, 4 extra).  C set: a
; sound plays (A, X, Y lost); C clear: none (A, X, Y kept), for the SID
; effect.

dig_event:
.ifdef DIGI_OFF                     ; (tools/raceprof.sh: for comparison)
        clc
        rts
.endif
        sta ev_a
        stx ev_x
        sty ev_y
        tax
        lda #<_g_digi               ; ptr4: the buffer of the side's slot
        sta ptr4
        lda #>_g_digi
        ldy _g_side_slot,x
        beq :+
        clc
        adc #>DIGI_BUF
:       sta ptr4+1
        ldy #0
        lda (ptr4),y                ; number of sounds (bit 7: a 2nd list)
        beq none1
        ldx ev_y
        bne @spec
        lda #1                      ; the weapon's: number 0
        ldx #0
        jmp try

@spec:  cpx #4
        beq @extra
        sta flags
        and #$7F
        sec
        sbc #1                      ; the first list's specials: 1 .. n-1
        sta n1
        ldx #0                      ; the second's: 1 .. m-1
        bit flags
        bpl :+
        jsr tail
        ldy #0
        lda (ptr3),y
        tax
        dex
:       txa
        clc
        adc n1
        beq none1
        sta cnt
        lda dig_rnd                 ; a random one: (rnd * 5 + 17) mod n
        asl a
        asl a
        adc dig_rnd
        adc #17
        eor _frame_count
        sta dig_rnd
:       cmp cnt
        bcc :+
        sbc cnt
        bcs :-
:       cmp dig_last                ; not the same twice running
        bne @pick
        ldx cnt
        dex
        beq @pick                   ; (unless it is the only one)
        clc
        adc #1
        cmp cnt
        bcc @pick
        lda #0
@pick:  sta dig_last
        sec
        sbc n1
        bcs @tl                     ; in the second list
        adc n1                      ; (C clear) the first: number r + 1
        tax
        inx
        lda #2
        bne try
@tl:    tax                         ; the second: number r - n1 + 1
        inx
        lda #2
        bne @tp

@extra: cmp #$80                    ; the extra: the second list's first
        bcs :+
        jmp none                    ; (none)
:       jsr tail
        ldx #0
        lda #3
@tp:    ldy ptr3                    ; the second list
        sty ptr4
        ldy ptr3+1
        sty ptr4+1

; play sound number X of ptr4's list with priority A, unless a higher
; one plays
try:    ldy dig_on
        beq :+
        cmp dig_prio
        bcc none
:       sta cnt
        lda ptr4                    ; ptr3: the first sound
        clc
        adc #1
        sta ptr3
        lda ptr4+1
        adc #0
        sta ptr3+1
@skip:  dex                         ; skip X sounds
        bmi @found
        ldy #2
        lda (ptr3),y
        clc
        adc #HDR
        pha
        iny
        lda (ptr3),y
        adc #0
        tay
        pla
        clc
        adc ptr3
        sta ptr3
        tya
        adc ptr3+1
        sta ptr3+1
        bne @skip                   ; (always)
@found: ldy #2                      ; an empty one: none
        lda (ptr3),y
        iny
        ora (ptr3),y
        beq none
        jsr play
        lda cnt
        sta dig_prio
        sec
        rts

none:   lda ev_a
        ldx ev_x
        ldy ev_y
        clc
        rts

; ptr3: the second list of side ev_a's slot (X, Y lost; A kept)
tail:   pha
        ldx ev_a
        ldy _g_side_slot,x
        lda tail_lo,y
        sta ptr3
        lda tail_hi,y
        sta ptr3+1
        pla
        rts

tail_lo: .byte <(SLOT0 + TAIL_OFF), <(SLOT1 + TAIL_OFF)
tail_hi: .byte >(SLOT0 + TAIL_OFF), >(SLOT1 + TAIL_OFF)

; start the sound at ptr3
play:   lda #0
        sta CRA2                    ; timer off
        lda #$7F
        sta ICR2
        lda ICR2                    ; no NMI pending
        ldy #4
        lda (ptr3),y
        sta _mus_hold+2             ; first: the music IRQ may come
.ifndef DIGI_NOBOOST
        lda #$48                    ; test bit, gate off: oscillator at 0,
        sta V3CTRL                  ; envelope released
        lda #$00
        sta V3AD
        sta V3FLO                   ; frequency 0: it stays at 0
        sta V3FHI
        lda #$F0
        sta V3SR
        lda dig_pw                  ; pulse width 0 (6581): the pulse stays
        sta V3PWLO                  ; high, $FFF (8580): low
        sta V3PWHI
        lda #$41                    ; pulse, gate: attack 2 ms to level 15
        sta V3CTRL
.endif
        lda ptr3                    ; samples: ptr3 + HDR
        clc
        adc #HDR
        sta p+1
        lda ptr3+1
        adc #0
        sta p+2
        ldy #2                      ; end: samples + length
        lda p+1
        adc (ptr3),y
        sta endlo+1
        sta endlo2+1
        iny
        lda p+2
        adc (ptr3),y
        sta endhi+1
        ldx #BEQ_PAGE               ; the last page already, unless the end
        ldy #<(page - chk - 2)      ; is its first byte?
        cmp p+2
        bne :+
        ldx #BNE_LAST
        ldy #<(last - chk - 2)
:       stx chk
        sty chk+1
        lda #<dig_hi
        sta NMIVEC
        lda #>dig_hi
        sta NMIVEC+1
        ldy #0
        lda (ptr3),y
        sta $DD04
        iny
        lda (ptr3),y
        sta $DD05
        lda #1
        sta dig_on
        lda #$81                    ; timer A NMI on
        sta ICR2
        lda #$11                    ; start, load the latch, continuous
        sta CRA2
        rts
