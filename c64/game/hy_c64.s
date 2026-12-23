;
;  hy_c64.s - hyperspace's simulation, the C64's speed-ups
;  (game/hyper64.c, which has the same in C for the host).
;

        .exportzp _rs_base, _rs_n, _rs_lo, _rs_min_y, _rs_max_y
        .exportzp _rs_min_x, _rs_max_x, _rs_out
        .export _rs_scan
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

HY_MAX_RADAR = 32                   ; hyper64.h
STAR_SIZE = 8                       ; star64 (data/stars64.h): x, y, 4 bytes

        .zeropage                   ; (hyper.cfg: $1C..; disk_c64.s
                                    ; saves it over a load)
_rs_base:   .res 2
_rs_n:      .res 2
_rs_lo:     .res 2
_rs_min_y:  .res 2
_rs_max_y:  .res 2
_rs_min_x:  .res 2
_rs_max_x:  .res 2
_rs_out:    .res 2
cnt:        .res 1

        .code

; ph_u8 rs_scan (void): from star rs_lo of the rs_n at rs_base, in the
; order of y, the indices of those with y in rs_min_y .. rs_max_y and x
; in rs_min_x .. rs_max_x (signed), at most HY_MAX_RADAR, to rs_out;
; up to the first star with y > rs_max_y.  Returns how many there are.
_rs_scan:
        lda _rs_lo                  ; tmp2:tmp1 = i
        sta tmp1
        asl a
        sta ptr1
        lda _rs_lo + 1
        sta tmp2
        rol a
        sta ptr1 + 1
        asl ptr1                    ; ptr1 = rs_base + i * 8
        rol ptr1 + 1
        asl ptr1
        rol ptr1 + 1
        lda ptr1
        clc
        adc _rs_base
        sta ptr1
        lda ptr1 + 1
        adc _rs_base + 1
        sta ptr1 + 1
        lda _rs_out
        sta ptr2
        lda _rs_out + 1
        sta ptr2 + 1
        lda #0
        sta cnt

@loop:  lda tmp1                    ; i < rs_n
        cmp _rs_n
        lda tmp2
        sbc _rs_n + 1
        bcs @done
        ldy #2                      ; y <= rs_max_y, else the end
        lda _rs_max_y
        sec
        sbc (ptr1),y
        iny
        lda _rs_max_y + 1
        sbc (ptr1),y
        bvc :+
        eor #$80
:       bmi @done
        dey                         ; y >= rs_min_y
        lda (ptr1),y
        sec
        sbc _rs_min_y
        iny
        lda (ptr1),y
        sbc _rs_min_y + 1
        bvc :+
        eor #$80
:       bmi @next
        ldy #0                      ; x >= rs_min_x
        lda (ptr1),y
        sec
        sbc _rs_min_x
        iny
        lda (ptr1),y
        sbc _rs_min_x + 1
        bvc :+
        eor #$80
:       bmi @next
        dey                         ; x <= rs_max_x
        lda _rs_max_x
        sec
        sbc (ptr1),y
        iny
        lda _rs_max_x + 1
        sbc (ptr1),y
        bvc :+
        eor #$80
:       bmi @next
        lda cnt                     ; one more, if there is room
        cmp #HY_MAX_RADAR
        bcs @next
        asl a
        tay
        lda tmp1
        sta (ptr2),y
        iny
        lda tmp2
        sta (ptr2),y
        inc cnt
@next:  lda ptr1
        clc
        adc #STAR_SIZE
        sta ptr1
        bcc :+
        inc ptr1 + 1
:       inc tmp1
        bne @loop
        inc tmp2
        jmp @loop
@done:  lda cnt
        ldx #0
        rts

; ---------------------------------------------------------------------------
; ph_u16 __fastcall__ cv_div (ph_u32 l): (l * 625 + cv_add) / cv_den, for
; l < 2^18 and cv_den < 2^15, so that the quotient is 16 bits: the
; LOGX_TO_UNIVERSE and LOGY_TO_UNIVERSE of gstate64.c
        .export _cv_div
        .exportzp _cv_add, _cv_den
        .importzp sreg, ptr3, ptr4

n0 = ptr1                           ; n = l * 625 + cv_add, then R:Q
n1 = ptr1 + 1
n2 = ptr2
n3 = ptr2 + 1
t0 = ptr3                           ; t = l << k
t1 = ptr3 + 1
t2 = ptr4
t3 = ptr4 + 1

        .zeropage
_cv_add:    .res 2
_cv_den:    .res 2

        .code
_cv_div:
        sta n0
        sta t0
        stx n1
        stx t1
        lda sreg
        sta n2
        sta t2
        lda sreg + 1
        sta n3
        sta t3
        ldy #4                      ; 625 = 1 + 16 + 32 + 64 + 512
        jsr cv_shl
        jsr cv_addt
        ldy #1
        jsr cv_shl
        jsr cv_addt
        ldy #1
        jsr cv_shl
        jsr cv_addt
        ldy #3
        jsr cv_shl
        jsr cv_addt
        clc                         ; + cv_add
        lda n0
        adc _cv_add
        sta n0
        lda n1
        adc _cv_add + 1
        sta n1
        bcc :+
        inc n2
        bne :+
        inc n3
:       ldy #16                     ; R = n3:n2 < cv_den: 16 quotient bits
@div:   asl n0
        rol n1
        rol n2
        rol n3
        lda n2
        sec
        sbc _cv_den
        tax
        lda n3
        sbc _cv_den + 1
        bcc @no
        sta n3
        stx n2
        inc n0                      ; (bit 0 was shifted clear)
@no:    dey
        bne @div
        lda n0
        ldx n1
        rts

cv_shl: asl t0                      ; t <<= Y
        rol t1
        rol t2
        rol t3
        dey
        bne cv_shl
        rts

cv_addt:
        clc                         ; n += t
        lda n0
        adc t0
        sta n0
        lda n1
        adc t1
        sta n1
        lda n2
        adc t2
        sta n2
        lda n3
        adc t3
        sta n3
        rts

; ---------------------------------------------------------------------------
; ph_u16 __fastcall__ cv_lx (ph_u32 l), cv_ly (ph_u32 l): cv_div (l) with
; X's constants (4992, 9984) or Y's (6000, 12000), l < 2^18; from the
; last one's quotient and remainder when l is within 32 of it (the
; flagship's place, several times a frame), else cv_div afresh
        .export _cv_lx, _cv_ly

        .bss                        ; (zeroed at start: none yet)
cv_ok:  .res 2                      ; [0] X, [1] Y: the state is good
cv_l0:  .res 2                      ; the last l
cv_l1:  .res 2
cv_l2:  .res 2
cv_q0:  .res 2                      ; its quotient
cv_q1:  .res 2
cv_r0:  .res 2                      ; its remainder (< cv_den, >= 0)
cv_r1:  .res 2

        .zeropage
cvi:    .res 1                      ; 0: X, 1: Y
cl0:    .res 1                      ; l
cl1:    .res 1
cl2:    .res 1
cd0:    .res 1                      ; d = l - the last, then r
cd1:    .res 1
ct0:    .res 1                      ; d * 625
ct1:    .res 1
cs0:    .res 1                      ; d << k
cs1:    .res 1

        .rodata
cv_addl: .byte <4992, <6000
cv_addh: .byte >4992, >6000
cv_denl: .byte <9984, <12000
cv_denh: .byte >9984, >12000

        .code
_cv_lx: ldy #0
        .byte $2C                   ; (bit abs: skips the ldy)
_cv_ly: ldy #1
        sty cvi
        sta cl0
        stx cl1
        lda sreg
        sta cl2
        lda cv_ok,y
        beq @fj
        sec                         ; d = l - the last (24 bits)
        lda cl0
        sbc cv_l0,y
        sta cd0
        lda cl1
        sbc cv_l1,y
        sta cd1
        lda cl2
        sbc cv_l2,y
        beq @pos
        cmp #$FF
        bne @fj
        lda cd1                     ; -32 .. -1?
        cmp #$FF
        bne @fj
        lda cd0
        cmp #$E0
        bcc @fj
        bcs @near
@pos:   lda cd1                     ; 0 .. 32?
        bne @fj
        lda cd0
        beq @same
        cmp #33
        bcc @near
@fj:    jmp @far
@same:  lda cv_q0,y                  ; the last one again
        ldx cv_q1,y
        rts
@near:  lda cd0                     ; t = d, s = d << 4
        sta ct0
        sta cs0
        lda cd1
        sta ct1
        sta cs1
        ldx #4
        jsr cv_sh
        jsr cv_ad                   ; + 16 d
        ldx #1
        jsr cv_sh
        jsr cv_ad                   ; + 32 d
        ldx #1
        jsr cv_sh
        jsr cv_ad                   ; + 64 d
        ldx #3
        jsr cv_sh
        jsr cv_ad                   ; + 512 d: 625 d (|d| <= 32: 16 bits)
        ldy cvi
        clc                         ; r += 625 d (-20000 .. 31999)
        lda cv_r0,y
        adc ct0
        sta cd0
        lda cv_r1,y
        adc ct1
        sta cd1
@dn:    lda cd1                     ; r < 0: r += den, q -= 1
        bpl @up
        clc
        lda cd0
        adc cv_denl,y
        sta cd0
        lda cd1
        adc cv_denh,y
        sta cd1
        lda cv_q0,y
        bne :+
        lda cv_q1,y
        sec
        sbc #1
        sta cv_q1,y
:       lda cv_q0,y
        sec
        sbc #1
        sta cv_q0,y
        jmp @dn
@up:    sec                         ; r >= den: r -= den, q += 1
        lda cd0
        sbc cv_denl,y
        tax
        lda cd1
        sbc cv_denh,y
        bcc @keep
        sta cd1
        stx cd0
        lda cv_q0,y
        clc
        adc #1
        sta cv_q0,y
        lda cv_q1,y
        adc #0
        sta cv_q1,y
        jmp @up
@keep:  lda cd0
        sta cv_r0,y
        lda cd1
        sta cv_r1,y
        jmp @done

@far:   lda cv_addl,y               ; afresh: cv_div, its remainder too
        sta _cv_add
        lda cv_addh,y
        sta _cv_add + 1
        lda cv_denl,y
        sta _cv_den
        lda cv_denh,y
        sta _cv_den + 1
        lda cl2
        sta sreg
        lda #0
        sta sreg + 1
        lda cl0
        ldx cl1
        jsr _cv_div
        ldy cvi
        sta cv_q0,y
        txa
        sta cv_q1,y
        lda n2                      ; (cv_div's R: the remainder)
        sta cv_r0,y
        lda n3
        sta cv_r1,y
        lda #1
        sta cv_ok,y
@done:  lda cl0                     ; the last l: this one
        sta cv_l0,y
        lda cl1
        sta cv_l1,y
        lda cl2
        sta cv_l2,y
        lda cv_q0,y
        pha
        lda cv_q1,y
        tax
        pla
        rts

cv_sh:  asl cs0                     ; s <<= X
        rol cs1
        dex
        bne cv_sh
        rts

cv_ad:  clc                         ; t += s
        lda ct0
        adc cs0
        sta ct0
        lda ct1
        adc cs1
        sta ct1
        rts

; ---------------------------------------------------------------------------
; void __fastcall__ hy_dec (ph_u16 v): v's hy_decn (1 .. 5) decimal digits
; to hy_dig, by subtracting the powers of ten: the first takes what is
; left over (hyrender64.c fmt_u's loop, its count a byte as there)
        .export _hy_dec
        .exportzp _hy_decn, _hy_dig

        .zeropage
_hy_decn:   .res 1
_hy_dig:    .res 5
dv0:        .res 1
dv1:        .res 1
dvt:        .res 1

        .rodata
p10l:   .byte <10000, <1000, <100, <10, <1
p10h:   .byte >10000, >1000, >100, >10, >1

        .code
_hy_dec:
        sta dv0
        stx dv1
        lda #5
        sec
        sbc _hy_decn
        tay                         ; the first power
        ldx #0                      ; the digit
@dig:   lda #0
        sta _hy_dig,x
@sub:   lda dv0
        sec
        sbc p10l,y
        sta dvt
        lda dv1
        sbc p10h,y
        bcc @next
        sta dv1
        lda dvt
        sta dv0
        inc _hy_dig,x
        jmp @sub
@next:  inx
        iny
        cpy #5
        bne @dig
        rts

; ---------------------------------------------------------------------------
; void hr_coord (void): the panel's coordinate hc_k (0: X, 1: Y) from
; hc_old to hc_u, its 4 digits ("X  123.4": columns 3, 4, 5, 7).  A step
; of 9 at most is made on the digits it shows (cdig, with the carry)
; when they are (cdig_ok bit k: hc_old 0 .. 9999), and u is 0 .. 9999;
; else hy_dec's (hyrender64.c put_coord's model)
        .export _hr_coord, _hc_u, _hc_old, _hc_k, _cdig_ok
        .import _glyph

SCREEN  = $C000
P_COL   = 30
P_X     = 3
P_Y     = 4

        .bss
_hc_u:      .res 2
_hc_old:    .res 2
_hc_k:      .res 1
_cdig_ok:   .res 1
cdig:       .res 8                  ; 4 for each

        .rodata
hc_bit: .byte 1, 2
hc_atl: .byte <(SCREEN + P_X * 40 + P_COL + 3), <(SCREEN + P_Y * 40 + P_COL + 3)
hc_ath: .byte >(SCREEN + P_X * 40 + P_COL + 3), >(SCREEN + P_Y * 40 + P_COL + 3)

        .code
; C clear if hc_u is 0 .. 9999 (unsigned: C set for 10000 ..)
hc_in:  lda _hc_u
        cmp #<10000
        lda _hc_u + 1
        sbc #>10000
        rts

_hr_coord:
        ldx _hc_k
        lda _cdig_ok
        and hc_bit,x
        beq @full
        jsr hc_in
        bcs @full
        lda _hc_u                   ; d + 9 = u - old + 9: 0 .. 18?
        sec
        sbc _hc_old
        tay
        lda _hc_u + 1
        sbc _hc_old + 1
        tax
        tya
        clc
        adc #9
        sta dvt
        txa
        adc #0
        bne @full
        lda dvt
        cmp #19
        bcs @full
        lda _hc_k                   ; Y: the last digit's
        asl a
        asl a
        ora #3
        tay
        lda cdig,y                  ; t = it + d: -9 .. 18
        clc
        adc dvt
        sec
        sbc #9
        bmi @bor
        cmp #10
        bcc @st
        sbc #10                     ; (C set)
@cy:    sta cdig,y                  ; the carry up
        dey
        lda cdig,y
        clc
        adc #1
        cmp #10
        bne @st
        lda #0
        beq @cy                     ; (always)
@bor:   clc
        adc #10
@by:    sta cdig,y                  ; the borrow up
        dey
        lda cdig,y
        sec
        sbc #1
        bcs @st
        lda #9
        bcc @by                     ; (always)
@st:    sta cdig,y
        jmp @show

@full:  lda #4
        sta _hy_decn
        lda _hc_u
        ldx _hc_u + 1
        jsr _hy_dec
        lda _hc_k
        asl a
        asl a
        tay
        ldx #0
@cp:    lda _hy_dig,x
        sta cdig,y
        iny
        inx
        cpx #4
        bne @cp
        ldx _hc_k
        lda hc_bit,x
        eor #$FF
        and _cdig_ok
        sta _cdig_ok
        jsr hc_in
        bcs @show
        lda hc_bit,x
        ora _cdig_ok
        sta _cdig_ok

@show:  ldx _hc_k                   ; the glyphs '0' + digit
        lda hc_atl,x
        sta ptr1
        lda hc_ath,x
        sta ptr1 + 1
        txa
        asl a
        asl a
        tax
        ldy #0
@g:     lda cdig,x
        stx dvt
        tax
        lda _glyph + 16,x
        ldx dvt
        sta (ptr1),y
        inx
        iny
        cpy #3
        bne :+
        iny                         ; (the point)
:       cpy #5
        bne @g
        rts

; ---------------------------------------------------------------------------
; unsigned long hy_cyc (void): CIA 2's timers (A the low word, B counting
; its underflows) as one count, inverted to count up; B read before and
; after A, again if it changed (main_hyper.c starts the timers)
        .export _hy_cyc
        .importzp sreg

_hy_cyc:
@again: ldy $DD06
        lda $DD07
        sta cyt
        ldx $DD05
        lda $DD04
        cpy $DD06
        bne @again
        pha
        lda cyt
        cmp $DD07
        bne @pull
        eor #$FF
        sta sreg + 1
        tya
        eor #$FF
        sta sreg
        txa
        eor #$FF
        tax
        pla
        eor #$FF
        rts
@pull:  pla
        jmp @again

        .bss
cyt:    .res 1
        .code

; ---------------------------------------------------------------------------
; ph_i16 __fastcall__ hr_scrx (ph_i32 lx), hr_scry (ph_i32 ly): the
; sprite's offset from the play area's centre, scale78 (fl4 (lx -
; g_uqm.log_x)) (hyrender64.c spr_put): fl4 is floor (d / 4), its low 16
; bits from d's low 18; scale78 (v) is v - ceil (v / 8), v - ((v + 7) >> 3)
; with v's sign shifted in (v + 7 may pass 32767)
        .export _hr_scrx, _hr_scry, _hy_dlx, _hy_dly

RES_GAME = $B6E0                    ; res64.h
UG_LOG_X = 794                      ; offsetof (uqm_game, log_x)
UG_LOG_Y = 798                      ; log_y: (the next)
LOG     = RES_GAME + UG_LOG_X

; ph_i16 __fastcall__ hy_dlx (ph_i32 lx), hy_dly (ph_i32 ly): fl4 (lx -
; g_uqm.log_x) as a ph_i16 (hyper64.c collisions), the first step above
_hy_dlx:
        ldy #0
        beq dl                      ; (always)
_hy_dly:
        ldy #UG_LOG_Y - UG_LOG_X
dl:     jsr fl4d
        ldx tmp2
        lda tmp1
        rts

_hr_scrx:
        ldy #0
        beq scr                     ; (always)
_hr_scry:
        ldy #UG_LOG_Y - UG_LOG_X
scr:    jsr fl4d
        jmp s78

fl4d:   sec                         ; d = l - log
        sbc LOG,y
        sta tmp1
        txa
        sbc LOG + 1,y
        sta tmp2
        lda sreg
        sbc LOG + 2,y
        lsr a                       ; v = d >> 2: tmp2, tmp1
        ror tmp2
        ror tmp1
        lsr a
        ror tmp2
        ror tmp1
        rts

s78:    clc                         ; t = v + 7: tmp4, tmp3
        lda tmp1
        adc #7
        sta tmp3
        lda tmp2
        adc #0
        sta tmp4
        ldx #3                      ; t >>= 3, v's sign in
@sh:    lda tmp2
        asl a
        ror tmp4
        ror tmp3
        dex
        bne @sh
        sec                         ; v - t
        lda tmp1
        sbc tmp3
        tay
        lda tmp2
        sbc tmp4
        tax
        tya
        rts

; ---------------------------------------------------------------------------
; ph_u8 hy_stars_in (void): the radar list's stars on the screen
; (hyper64.c seed_universe): of hs_n indices at hs_p (ph_u16, into the
; table at fs_base), those with (x - hs_bx) <= 2 * SX_R and (y - hs_by)
; <= 2 * SY_R, both unsigned; their places in the list to hs_hit, their
; count returned
        .export _hy_stars_in, _hs_hit
        .exportzp _hs_p, _hs_n, _hs_bx, _hs_by
        .importzp _fs_base

SX_R    = 42                        ; XOFFS / NUM_RADAR_SCREENS
SY_R    = 33                        ; YOFFS / NUM_RADAR_SCREENS

        .zeropage
_hs_p:      .res 2
_hs_n:      .res 1
_hs_bx:     .res 2
_hs_by:     .res 2
hs_i:       .res 1
hs_k:       .res 1

        .segment "CEBSS"            ; (hyper.cfg: written before read)
_hs_hit:    .res HY_MAX_RADAR
        .bss

        .code
_hy_stars_in:
        lda #0
        sta hs_k
        sta hs_i
@next:  lda hs_i
        cmp _hs_n
        bcs @out
        asl a
        tay
        lda (_hs_p),y               ; ptr1 = fs_base + index * 8
        sta ptr1
        iny
        lda (_hs_p),y
        asl ptr1
        rol a
        asl ptr1
        rol a
        asl ptr1
        rol a
        tax
        clc
        lda ptr1
        adc _fs_base
        sta ptr1
        txa
        adc _fs_base + 1
        sta ptr1 + 1
        ldy #0                      ; x - bx <= 2 SX_R?
        lda (ptr1),y
        sec
        sbc _hs_bx
        tax
        iny
        lda (ptr1),y
        sbc _hs_bx + 1
        bne @skip
        cpx #2 * SX_R + 1
        bcs @skip
        iny                         ; y - by <= 2 SY_R?
        lda (ptr1),y
        sec
        sbc _hs_by
        tax
        iny
        lda (ptr1),y
        sbc _hs_by + 1
        bne @skip
        cpx #2 * SY_R + 1
        bcs @skip
        lda hs_i
        ldx hs_k
        sta _hs_hit,x
        inc hs_k
@skip:  inc hs_i
        jmp @next
@out:   lda hs_k
        ldx #0
        rts

; ---------------------------------------------------------------------------
; ph_i16 hy_ux (void), hy_uy (void): LOGX_TO_UNIVERSE (g_uqm.log_x),
; LOGY_TO_UNIVERSE (g_uqm.log_y) (gstate64.c), cv_lx / cv_ly directly
; when the value is in their range (0 .. $3FFFF)
        .export _hy_ux, _hy_uy
        .import _LOGX_TO_UNIVERSE, _LOGY_TO_UNIVERSE

MAX_Y_U = 9999                      ; MAX_Y_UNIVERSE

_hy_ux: ldy #0
        jsr lg_eax
        bcs @c
        jmp _cv_lx
@c:     jmp _LOGX_TO_UNIVERSE

_hy_uy: ldy #UG_LOG_Y - UG_LOG_X
        jsr lg_eax
        bcs @c
        jsr _cv_ly
        sta tmp1                    ; MAX_Y_UNIVERSE - it
        stx tmp2
        sec
        lda #<MAX_Y_U
        sbc tmp1
        tay
        lda #>MAX_Y_U
        sbc tmp2
        tax
        tya
        rts
@c:     jmp _LOGY_TO_UNIVERSE

; the log value at LOG + Y to A/X/sreg; C clear if in 0 .. $3FFFF
lg_eax: lda LOG + 3,y
        sta sreg + 1
        lda LOG + 2,y
        sta sreg
        lda LOG,y
        ldx LOG + 1,y
        pha
        lda sreg + 1
        bne @out
        lda sreg
        cmp #4
        pla
        rts
@out:   pla
        sec
        rts
