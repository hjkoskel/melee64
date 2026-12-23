;
;  sound_c64.s - the sound effects of sound64.c (snd_events) for the C64:
;  the same effects as its C version (the host build), in a fraction of
;  the code.  Each effect sets its voice's hold first (music_c64.s
;  _mus_hold: the music leaves the voice alone that long), restarts the
;  envelope and lets the ADSR decay do the rest.
;
        .include "zeropage.inc"
        .export _snd_events
        .export fx_lo, fx_hi, fx_w, fx_ad, fx_h  ; (labels for tests)
        .import _mus_hold, _g_battle, _g_sfx, _g_decay, _snd_ditty
        .import dig_event           ; digi_c64.s

SID      = $D400
SHIPS    = 1344                     ; b64_battle.ship[0]
SHIP_SIZE = 26                      ; sizeof (b64_ship)
S_TYPE   = 2                        ; b64_ship.type
SFX_FIRE0 = $01
SFX_FIRE1 = $02
SFX_HIT   = $04
SFX_BOOM  = $08
SFX_SPEC  = $10
SFX_DIE0  = $20
SFX_DIE1  = $40
SFX_SPEC1 = $80

        .bss
ev:     .res 1
fx_lo:  .res 1                      ; frequency
fx_hi:  .res 1
fx_w:   .res 1                      ; waveform
fx_ad:  .res 1
fx_h:   .res 1                      ; hold (frames)

        .code
; the effect in fx_* on voice X (0..2)
play:   lda fx_h
        sta _mus_hold,x             ; first: the music IRQ may come
        ldy voff,x
        lda fx_w
        sta SID + 4,y               ; gate off
        lda fx_lo
        sta SID + 0,y
        lda fx_hi
        sta SID + 1,y
        lda #$00                    ; pulse 50%
        sta SID + 2,y
        sta SID + 6,y               ; sustain 0, release 0
        lda #$08
        sta SID + 3,y
        lda fx_ad
        sta SID + 5,y
        lda fx_w
        ora #1                      ; gate on
        sta SID + 4,y
        rts

; ship sound Y (0: weapon, 2: special) of side A on voice X, unless
; the ship's race code has a digitized one
ship:   jsr dig_event
        bcc :+
        rts
:       stx tmp2
        sty tmp1
        tax
        php                         ; (Z: side 0)
        beq :+
        ldx #SHIP_SIZE
:       lda _g_battle + SHIPS + S_TYPE,x
        asl a
        asl a
        adc tmp1                    ; (C clear: type < 64)
        tay
        lda _g_sfx,y
        sta fx_hi
        lda #0
        sta fx_lo
        plp
        beq :+
        lda fx_hi                   ; side 1: f - f / 4
        lsr a
        lsr a
        sta tmp1
        lda fx_hi
        and #3
        lsr a
        ror a
        ror a                       ; (hi & 3) << 6
        eor #$FF                    ; fx_lo = 0 - that
        sec
        adc #0
        sta fx_lo
        lda fx_hi
        sbc tmp1                    ; (borrow from the low byte)
        sta fx_hi
:       lda _g_sfx+1,y
        tay
        and #$F0
        sta fx_w
        tya
        and #$0F
        sta fx_ad
        tay
        lda _g_decay,y
        sta fx_h
        ldx tmp2
        jmp play

; fixed effects: lo, hi, wave, AD, hold
fixed:  lda fxtab,y
        sta fx_lo
        lda fxtab+1,y
        sta fx_hi
        lda fxtab+2,y
        sta fx_w
        lda fxtab+3,y
        sta fx_ad
        lda fxtab+4,y
        sta fx_h
        jmp play

; void snd_events (unsigned char sfx)
_snd_events:
        sta ev
        and #SFX_BOOM
        beq :+
        ldy #0                      ; ship explosion: noise, long decay
        ldx #2
        jsr fixed
:       lda ev
        and #SFX_FIRE0 | SFX_FIRE1
        beq @spec
        and #SFX_FIRE0              ; A = side: 0 if FIRE0
        eor #SFX_FIRE0
        ldy #0
        ldx #0
        jsr ship
@spec:  lda ev
        and #SFX_SPEC
        beq @hit
        lda ev
        asl a                       ; SFX_SPEC1 -> C
        lda #0
        rol a
        ldy #2
        ldx #1
        jsr ship
        jmp @die
@hit:   lda ev
        and #SFX_HIT
        beq @die
        ldy #5                      ; a hit: short noise
        ldx #1
        jsr fixed
@die:   lda ev                      ; a ship destroyed: the winner's
        and #SFX_DIE0 | SFX_DIE1    ; ditty (not if both died)
        cmp #SFX_DIE0
        bne :+
        lda #1
        jmp _snd_ditty
:       cmp #SFX_DIE1
        bne :+
        lda #0
        jmp _snd_ditty
:       rts

        .rodata
voff:   .byte 0, 7, 14
fxtab:  .byte $00, $06, $80, $0B, 75    ; boom
        .byte $00, $18, $80, $05, 6     ; hit
