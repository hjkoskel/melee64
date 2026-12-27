;
;  music_c64.s - the MELEE64 music player (music64.h).
;
;  Plays the event streams written by tools/mod2sid.py (the format is
;  described there): one stream per SID voice, a tick per PAL frame from
;  the raster interrupt (irq_c64.s).  No zero page: a stream byte is read
;  through a self-modified absolute address.  The instruments are the
;  table INSTR below, in the order of mod2sid.py's INSTR.
;
;  A voice that the sound effects hold (_mus_hold, frames) keeps its
;  place in the stream but does not write the SID; its next note
;  restores the whole voice.
;
;  mus_over plays a tune over the current one (a victory ditty over the
;  battle music): the player's state is saved and comes back when the
;  ditty has ended.  MUS_LITE (UQM64's mode programs, short of RAM):
;  without it (mus_over, mus_end_loop); mus_wait waits for the tune to
;  end (a tune played once: the red alert).
;
;  MUS_HIGH: the code and the tables in the segment MUSCODE (prg.cfg:
;  loaded over the BSS, moved to its RAM by game/crt0_prg.s), the
;  variables in the BSS.
;
;  MUS_SFX (UQM64's mode programs: C64FULLUQMPORT.md section 7.16): sound
;  effects on voice 3, which the music leaves while one plays (_mus_hold):
;  the program's table sfx_tab, 6 bytes an effect (control, attack /
;  decay, sustain / release, the frequency's high byte, frames, and a
;  sweep added to that byte each frame); sfx_play starts one unless a
;  more important one (a higher number) still plays; sfx_events the
;  most important of an event mask's (sfx_map: each bit's effect, 0xFF
;  none; SFX_EVENTS).  SFX_HIGH: that code in the segment SFXCODE
;  (prg.cfg SFXRAM, moved by the start-up as MUSCODE).
;
.macro mus_code
.ifdef MUS_HIGH
        .segment "MUSCODE"
.else
        .code
.endif
.endmacro
.macro mus_rodata
.ifdef MUS_HIGH
        .segment "MUSCODE"
.else
        .rodata
.endif
.endmacro
.macro sfx_code
.ifdef SFX_HIGH
        .segment "SFXCODE"
.else
        mus_code
.endif
.endmacro

        .export _mus_start, _mus_stop, _mus_tick, _mus_pause, _mus_wait
.ifndef MUS_LITE
        .export _mus_over, _mus_end_loop
.endif
        .export _mus_busy, _mus_hold

SID = $D400

        .bss
_mus_hold:  .res 3              ; frames each voice belongs to the effects
.ifndef MUS_LITE
over:       .res 1              ; a tune plays over another (mus_over)
saved:      .res 1              ; SAVE holds the tune under it
.endif
paused:     .res 1              ; mus_pause
STATE:                          ; (saved / restored as one block)
_mus_busy:  .res 1              ; voices still playing
v_on:       .res 3              ; the voice plays
v_lo:       .res 3              ; stream position
v_hi:       .res 3
v_base_lo:  .res 3              ; tune start (jumps)
v_base_hi:  .res 3
v_wait:     .res 3              ; frames to the next event
v_dur:      .res 3              ; duration of timed events
v_ins:      .res 3              ; instrument * 4
v_rlo:      .res 3              ; return from a part ($64 / $65)
v_rhi:      .res 3
STATE_LEN = * - STATE
.ifndef MUS_LITE
SAVE:       .res STATE_LEN
.endif
tune_lo:    .res 1
tune_hi:    .res 1
t_note:     .res 1
t_fhi:      .res 1

        mus_rodata
sid_off:    .byte 0, 7, 14
; octave 7 (C-7 .. B-7), PAL; lower octaves shift right
freq_lo:    .byte $39, $80, $45, $90, $68, $D6, $E3, $99, $00, $24, $10, $FF
freq_hi:    .byte $8B, $93, $9C, $A5, $AF, $B9, $C4, $D0, $DD, $EA, $F8, $FF
; wave (with gate), attack/decay, sustain/release, pulse width high
INSTR:
        .byte $41, $09, $00, $06    ; 0 pluck: pulse, short decay
        .byte $21, $48, $A9, $00    ; 1 brass: sawtooth, swell
        .byte $21, $8A, $A8, $00    ; 2 strings: sawtooth, slow attack
        .byte $41, $0A, $40, $04    ; 3 bass: narrow pulse
        .byte $81, $08, $00, $00    ; 4 noise: drums
        .byte $81, $04, $00, $00    ; 5 hihat
        .byte $41, $2A, $86, $08    ; 6 lead: square, sustained
        .byte $11, $0B, $00, $00    ; 7 bell: triangle, long decay

        mus_code

; void __fastcall__ mus_start (const unsigned char *tune): A/X = tune
_mus_start:
        sei
.ifndef MUS_LITE
        ldy #0
        sty over
        sty saved
.endif
start:  sta tune_lo
        stx tune_hi
        jsr silence
        lda tune_lo
        ora tune_hi
        beq @out                ; NULL: stop
        lda tune_lo
        sta rd+1
        lda tune_hi
        sta rd+2
        ldx #0                  ; header: 3 offsets
        ldy #0
@voice: jsr rdbyte              ; lo
        sta t_note
        jsr rdbyte              ; hi
        sta t_fhi
        lda #0
        sta v_on,x
        lda t_note
        ora t_fhi
        beq @next               ; voice unused
        lda t_note
        clc
        adc tune_lo
        sta v_lo,x
        lda t_fhi
        adc tune_hi
        sta v_hi,x
        lda tune_lo
        sta v_base_lo,x
        lda tune_hi
        sta v_base_hi,x
        lda #1
        sta v_on,x
        sta v_wait,x            ; the first tick reads its events
        sta v_dur,x
        lda #0
        sta v_ins,x
        inc _mus_busy
@next:  inx
        cpx #3
        bne @voice
@out:   cli
        rts

.ifndef MUS_LITE
; void __fastcall__ mus_over (const unsigned char *tune): play a tune
; over the current one, which resumes when it ends
_mus_over:
        sei
        sta tune_lo
        stx tune_hi
        lda #1
        sta over
        lda saved               ; a ditty over a ditty: keep the first save
        bne @go
        lda _mus_busy
        beq @go                 ; nothing under it
        ldy #STATE_LEN - 1
:       lda STATE,y
        sta SAVE,y
        dey
        bpl :-
        lda #1
        sta saved
@go:    lda tune_lo
        ldx tune_hi
        jmp start

; void mus_end_loop (void): the looping tune stops (the end of a battle);
; a tune played over it (a ditty) ends normally
_mus_end_loop:
        sei
        lda #0
        sta saved
        lda over
        bne :+
        jsr silence
:       cli
        rts

.endif

; void __fastcall__ mus_pause (unsigned char on): stop / go on (around
; a disk load, which stops the raster IRQ: no note may hang meanwhile).
; Nested: it goes on at the last go-on (a mode's long setup around the
; loads disk_c64.s pauses itself, MUS_MODE)
_mus_pause:
        sei
        tax
        beq @go
        inc paused
        lda paused
        cmp #1
        bne @out                ; (paused already)
        ldx #2
:       lda #0
        sta _mus_hold,x         ; (gate_off leaves a held voice alone)
        jsr gate_off
        dex
        bpl :-
        bmi @out                ; (always)
@go:    lda paused
        beq @out
        dec paused
@out:   cli
        rts

; read the byte at rd+1/rd+2 and step on (header)
rdbyte: jsr rd
        inc rd+1
        bne :+
        inc rd+2
:       rts
rd:     lda $FFFF
        rts

; void mus_wait (void): until a tune played over another (a ditty) has
; ended (MUS_LITE: until the tune has).  In assembler: cc65's optimizer
; reads a "volatile" variable once, so a C loop would never end.
_mus_wait:
.ifndef MUS_LITE
        lda over
.else
        lda _mus_busy
.endif
        bne _mus_wait
        rts

; void mus_stop (void)
_mus_stop:
        sei
.ifndef MUS_LITE
        lda #0
        sta over
        sta saved
.endif
        jsr silence
        cli
        rts

.ifdef MUS_SFX
        .export _sfx_play
        .export sfx_pri, sfx_n      ; (tools/vicelndmus.py, vicesave.py)
        .import _sfx_tab
.ifdef SFX_EVENTS
        .export _sfx_events
        .import _sfx_map
.endif
        .bss
sfx_f:      .res 1              ; the effect's frequency, high byte
sfx_sw:     .res 1              ; its sweep
sfx_pri:    .res 1              ; its number (importance)
        sfx_code

.ifdef SFX_EVENTS
; void __fastcall__ sfx_events (unsigned char ev): the most important
; effect of ev's bits (sfx_map), if any
_sfx_events:
        ldx #7
        ldy #$FF                ; the best so far: none
@bit:   asl a
        bcc @next
        pha
        lda _sfx_map,x
        cmp #$FF
        beq @skip
        iny                     ; (none: any is better)
        beq @take
        dey
        sty sfx_tmp
        cmp sfx_tmp
        bcc @skip
@take:  tay
@skip:  pla
@next:  dex
        bpl @bit
        tya
        cmp #$FF
        bne _sfx_play
        rts
.endif
sfx_tmp:    .byte 0
sfx_n:      .byte 0             ; the effects started (the checks)

; void __fastcall__ sfx_play (unsigned char n): effect n (sfx_tab) on
; voice 3, unless a more important one still plays
_sfx_play:
        sei
        ldx _mus_hold + 2
        beq @go
        cmp sfx_pri
        bcc @out                ; (a more important one plays)
@go:    inc sfx_n
        sta sfx_pri
        sta sfx_tmp
        asl a
        adc sfx_tmp             ; n * 3
        asl a                   ; n * 6
        tax
        lda #0
        sta SID + 14 + 4        ; gate off: the envelope starts again
        sta SID + 14 + 0
        lda #8
        sta SID + 14 + 3        ; (pulse: a square)
        lda _sfx_tab + 1,x
        sta SID + 14 + 5
        lda _sfx_tab + 2,x
        sta SID + 14 + 6
        lda _sfx_tab + 3,x
        sta sfx_f
        sta SID + 14 + 1
        lda _sfx_tab + 5,x
        sta sfx_sw
        lda _sfx_tab + 4,x
        sta _mus_hold + 2
        lda _sfx_tab,x
        sta SID + 14 + 4
@out:   cli
        rts

; a frame (mus_tick, before the voices): the effect's sweep; its last
; frame, the gate off (the music's next note takes the voice back)
sfx_tick:
        lda _mus_hold + 2
        beq @out
        cmp #1
        bne @sweep
        lda #0
        sta SID + 14 + 4
        rts
@sweep: lda sfx_sw
        beq @out
        clc
        adc sfx_f
        sta sfx_f
        sta SID + 14 + 1
@out:   rts

        mus_code
.endif

.ifdef MUS_MODE
; void mus_switch (void): the music stopped, then the resident block's
; switch (game/res64.h res_switch, RES_JMP_SWITCH)
RES_JMP_SWITCH = $B200              ; (res64.h: make chkasm checks it)
        .export _mus_switch
_mus_switch:
        jsr _mus_stop
        jmp RES_JMP_SWITCH
.endif

; all voices off (gate off where the music owns the voice)
silence:
        ldx #2
:       lda v_on,x
        beq @n
        jsr gate_off
@n:     lda #0
        sta v_on,x
        dex
        bpl :-
        lda #0
        sta _mus_busy
        rts

; X = voice: gate off, unless the effects hold it
gate_off:
        lda _mus_hold,x
        bne @out
        ldy v_ins,x
        lda INSTR,y
        and #$FE
        ldy sid_off,x
        sta SID+4,y
@out:   rts

; one frame (raster IRQ; uses A, X, Y)
_mus_tick:
        lda paused
        bne @out
.ifdef MUS_SFX
        jsr sfx_tick
.endif
        ldx #2
@voice: lda _mus_hold,x
        beq :+
        dec _mus_hold,x
:       lda v_on,x
        beq @next
        dec v_wait,x
        bne @next
        jsr events
@next:  dex
        bpl @voice
.ifndef MUS_LITE
        lda _mus_busy
        bne @out
        sta over                ; the tune over another has ended
        lda saved
        beq @out
        ldy #STATE_LEN - 1      ; the tune under it goes on
:       lda SAVE,y
        sta STATE,y
        dey
        bpl :-
        lda #0
        sta saved
.endif
@out:   rts

; X = voice: the next byte of its stream into A
getb:   lda v_lo,x
        sta @rd+1
        lda v_hi,x
        sta @rd+2
        inc v_lo,x
        bne @rd
        inc v_hi,x
@rd:    lda $FFFF
        rts

; X = voice: handle events up to the next timed one
events: jsr getb
        cmp #$60
        bcs :+
        jmp note
:       cmp #$80
        bcs ev_hi
        sec
        sbc #$60                ; $60..$65 -> 0..5
        cmp #6
        bcc :+
        lda #5                  ; (others: return)
:       asl a
        tay
        lda ev_tab+1,y
        pha
        lda ev_tab,y
        pha
        rts                     ; to the handler
ev_tab: .word ev_off-1, wait-1, ev_end-1, ev_jump-1, ev_call-1, ev_ret-1

ev_jump:
        jsr getb                ; $63: jump to tune offset lo, hi
        clc
        adc v_base_lo,x
        sta t_note
        jsr getb
        adc v_base_hi,x
        sta v_hi,x
        lda t_note
        sta v_lo,x
        jmp events
ev_hi:    cmp #$C0
        bcs ev_ins
        and #$3F                ; duration - 1
        clc
        adc #1
        sta v_dur,x
        jmp events
ev_call:  jsr getb                ; $64 lo hi: call the part at offset
        clc
        adc v_base_lo,x
        sta t_note
        jsr getb
        adc v_base_hi,x
        sta t_fhi
        lda v_lo,x              ; return to the byte after the call
        sta v_rlo,x
        lda v_hi,x
        sta v_rhi,x
        lda t_note
        sta v_lo,x
        lda t_fhi
        sta v_hi,x
        jmp events
ev_ret:   lda v_rlo,x             ; $65: return
        sta v_lo,x
        lda v_rhi,x
        sta v_hi,x
        jmp events
ev_ins:   and #$1F
        asl a
        asl a
        sta v_ins,x
        jmp events
ev_off:   jsr gate_off
        jmp wait
ev_end:   jsr gate_off
        lda #0
        sta v_on,x
        dec _mus_busy
        rts

wait:   lda v_dur,x
        sta v_wait,x
        rts

; A = note (0 = C-0): restart the voice
note:   ldy _mus_hold,x
        bne wait                ; the effects have the voice
        ldy #7                  ; octave = 7 - shifts
@oct:   cmp #12
        bcc @semi
        sbc #12
        dey
        bpl @oct                ; (always)
@semi:  sty t_note              ; right shifts
        tay
        lda freq_hi,y
        sta t_fhi
        lda freq_lo,y
        ldy t_note
        beq @set
@shift: lsr t_fhi
        ror a
        dey
        bne @shift
@set:   ldy sid_off,x
        sta SID+0,y
        lda t_fhi
        sta SID+1,y
        stx t_note
        lda v_ins,x
        tax                     ; X = instrument * 4
        lda INSTR,x
        and #$FE
        sta SID+4,y             ; gate off: the envelope restarts
        lda #0
        sta SID+2,y
        lda INSTR+3,x
        sta SID+3,y
        lda INSTR+1,x
        sta SID+5,y
        lda INSTR+2,x
        sta SID+6,y
        lda INSTR,x
        sta SID+4,y             ; gate on
        ldx t_note
        jmp wait
