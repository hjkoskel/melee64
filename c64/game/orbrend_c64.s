;
;  orbrend_c64.s - ORBIT's turning planet's picture (game/orbsph64.h):
;  the overlay orbsph's segment ORBREND, run at ORB_REND (under the I/O:
;  called with it out and interrupts off, game/orbtick_c64.s).
;
;  ORB_REND + 0: the tick, each frame's first (orb_tick): the turn's 5
;      frames: the next column's picture's top half into the hidden
;      sprites, its bottom half, nothing, nothing, then it is shown.
;  ORB_REND + 3: void __fastcall__ orb_rend_half (ph_u8 h): half h
;      (0: the top sprite row's sphere rows, 1: the bottom's) of the
;      picture at column orb_rend_rn into sprites orb_rend_back.
;
;  A sphere row's records (orbsph64.h): each sprite byte
;      ((m[p0] << 6 | m[p1] << 4 | m[p2] << 2 | m[p3]) & mask) at its
;  offset, m the row's map row from the column on (its 2-bit colours).
;
        .export _orb_rend_rot, _orb_rend_rn, _orb_rend_dir
        .export _orb_rend_back, _orb_rend_phase, _orb_rend_half

SPR   = $C400
P0    = $C700
P1    = $C800
P2    = $C900
P3    = $CA00
MSK   = $CB00
DST   = $CC00
RT    = $CF80                       ; each row's records' end,
NROWS = 33                          ; (data/sphere64.h SPH_SY)
SPLIT = 17                          ; (21 - SPH_OY: the top sprite row's)
RTE   = RT                          ; ... its last record + 1
RTL   = RT + NROWS                  ; ... its map row
RTH   = RT + 2 * NROWS
HW    = 121                         ; the half map's columns
PTRS  = $C3F8                       ; the sprite pointers
BLOCK = 16

        .segment "ORBREND"

        jmp tick
        jmp _orb_rend_half

_orb_rend_rot:   .byte 0            ; the column shown at the left
_orb_rend_rn:    .byte 0            ; the next one's
_orb_rend_dir:   .byte 1            ; 1, HW - 1
_orb_rend_back:  .byte 0            ; the hidden sprites (0, 1)
_orb_rend_phase: .byte 0            ; frames since the last shown
hh:     .byte 0
jend:   .byte 0
jj:     .byte 0
ys:     .byte 0

tick:   inc _orb_rend_phase
        lda _orb_rend_phase
        cmp #1
        bne t_2
        clc                         ; the next column
        lda _orb_rend_rot
        adc _orb_rend_dir
        cmp #HW
        bcc :+
        sbc #HW
:       sta _orb_rend_rn
        lda #0
        beq _orb_rend_half
t_2:    cmp #2
        bne t_5
        lda #1
        bne _orb_rend_half
t_5:    cmp #5
        bcc t_done
        lda #0
        sta _orb_rend_phase
        lda _orb_rend_rn
        sta _orb_rend_rot
        ldx _orb_rend_back          ; shown: the hidden ones
        lda bfirst,x
        ldx #0
:       sta PTRS,x
        clc
        adc #1
        inx
        cpx #6
        bne :-
        lda _orb_rend_back
        eor #1
        sta _orb_rend_back
t_done: rts

bfirst: .byte BLOCK, BLOCK + 6

; A: the half
_orb_rend_half:
        sta hh
        lda _orb_rend_back          ; its sprites' first byte
        asl a
        ora hh
        tax
        lda blo,x
        sta st + 1
        lda bhi,x
        sta st + 2
        ldx hh                      ; its rows
        lda hend,x
        sta jend
        lda #0
        cpx #0
        beq :+
        lda RTE + SPLIT - 1         ; (half 1 starts after the top's)
:       sta ys
        lda hfirst,x
        tax
row:    clc                         ; the row's map from the column on
        lda RTL,x
        adc _orb_rend_rn
        sta m0 + 1
        sta m1 + 1
        sta m2 + 1
        sta m3 + 1
        lda RTH,x
        adc #0
        sta m0 + 2
        sta m1 + 2
        sta m2 + 2
        sta m3 + 2
        lda RTE,x
        sta e + 1
        stx jj
        ldy ys
        cpy e + 1
        beq next
byte:   ldx P0,y
m0:     lda $FFFF,x
        asl a
        asl a
        ldx P1,y
m1:     ora $FFFF,x
        asl a
        asl a
        ldx P2,y
m2:     ora $FFFF,x
        asl a
        asl a
        ldx P3,y
m3:     ora $FFFF,x
        and MSK,y
        ldx DST,y
st:     sta $FFFF,x
        iny
e:      cpy #0
        bne byte
next:   sty ys
        ldx jj
        inx
        cpx jend
        bne row
        rts

; the sprites' halves: 2 pictures (384 bytes), the bottom row 192 on
blo:    .byte <SPR, <(SPR + 192), <(SPR + 384), <(SPR + 576)
bhi:    .byte >SPR, >(SPR + 192), >(SPR + 384), >(SPR + 576)
hfirst: .byte 0, SPLIT
hend:   .byte SPLIT, NROWS
