;
;  irq_c64.s - MELEE64 machine set-up and raster interrupt (PAL).
;
;  irq_install banks the BASIC and KERNAL ROMs out for good ($01 = $35:
;  RAM + I/O), so the RAM under the KERNAL holds game data (HIBSS segment,
;  melee64.cfg), and takes over the CPU vectors at $FFFA-$FFFF.  Nothing
;  calls the KERNAL afterwards (the game reads the joysticks and the VIC
;  directly, and never exits).
;
;  NO_BATTLE (assembler define; a mode program without the battle, such
;  as the SuperMelee menu, game/res64.h): no screen flips, no digitized
;  sounds, no HIBSS / LOWBSS to clear.
;
;  COMM_SPLIT (the COMM program: a conversation's portrait): with
;  _comm_split set, the IRQ at line 251 makes the screen a multicolour
;  bitmap (at $E000, its colours at $C000, the background _comm_bg) for
;  the next frame and asks for one more IRQ at SPLIT_LINE, in character
;  row 13 (black in both: game/main_comm.c portrait_show), which makes it
;  text again ($C000, the font at $C800).  The display's on/off bit is
;  kept as the program last wrote it.  (disk_c64.s stops the IRQ while
;  it loads: COMM turns the display off for it.)
;
;  MUS_MODE (UQM64's mode programs with music, C64FULLUQMPORT.md
;  section 7.16): irq_install sets the SID's volume; disk_c64.s pauses
;  the music while it loads.
;
;  HY_MUSIC (HYPER, NO_MUSIC: its music is a file in the rare events'
;  slot, game/hymusovl_c64.s): the slot's tick each frame while
;  main_hyper.c's mus_in says the file is there.
;
;  One raster IRQ per frame at line 251 (first line of the PAL lower
;  border) increments _frame_count, which paces the game at 50 Hz / 25 sim
;  steps per second and flips the screen buffers while the beam is in the
;  border.  The CIA timer interrupts are off; RESTORE (NMI) is ignored.
;
        .export _irq_install
        .export _frame_count, _flip_pending, _flip_took
.ifndef NO_MUSIC                    ; (HYPER: its own, HY_MUSIC)
        .import _mus_tick           ; music_c64.s
.endif
.ifdef HY_MUSIC
        .import _mus_in, _gev_slot  ; main_hyper.c, gev_c64.s
.endif
.ifndef NO_BATTLE
        .import _r64_battle_flip    ; render_c64.s
        .import dig_init            ; digi_c64.s
        .import __HIBSS_RUN__, __HIBSS_SIZE__
        .import __LOWBSS_RUN__, __LOWBSS_SIZE__
.endif

RASTER_LINE = 251
.ifdef COMM_SPLIT
SPLIT_LINE  = 51 + 13 * 8 + 1       ; in character row 13
        .export _comm_split, _comm_bg
.endif
ptr     = $FB               ; free zero page (render_c64.s uses it later)

        .bss
_frame_count:   .res 1
_flip_pending:  .res 1          ; main: a drawn battle frame waits to be shown
_flip_took:     .res 1          ; frames between the last two flips
flip_last:      .res 1          ; frame_count at the last flip
flip_due:       .res 1          ; frame_count the next flip is due at
npages:         .res 1
rest:           .res 1
.ifdef COMM_SPLIT
_comm_split:    .res 1          ; a portrait above (rows 0-12)
_comm_bg:       .res 1          ; its background
split_at:       .res 1          ; 1: this IRQ is SPLIT_LINE's
.endif

        .code
_irq_install:
        sei
        lda #$7F
        sta $DC0D           ; CIA #1: disable all IRQ sources
        sta $DD0D           ; CIA #2: disable all NMI sources
        lda $DC0D           ; and acknowledge pending ones
        lda $DD0D
        lda #$35            ; RAM at $A000-$BFFF and $E000-$FFFF, I/O in
        sta $01
.ifndef NO_BATTLE
        jsr dig_init        ; which SID (the digitized sounds)
.endif
.ifdef MUS_MODE
        lda #$0F            ; the SID's volume (a mode's music; the
        sta $D418           ; battle's: sound64.c)
.endif
        lda #<irq
        sta $FFFE
        lda #>irq
        sta $FFFF
        lda #<nmi
        sta $FFFA
        lda #>nmi
        sta $FFFB

.ifndef NO_BATTLE
        ; zero HIBSS and LOWBSS (the cc65 start-up code only clears BSS)
        lda #<__HIBSS_RUN__
        ldx #>__HIBSS_RUN__
        ldy #>__HIBSS_SIZE__
        sty npages
        ldy #<__HIBSS_SIZE__
        jsr zero_mem
        lda #<__LOWBSS_RUN__
        ldx #>__LOWBSS_RUN__
        ldy #>__LOWBSS_SIZE__
        sty npages
        ldy #<__LOWBSS_SIZE__
        jsr zero_mem
.endif
        lda #RASTER_LINE
        sta $D012
        lda $D011
        and #$7F            ; raster compare bit 8 = 0
        sta $D011
        lda #$01
        sta $D01A           ; enable raster IRQ
        lda #$FF
        sta $D019           ; acknowledge
        cli
        rts

; zero npages * 256 + Y bytes from A (lo) / X (hi)
zero_mem:
        sta ptr
        stx ptr+1
        sty rest
        lda #0
        tay
@page:  ldx npages
        beq @rest
@full:  sta (ptr),y
        iny
        bne @full
        inc ptr+1
        dec npages
        jmp @page
@rest:  cpy rest
        beq @done
        sta (ptr),y
        iny
        jmp @rest
@done:  rts

FRAMES_PER_STEP = 2             ; game64.h GAME_FRAMES_PER_STEP
MAX_LAG         = 12            ; frames behind the schedule it catches up

; raster IRQ in the lower border: count frames, and show a waiting battle
; frame (r64_battle_flip: screen + sprite registers) when it is due.
; Flips are due every FRAMES_PER_STEP frames on a fixed schedule: a frame
; that comes late is shown at the next vertical blank and the next one is
; due on time again (after 1 frame), so the game keeps 25 Hz as long as
; the steps fit on average.  More than 4 frames behind (or a new battle):
; the schedule starts over.
irq:
        pha
        txa
        pha
        tya
        pha
        lda #$FF
        sta $D019           ; acknowledge VIC IRQ
.ifdef COMM_SPLIT
        lda split_at
        beq @frame
        lda #0              ; SPLIT_LINE: text from here
        sta split_at
        sta $D021           ; (first: row 13's black is the bitmap's)
        lda $D011
        and #$10
        ora #$0B
        sta $D011
        lda #$08
        sta $D016
        lda #$02
        sta $D018
        lda #RASTER_LINE
        sta $D012
        jmp @out
@frame: lda _comm_split
        beq @text
        lda $D011           ; the next frame's portrait
        and #$10
        ora #$2B
        sta $D011
        lda #$18
        sta $D016
        lda #$08
        sta $D018
        lda _comm_bg
        sta $D021
        lda #SPLIT_LINE
        sta $D012
        inc split_at
@text:
.endif
        inc _frame_count
.ifndef NO_MUSIC
        jsr _mus_tick       ; music: one tick per frame
.endif
.ifdef HY_MUSIC
        lda _mus_in         ; HYPER's music file in the slot: its tick
        beq :+
        jsr _gev_slot + 3
:
.endif
        lda _flip_pending
        beq @out
        lda _frame_count
        sec
        sbc flip_due
        bpl @due
        cmp #256 - FRAMES_PER_STEP
        bcs @out            ; due in 1 or 2 frames: not yet
        lda _frame_count    ; (far ahead: the schedule starts over)
        sta flip_due
        lda #0
@due:   jsr flip
@out:   pla
        tay
        pla
        tax
        pla
nmi:
        rti

; A = frame_count - flip_due (>= 0: due): show the waiting frame now
flip:   cmp #MAX_LAG
        bcc :+
        lda _frame_count    ; too late: start over
        sta flip_due
:       lda flip_due
        clc
        adc #FRAMES_PER_STEP
        sta flip_due
        lda _frame_count
        sec
        sbc flip_last
        sta _flip_took
.ifndef NO_BATTLE
        jsr _r64_battle_flip
.endif
        lda _frame_count
        sta flip_last
        lda #0
        sta _flip_pending
        rts

; void irq_flip_request (void): a battle frame is drawn.  Normally the
; raster IRQ shows it at the vertical blank it is due; one that comes late
; (its vertical blank has passed) is shown at once if the raster is in the
; lower or upper border, where switching the screen and the sprites does
; not tear: that saves most of the frame a slightly late step would wait.
; (frame_count is already counted for this blank: same as the IRQ flip.)
FLIP_TOP = 40               ; last upper border line safe to start in
        .export _irq_flip_request
_irq_flip_request:
        sei
        lda #1
        sta _flip_pending
        lda $D019           ; raster IRQ pending: let it run first
        lsr a
        bcs @irq
        lda $D011           ; lines 256..311: lower border
        bmi @safe
        lda $D012
        cmp #RASTER_LINE    ; lines 251..255: lower border
        bcs @safe
        cmp #FLIP_TOP       ; lines 0..39: upper border
        bcs @irq
@safe:  lda _frame_count
        sec
        sbc flip_due
        bmi @irq            ; not due yet: the raster IRQ shows it
        jsr flip
@irq:   cli
        rts
