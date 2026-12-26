;
;  topo_c64.s - game/topo64.c's rows on the C64 (TOPO_ASM: the LANDER
;  program's overlay, lndtopo): DeltaTopography's row of the faults,
;  DitherMap's and ValidateMap's, as the C's (the host's: topocheck,
;  test_lander).  The C makes the faults and the craters; these do the
;  work of each of the map's 75 rows, which was 85 of the 94 million
;  cycles of a cratered world's map in C.
;
;  void topo_asm_init (void): the work's addresses (topo_acc, topo_row)
;      into the code below, the faults' sums cleared.
;  void __fastcall__ topo_faults_init (ph_u16 num): the faults made
;      (DeltaTopography's TFB_Randoms), topo_base0.
;  void topo_faults_row (void): topo_row = the faults' sum (topo_base0,
;      +-2 depth in each fault's [l0, l1), wrapping), clamped to -128 ..
;      127; the fault lines a row on (gentopo.c's LineDDA).  topo_acc's
;      W + 1 sums: their low bytes, then their high bytes, cleared again.
;      The faults in work A (page aligned), in topo64.c's form.
;  void topo_dither_row (void): DitherMap's row (a TFB_Random for every
;      4 cells, its bytes from the lowest).
;  void topo_validate_row (void): ValidateMap's row (topo_last: the cell
;      before).
;  void __fastcall__ topo_craters_row (ph_u8 y): MakeCrater's spans of
;      row y: the craters starting there join topo_act, each one's span
;      (topo_spans, its distance from the centre's row) rim, inner, rim,
;      the crater gone after its last row.
;
;  TOPO_HALF (ORBIT's overlay orbtopo: topo64.c topo_half):
;  The dither's and the validation's rows are RW cells (W / 2).
;  void topo_faults_double (void): each line's step made two rows' (x +=
;      q, + 1 when f < r, f = (f - r) mod DY twice is x += q2, + 1 when
;      f < r2, f = (f - r2) mod DY: q2 = 2 q + 2 r / DY, r2 = 2 r mod
;      DY), after row 1's.
;  void topo_compact (void): topo_row[i] = topo_row[2 i], i < 121.
;  ph_u8 topo_cr_skip: not 0, topo_craters_row's row not drawn (its
;      craters only join and leave: an odd row).
;
;  ptr1 .. ptr4 and tmp1 .. tmp4 are cc65's scratch zero page; TFB_Random
;  (RAND_FAST) uses ptr1 .. tmp3 too (the callers keep nothing there).
;
        .importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4, sreg
        .import _topo_flt, _topo_row, _topo_nf, _topo_depth
        .import _topo_base0, _topo_last, _topo_acc
        .import _topo_dith_i, _topo_dith_r
        .import _topo_crt, _topo_spans, _topo_first, _topo_act, _topo_nact
        .import _TFB_Random
        .export _topo_asm_init, _topo_faults_init, _topo_faults_row
        .export _topo_dither_row
        .export _topo_validate_row, _topo_craters_row
.ifdef TOPO_HALF
        .export _topo_faults_double, _topo_compact, _topo_cr_skip
.endif

W  = 242                            ; MAP_WIDTH
H  = 75                             ; MAP_HEIGHT
DY = (H - 1) * 2                    ; DELTA_Y
.ifdef TOPO_HALF
RW = W / 2                          ; the half map's rows (121)
.else
RW = W
.endif

; a fault's bits (topo64.c's; 2-3, 4-5 the steep lines' m, 7 -depth)
LEFT0  = 1
LEFT1  = 2

DITHER = 8                          ; DITHER_VARIANCE (1 << (6 - 3))

; a crater (topo64.c's crater)
CA    = 0                           ; its centre
CB    = 1
CHALF = 2
CNEXT = 3                           ; the next one starting on its row
CSPAN = 4                           ; its spans' offset (16 bits)
NONE  = $FF

        .bss
cnt:    .res 2                      ; the faults left
page:   .res 1                      ; the chunk's first page
fy:     .res 1                      ; the fault (making them)
sgn:    .res 1                      ; ... depth's sign (bit 7)
lr:     .res 1                      ; ... a line's r, q, m
lq:     .res 1
lm:     .res 1
cx:     .res 1                      ; the cell (dither)
lst:    .res 1                      ; the cell before (validate)
cur:    .res 1
dd:     .res 1
cy:     .res 1                      ; the row (craters)
ci:     .res 1                      ; ... topo_act's index
cb:     .res 1                      ; ... the crater's centre row
.ifdef TOPO_HALF
_topo_cr_skip: .res 1               ; not 0: the row's craters not drawn
.endif
lf:     .res 1                      ; ... its span
rt:     .res 1
npix:   .res 1                      ; ... its rim's pixels
rim:    .res 1                      ; ... 4 depth, and -4 depth inside
inner:  .res 1
q0:     .res 1                      ; (6 k)
q1:     .res 1
q2:     .res 1
q3:     .res 1

        .code

; the address in A/X into an instruction's operand
        .macro patch site
        sta site + 1
        stx site + 2
        .endmacro

_topo_asm_init:
        lda _topo_acc               ; the sums' low bytes
        ldx _topo_acc + 1
        patch a_lo1
        patch a_lo1s
        patch a_lo2
        patch a_lo2s
        patch a_lo3
        patch a_lo3s
        patch a_lo4
        patch a_lo4s
        patch a_lo5
        patch s_lo
        patch s_lz
        patch c_lo
        clc                         ; their high bytes
        adc #W + 1
        bcc :+
        inx
:       patch a_hi1
        patch a_hi2
        patch a_hi3
        patch a_hi4
        patch a_hi5
        patch s_hi
        patch s_hz
        patch c_hi
        lda _topo_row
        ldx _topo_row + 1
        patch r_sum
        patch r_vl
        patch r_vl2
        patch r_vs
.ifdef TOPO_HALF
        patch r_c1
        patch r_c2
.endif
        jsr dpatch
        ldx #W                      ; the sums cleared
        lda #0
c_lo:   sta $FFFF,x
c_hi:   sta $FFFF,x
        dex
        cpx #$FF
        bne c_lo
        rts

; --- DeltaTopography's row ----------------------------------------------

; the faults: work A (topo_flt, page aligned) in chunks of 256 faults, 10
; pages each, a field a page (topo64.c fault_put: the lines' form)
F_X0  = 0                           ; l0's x (0 .. W - 1)
F_X1L = 1                           ; l1's x (1 .. 2 W - 1)
F_X1H = 2
F_G0  = 3                           ; l0's g, r, q
F_R0  = 4
F_Q0  = 5
F_G1  = 6                           ; l1's
F_R1  = 7
F_Q1  = 8
F_FL  = 9                           ; the bits
NFLD  = 10

; zero page: the row's (no calls in it)
bas  = ptr1                         ; the row's sum
fl   = tmp3                         ; the fault's bits
blo  = tmp4                         ; l1's x, low
; ... the faults' making's (after its TFB_Randoms)
x0t  = tmp1                         ; l0's top, bottom
x0b  = tmp2
bt   = tmp3                         ; the bits
dl   = ptr1                         ; a line's |bot - top|
dh   = ptr1 + 1
tl   = ptr2                         ; ... its copy (q)
th   = ptr2 + 1
t1l  = ptr3                         ; l1's top, bottom
t1h  = ptr3 + 1
b1l  = ptr4
b1h  = ptr4 + 1

; op field f of the fault Y: its page set for each chunk (patch_fields)
nsites .set 0
        .macro fld op, f
        .local site
site:   op a:$FF00,y
        .ident (.sprintf ("fsite%d", nsites)) = site
        .ident (.sprintf ("ffld%d", nsites)) = f
nsites  .set nsites + 1
        .endmacro

; each fault (topo_nf, 256 a chunk) with Y its index in its chunk and
; the fields' pages patched: the body at A/X, ending with jmp fnext
each:   sta fbody + 1
        stx fbody + 2
        lda _topo_nf
        sta cnt
        lda _topo_nf + 1
        sta cnt + 1
        ora cnt
        beq e_done
        lda _topo_flt + 1           ; the first chunk's first page
        sta page
e_chunk:
        lda page
        jsr patch_fields
        lda cnt + 1                 ; 256 or more: 256 (0), the rest
        beq :+
        lda #0
        beq :++
:       lda cnt
:       sta e_n + 1
        ldy #0
fbody:  jmp $FFFF
fnext:  iny
e_n:    cpy #0
        bne fbody
        lda cnt + 1                 ; the chunk done: the next one
        beq e_done                  ; (fewer than 256 were left)
        dec cnt + 1
        lda cnt
        ora cnt + 1
        beq e_done
        lda page
        clc
        adc #NFLD
        sta page
        jmp e_chunk
e_done: rts

; void __fastcall__ topo_faults_init (ph_u16 num): the faults
; (DeltaTopography's random numbers) in the form above, topo_base0 (the
; faults' -+depth summed); the first row takes the steep lines' m back
_topo_faults_init:
        sta _topo_nf
        stx _topo_nf + 1
        lda #0
        sta _topo_base0
        sta _topo_base0 + 1
        sta sgn
        lda #<fixone
        sta fend + 1
        lda #>fixone
        sta fend + 2
        lda #<init1
        ldx #>init1
        jmp each

init1:  sty fy
        jsr _TFB_Random             ; bit 0 clear: depth's sign turns
        lsr a
        bcs :+
        lda sgn
        eor #$80
        sta sgn
:       jsr _TFB_Random
        cmp #W                      ; l0: low byte % W to high's % W
        bcc :+
        sbc #W
:       sta x0t
        txa
        cmp #W
        bcc :+
        sbc #W
:       sta x0b
        lda sreg                    ; l1: (the high word's) % (W - 1)
        cmp #W - 1                  ; + l0's + 1
        bcc :+
        sbc #W - 1
:       sec
        adc x0t
        sta t1l
        lda #0
        adc #0
        sta t1h
        lda sreg + 1
        cmp #W - 1
        bcc :+
        sbc #W - 1
:       sec
        adc x0b
        sta b1l
        lda #0
        adc #0
        sta b1h
        lda sgn                     ; topo_base0 += -depth: +depth
        sta bt
        bmi :+
        sec
        lda _topo_base0
        sbc _topo_depth
        sta _topo_base0
        bcs :++
        dec _topo_base0 + 1
        bcc :++
:       clc
        lda _topo_base0
        adc _topo_depth
        sta _topo_base0
        bcc :+
        inc _topo_base0 + 1
:       lda #0                      ; l0
        sta dh
        lda x0b
        sec
        sbc x0t
        bcs :+
        eor #$FF                    ; (C clear: top - bot)
        adc #1
        inc bt                      ; LEFT0
:       sta dl
        jsr lform
        ldy fy
        fld sta, F_G0
        lda lr
        fld sta, F_R0
        lda lq
        fld sta, F_Q0
        lda lm
        asl a
        asl a
        ora bt
        sta bt
        lda x0t
        fld sta, F_X0
        sec                         ; l1
        lda b1l
        sbc t1l
        sta dl
        lda b1h
        sbc t1h
        sta dh
        bpl :+
        lda #0
        sec
        sbc dl
        sta dl
        lda #0
        sbc dh
        sta dh
        lda bt
        ora #LEFT1
        sta bt
:       jsr lform
        ldy fy
        fld sta, F_G1
        lda lr
        fld sta, F_R1
        lda lq
        fld sta, F_Q1
        lda lm
        asl a
        asl a
        asl a
        asl a
        ora bt
        fld sta, F_FL
        lda t1l
        fld sta, F_X1L
        lda t1h
        fld sta, F_X1H
        jmp fnext

; a line's form (topo64.c's) from D = |bot - top| in dl, dh (dx: 2 D):
; g in A, r, q, m in lr, lq, lm
lform:  ldx #0
        stx lq
        stx lm
        lda dh
        bne lf_st
        lda dl
        cmp #DY / 2 + 1
        bcs lf_st
        asl a                       ; shallow: r = dx, f = DY / 2 - 1
        sta lr
        lda #DY / 2 - 1
        bne lf_g
lf_st:  lda dl                      ; steep: q, r = D / 74, 2 (D % 74)
        sta tl
        lda dh
        sta th
lf_q:   lda tl
        cmp #DY / 2
        lda th
        sbc #0
        bcc lf_r
        lda tl
        sbc #DY / 2
        sta tl
        bcs :+
        dec th
:       inc lq
        bne lf_q
lf_r:   lda tl
        asl a
        sta lr
lf_m:   lda dl                      ; f = D: m, f = D / DY, D % DY
        cmp #DY
        lda dh
        sbc #0
        bcc lf_f
        lda dl
        sbc #DY
        sta dl
        bcs :+
        dec dh
:       inc lm
        bne lf_m
lf_f:   lda dl
lf_g:   eor #$FF                    ; g = 255 - f
        rts

_topo_faults_row:
        lda _topo_depth             ; 2 depth into the code
        asl a
        sta d2a + 1
        sta d2b + 1
        sta d2c + 1
        sta d2d + 1
        sta d2e + 1
        sta d2f + 1
        lda _topo_base0
        sta bas
        lda _topo_base0 + 1
        sta bas + 1
        lda #<fault
        ldx #>fault
        jsr each
        lda #<fnext                 ; (the first row's fix done)
        sta fend + 1
        lda #>fnext
        sta fend + 2
        jmp sum

fault:  fld lda, F_FL
        sta fl
        fld lda, F_X1L
        sta blo
        fld ldx, F_X0               ; a
        fld lda, F_X1H
        bne f_in                    ; b >= 256 > a
        cpx blo
        bcc f_in                    ; a < b
        jmp steps                   ; (b <= a: nothing)
f_in:   bit fl
        bmi f_neg
        ; +2 depth in [a, b): acc[a] += d2, acc[b] -= d2 (wrapping:
        ; base += d2, acc[b - W] -= d2)
        clc
a_lo1:  lda $FFFF,x
d2a:    adc #0
a_lo1s: sta $FFFF,x
        bcc :+
a_hi1:  inc $FFFF,x
:       fld lda, F_X1H
        bne f_pw
        ldx blo
        cpx #W + 1
        bcs f_pw
f_ps:   sec
a_lo2:  lda $FFFF,x
d2b:    sbc #0
a_lo2s: sta $FFFF,x
        bcs steps
a_hi2:  dec $FFFF,x
        jmp steps
f_pw:   lda blo                     ; (b - W < W: its low byte)
        sec
        sbc #W
        tax
        clc
        lda bas
d2c:    adc #0
        sta bas
        bcc f_ps
        inc bas + 1
        bcs f_ps
        ; -2 depth: the same, negated
f_neg:  sec
a_lo3:  lda $FFFF,x
d2d:    sbc #0
a_lo3s: sta $FFFF,x
        bcs :+
a_hi3:  dec $FFFF,x
:       fld lda, F_X1H
        bne f_nw
        ldx blo
        cpx #W + 1
        bcs f_nw
f_na:   clc
a_lo4:  lda $FFFF,x
d2e:    adc #0
a_lo4s: sta $FFFF,x
        bcc steps
a_hi4:  inc $FFFF,x
        jmp steps
f_nw:   lda blo
        sec
        sbc #W
        tax
        sec
        lda bas
d2f:    sbc #0
        sta bas
        bcs f_na
        dec bas + 1
        bcc f_na

        ; the lines to the next row: x += q, + 1 if g + r carries (g
        ; then 108 more); to the left the same, subtracted
steps:  lda fl
        lsr a
        bcs l0_lf
        clc
        fld lda, F_G0
        fld adc, F_R0
        bcc :+
        adc #255 - DY               ; (C: 108)
        fld sta, F_G0
        sec
        bcs l0_r
:       fld sta, F_G0
l0_r:   fld lda, F_X0
        fld adc, F_Q0
        fld sta, F_X0
        jmp line1
l0_lf:  clc
        fld lda, F_G0
        fld adc, F_R0
        bcc :+
        adc #255 - DY
        fld sta, F_G0               ; (C clear: x - q - 1)
        bcc l0_l
:       fld sta, F_G0
        sec
l0_l:   fld lda, F_X0
        fld sbc, F_Q0
        fld sta, F_X0

line1:  lda fl
        and #LEFT1
        bne l1_lf
        clc
        fld lda, F_G1
        fld adc, F_R1
        bcc :+
        adc #255 - DY
        fld sta, F_G1
        sec
        bcs l1_r
:       fld sta, F_G1
l1_r:   fld lda, F_X1L
        fld adc, F_Q1
        fld sta, F_X1L
        bcc fend
        fld lda, F_X1H
        adc #0
        fld sta, F_X1H
        jmp fend
l1_lf:  clc
        fld lda, F_G1
        fld adc, F_R1
        bcc :+
        adc #255 - DY
        fld sta, F_G1
        bcc l1_l
:       fld sta, F_G1
        sec
l1_l:   fld lda, F_X1L
        fld sbc, F_Q1
        fld sta, F_X1L
        bcs fend
        fld lda, F_X1H
        sbc #0
        fld sta, F_X1H

fend:   jmp fnext                   ; (the first row: fixone)

        ; the first row: the steep lines' m back (x -= the step's sign m)
fixone: lda fl
        and #$0C
        beq fx1
        lsr a
        lsr a
        sta blo
        lda fl
        and #LEFT0
        bne :+
        lda #0
        sec
        sbc blo
        sta blo
:       clc
        fld lda, F_X0
        adc blo
        fld sta, F_X0
fx1:    lda fl
        and #$30
        beq fx2
        lsr a
        lsr a
        lsr a
        lsr a
        sta blo
        ldx #0
        lda fl
        and #LEFT1
        bne :+
        lda #0
        sec
        sbc blo
        sta blo
        dex
:       clc
        fld lda, F_X1L
        adc blo
        fld sta, F_X1L
        txa
        fld adc, F_X1H
        fld sta, F_X1H
fx2:    jmp fnext

        ; the row: the sums from the left, clamped (the sums cleared);
        ; the high byte in Y
sum:    ldy bas + 1
        ldx #0
s_cell: clc
s_lo:   lda $FFFF,x
        adc bas
        sta bas
        tya
s_hi:   adc $FFFF,x
        tay
        lda #0
s_lz:   sta $FFFF,x
s_hz:   sta $FFFF,x
        lda bas                     ; -128 .. 127: high + bit 7 = 0
        asl a
        tya
        adc #0
        bne s_cl
        lda bas
r_sum:  sta $FFFF,x
        inx
        cpx #W
        bne s_cell
        lda #0                      ; acc[W] (b = W)
a_lo5:  sta $FFFF,x
a_hi5:  sta $FFFF,x
        rts
s_cl:   tya
        bmi :+
        lda #127
        bne r_sum
:       lda #$80
        bne r_sum

.ifdef TOPO_HALF
; (before patch_fields: its fields' sites patched too)
_topo_faults_double:
        lda #<dbl
        ldx #>dbl
        jmp each

dbl:    fld lda, F_R0
        jsr dform
        fld sta, F_R0
        txa
        clc
        fld adc, F_Q0
        fld adc, F_Q0
        fld sta, F_Q0
        fld lda, F_R1
        jsr dform
        fld sta, F_R1
        txa
        clc
        fld adc, F_Q1
        fld adc, F_Q1
        fld sta, F_Q1
        jmp fnext

; r (A, <= DY) to 2 r: r2 = 2 r mod DY in A, 2 r / DY (0 .. 2) in X
dform:  ldx #0
        asl a
        bcc :+
        adc #255 - DY               ; (2 r >= 256: 2 r - DY, C was set)
        inx
:       cmp #DY
        bcc :+
        sbc #DY
        inx
:       rts

.endif

; the fields' pages into the code: A the chunk's first page
patch_fields:
        tax
        .repeat NFLD, F
        .repeat nsites, I
        .if .ident (.sprintf ("ffld%d", I)) = F
        stx .ident (.sprintf ("fsite%d", I)) + 2
        .endif
        .endrepeat
        inx
        .endrepeat
        rts

; --- DitherMap's row ----------------------------------------------------

; row[x] += 4 - (A & 7), x one on (its row's operands: dither_sites)
ndsites .set 0
        .macro dcell
        .local rd, rs
        and #DITHER - 1
        tay
        lda dtab,y
        clc
rd:     adc a:$FFFF,x
rs:     sta a:$FFFF,x
        inx
        .ident (.sprintf ("dsite%d", ndsites)) = rd
        .ident (.sprintf ("dsite%d", ndsites + 1)) = rs
ndsites .set ndsites + 2
        .endmacro

; a random number's bytes from the lowest, one a cell (topo_dith_i: the
; next byte of topo_dith_r's at a row's start, 0: a new number)
_topo_dither_row:
        ldx #0
        lda _topo_dith_i
        beq d_four
d_head: tay                         ; the number's bytes left
        sty cy
        lda _topo_dith_r,y
        dcell
        ldy cy
        iny
        tya
        cpy #4
        bne d_head
d_four:
        cpx #RW - 3                 ; 4 cells more: a number for them
        bcs d_tail
        stx cx
        jsr _TFB_Random
        sta q0
        stx q1
        ldx cx
        lda q0
        dcell
        lda q1
        dcell
        lda sreg
        dcell
        lda sreg + 1
        dcell
        jmp d_four
d_tail: lda #0                      ; the row's last cells (RW & 3)
        cpx #RW
        beq d_end
        stx cx
        jsr _TFB_Random
        sta _topo_dith_r
        stx _topo_dith_r + 1
        lda sreg
        sta _topo_dith_r + 2
        lda sreg + 1
        sta _topo_dith_r + 3
        ldx cx
        lda #0
d_last: sta cy
        tay
        lda _topo_dith_r,y
        dcell
        ldy cy
        iny
        tya
        cpx #RW
        bne d_last
d_end:  sta _topo_dith_i
        rts

dtab:   .byte 4, 3, 2, 1, 0, <-1, <-2, <-3  ; DITHER / 2 - v

; --- ValidateMap's row --------------------------------------------------

; a cell more than 128 from the one before (signed) becomes it: last - p
; overflows (V) for 128 or more, $80 the 128
_topo_validate_row:
        lda _topo_last
        sta tmp1
        ldx #0
v_cell: sec
        lda tmp1
r_vl:   sbc $FFFF,x
        bvs v_big
v_ok:
r_vl2:  lda $FFFF,x
        sta tmp1
        inx
        cpx #RW
        bne v_cell
        beq v_end
v_big:  cmp #$80
        beq v_ok
        lda tmp1
r_vs:   sta $FFFF,x
        inx
        cpx #RW
        bne v_cell
v_end:  lda tmp1
        sta _topo_last
        rts

; --- MakeCrater's spans of a row ----------------------------------------

; ptr1 = &topo_crt[A]
crec:   sta q0
        lda #0
        sta q1
        asl q0                      ; 2 k
        rol q1
        lda q0
        sta q2
        lda q1
        sta q3
        asl q0                      ; 4 k
        rol q1
        clc                         ; 6 k
        lda q0
        adc q2
        sta q0
        lda q1
        adc q3
        sta q1
        clc
        lda q0
        adc _topo_crt
        sta ptr1
        lda q1
        adc _topo_crt + 1
        sta ptr1 + 1
        rts

_topo_craters_row:
        sta cy
        lda _topo_depth             ; rim 4 depth, inner -4 depth
        asl a
        asl a
        sta rim
        eor #$FF
        clc
        adc #1
        sta inner
        lda _topo_row
        sta ptr3
        lda _topo_row + 1
        sta ptr3 + 1
        ldx cy                      ; the craters starting here join
        lda _topo_first,x
c_join: cmp #NONE
        beq c_on
        ldx _topo_nact
        sta _topo_act,x
        inc _topo_nact
        jsr crec
        ldy #CNEXT
        lda (ptr1),y
        jmp c_join
c_on:   lda #0
        sta ci
c_each: ldx ci
        cpx _topo_nact
        bcc :+
        rts
:       lda _topo_act,x
        jsr crec
        ldy #CB
        lda (ptr1),y
        sta cb
.ifdef TOPO_HALF
        lda _topo_cr_skip           ; (a row the half map leaves out)
        bne c_last
.endif
        lda cy                      ; |y - b|, twice: its span's offset
        sec
        sbc cb
        bcs :+
        eor #$FF
        adc #1
:       asl a
        sta q0
        ldy #CSPAN                  ; ptr2 = topo_spans + its spans
        lda (ptr1),y
        clc
        adc _topo_spans
        sta ptr2
        iny
        lda (ptr1),y
        adc _topo_spans + 1
        sta ptr2 + 1
        ldy q0
        lda (ptr2),y                ; the half width
        sta q1
        iny
        lda (ptr2),y                ; the rim's pixels
        sta npix
        ldy #CA
        lda (ptr1),y
        tax
        sec
        sbc q1
        sta lf
        txa
        clc
        adc q1
        sta rt
        jsr span
c_last: ldy #CHALF                  ; its last row: b + half
        lda (ptr1),y
        clc
        adc cb
        cmp cy
        bne c_keep
        dec _topo_nact              ; topo_act[i] = topo_act[--n]
        ldx _topo_nact
        lda _topo_act,x
        ldx ci
        sta _topo_act,x
        jmp c_each
c_keep: inc ci
        jmp c_each

; row[x] += A's value (rim or inner), x in Y
        .macro addrow v
        lda (ptr3),y
        clc
        adc v
        sta (ptr3),y
        .endmacro

; the span [lf, rt] (topo64.c crater_span): npix rim pixels at each end,
; inner between (the ends crossing as the C's)
span:   ldy lf
        cpy rt
        bne s_rim
        addrow rim
        rts
s_rim:  ldy lf
        addrow rim
        cpy rt
        beq :+
        ldy rt
        addrow rim
:       inc lf
        dec rt
        dec npix
        bne s_rim
s_in:   lda lf
        cmp rt
        bcs s_end
        ldy lf
        addrow inner
        ldy rt
        addrow inner
        inc lf
        dec rt
        jmp s_in
s_end:  bne s_ret                   ; (lf == rt: the middle)
        ldy lf
        addrow inner
s_ret:  rts

.ifdef TOPO_HALF
; --- the half map -------------------------------------------------------

_topo_compact:
        ldx #0
        ldy #0
r_c1:   lda $FFFF,y
r_c2:   sta $FFFF,x
        iny
        iny
        inx
        cpx #RW
        bne r_c1
        rts
.endif

; the row's address (A, X) into the dither's operands (after them: their
; count known)
dpatch: .repeat ndsites, I
        patch .ident (.sprintf ("dsite%d", I))
        .endrepeat
        rts
