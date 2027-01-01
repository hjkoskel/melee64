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
;      LANDER (not TOPO_HALF): the sums at ACC_LO, their high bytes a
;      page on (topo64.h TOPO_ACC); topo_faults_init sorts each chunk's
;      faults by their kind (the depth's sign, the lines' ways: 8 groups,
;      a loop each without the bits' tests).  The sums are the same in
;      any order.
;  void topo_dither_row (void): DitherMap's row (a TFB_Random for every
;      4 cells, its bytes from the lowest).
;  void topo_validate_row (void): ValidateMap's row (topo_last: the cell
;      before).
;  ph_u8 __fastcall__ topo_craters_init (ph_u8 n): generate's craters
;      (each its two TFB_Randoms: its size, its place), topo_crt's n
;      records, listed by first row (topo_first, NONE already); a radius
;      walked once (topo_walked, topo_at; topo64.c topo_walk for a new
;      one).  1 if one was left out (its half $FF, not listed).  The
;      modulos by subtraction (v / d up to 28).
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
        .importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4, sreg, sp
        .import _topo_walked, _topo_walk
        .import _topo_flt, _topo_row, _topo_nf, _topo_depth
        .import _topo_base0, _topo_last, _topo_acc
        .import _topo_dith_i, _topo_dith_r
        .import _topo_crt, _topo_spans, _topo_first, _topo_act, _topo_nact
        .import _TFB_Random
        .export _topo_asm_init, _topo_faults_init, _topo_faults_row
        .export _topo_dither_row
        .export _topo_validate_row, _topo_craters_row, _topo_craters_init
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
.ifndef TOPO_HALF
frst:   .res 1                      ; not 0: the first row to come
pci:    .res 1                      ; a piece: 8 chunk + group
npc:    .res 1                      ; ... 8 a chunk
sog:    .res 1                      ; (sorting) the group
son:    .res 1                      ; ... the chunk's faults (0: 256)
gcl:    .res 8                      ; ... each group's count
gch:    .res 8
gnx:    .res 8                      ; ... its next, its end (0: 256)
gen:    .res 8
pc_on:  .res 16                     ; each piece: not 0 if any
pc_y0:  .res 16                     ; ... its first, its end (0: 256)
pc_y1:  .res 16
.endif

        .code

; the address in A/X into an instruction's operand
        .macro patch site
        sta site + 1
        stx site + 2
        .endmacro

_topo_asm_init:
.ifndef TOPO_HALF
        jsr pf_make
.endif
.ifndef TOPO_HALF
        lda _topo_acc               ; the sums' low bytes
        ldx _topo_acc + 1
        patch c_lo
        inx                         ; their high bytes: a page on
        patch c_hi
.endif
.ifndef TOPO_HALF
        lda _topo_row
        ldx _topo_row + 1
        patch r_sum
        patch r_vl
        patch r_vl2
        patch r_vs
        jsr dpatch
.endif
        ldx #W                      ; the sums cleared
        lda #0
c_lo:   sta ACC_LO,x
c_hi:   sta ACC_HI,x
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
d2z  = tmp1                         ; 2 depth (the groups' loops)
yend = tmp2                         ; ... the piece's end (0: 256)
.ifdef TOPO_HALF
; the sums (orbtopo64.c WORK_B, orbsph64.h ORB_ACC; make chkasm): W + 1
; low bytes, then W + 1 high bytes (as topo_acc: the row's sum patched)
ORB_ACC = $DA58
ACC_LO = ORB_ACC
ACC_HI = ACC_LO + W + 1
; the faults sorted (orbsph64.h ORB_FLT): in ORBIT's main RAM, above each
; ORBIT build's BSS (tools/omain.py), 2 chunks of NFLD pages at most
ORB_FLT = $9D00
; the row: ORBIT's orb_row (orbtopo64.c topo_row)
        .import _orb_row
ROW = _orb_row
.else
; the sums (topo64.c generate: work B's start, main_lander.c TOPO_B; make
; chkasm), page aligned: no page crossed
ACC_LO = $D400
ACC_HI = ACC_LO + 256
ROW = $FFFF                         ; (topo_row: patched)
.endif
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
        lda #1
        sta frst
        lda #<init1
        ldx #>init1
        jsr each
.ifdef TOPO_HALF
        jmp hsort
.else
        jmp fsort
.endif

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

.ifdef TOPO_HALF

; --- the faults' groups (the half map) ----------------------------------
;
; As LANDER's (below): each chunk's faults in 8 groups by their kind (the
; lines' ways, the depth's sign), a loop each without the bits' tests.
; Here the chunk is copied in its groups' order (a counting sort) into
; ORBIT's main RAM (ORB_FLT), and the loops are made where the faults
; were (work A: a page each, 8 of a chunk's 10) from one template, the
; piece's chunk's field pages and its group's opcodes written in: the
; overlay's file holds one loop, and a row patches nothing.

; (sorting) each fault's group, then its place: where the packed rows go
; (orbsph64.h ORB_PACKED; orbtopo64.c writes them after the map)
ORB_PACKED = $DC40

        .segment "TOPOHI"           ; (orbovl.cfg: main RAM, no file)
gcl:    .res 8                      ; (sorting) each group's count
gch:    .res 8
gnx:    .res 8                      ; ... its next place
son:    .res 1                      ; ... the chunk's faults (0: 256)
dpg:    .res 1                      ; ... its sorted chunk's first page
fcn:    .res 1                      ; ... the fields to copy
lpg:    .res 1                      ; the first piece's loop's page
frst:   .res 1                      ; not 0: the first row to come
pci:    .res 1                      ; a piece
npc:    .res 1                      ; ... their number
gg:     .res 1                      ; (making a loop) its group
gpg:    .res 1                      ; ... its chunk's first page
MAXPC = 16                          ; 2 chunks x 8 groups
pc_y0:  .res MAXPC                  ; each piece: its first fault, its end
pc_y1:  .res MAXPC                  ; (0: 256)
pc_pg:  .res MAXPC                  ; ... its chunk's first page
pc_g:   .res MAXPC                  ; ... its group
        .code

        .assert <ORB_FLT = 0, error, "ORB_FLT: a page's start"
        .assert ORB_FLT + 2 * NFLD * 256 <= $B180, error, "ORB_FLT: room"

; the template's field operand (op field f,y: its high byte f, the
; chunk's first page added)
ntf .set 0
        .macro tf op, f
        .local site
site:   op a:f * 256,y
        .ident (.sprintf ("tfo%d", ntf)) = site + 2 - tmpl
ntf     .set ntf + 1
        .endmacro

; the next instruction's opcode the other way in the groups with bit (1:
; l0 to the left, 2: l1, 4: -depth): clc/sec, bcc/bcs, inc/dec (even
; opcodes, eor $20), adc/sbc (odd, eor $80)
nvs .set 0
        .macro vs bit
        .ident (.sprintf ("vso%d", nvs)) = * - tmpl
        .ident (.sprintf ("vsb%d", nvs)) = bit
nvs     .set nvs + 1
        .endmacro

; group 0's loop (+depth, both lines to the right), faults Y to yend (0:
; 256): as LANDER's floop.  A line a row on: x += q, + 1 if g + r carries
; (g then 108 more, C clear after); to the left x -= q, - 1 if it
; carries: the opcodes' C for the x's sum set (or clear) on both ways
tmpl:
t_lf:   tf lda, F_X1H
        bne t_w0                    ; b >= 256: past W
        tf lda, F_X1L
        tf cmp, F_X0
        beq t_ls
        bcc t_ls                    ; b <= a: nothing
        cmp #W + 1
        bcs t_w2                    ; b > W
        tax
        vs 4                        ; at b: - 2 depth
        sec
        lda ACC_LO,x
        vs 4
        sbc d2z
        sta ACC_LO,x
        vs 4
        bcs :+
        vs 4
        dec ACC_HI,x
:
t_la:   tf ldx, F_X0                ; at a: + 2 depth
        vs 4
        clc
        lda ACC_LO,x
        vs 4
        adc d2z
        sta ACC_LO,x
        vs 4
        bcc :+
        vs 4
        inc ACC_HI,x
:
t_ls:   clc                         ; l0 a row on
        tf lda, F_G0
        tf adc, F_R0
        bcc t_n0
        adc #255 - DY               ; (C: 108; C clear after)
        vs 1
        sec
        vs 1
        bcs t_m0
t_n0:   vs 1
        clc
t_m0:   tf sta, F_G0
        tf lda, F_X0
        vs 1
        tf adc, F_Q0
        tf sta, F_X0
        clc                         ; l1
        tf lda, F_G1
        tf adc, F_R1
        bcc t_n1
        adc #255 - DY
        vs 2
        sec
        vs 2
        bcs t_m1
t_n1:   vs 2
        clc
t_m1:   tf sta, F_G1
        tf lda, F_X1L
        vs 2
        tf adc, F_Q1
        tf sta, F_X1L
        vs 2
        bcc t_d1
        tf lda, F_X1H
        vs 2
        adc #0
        tf sta, F_X1H
t_d1:   iny
        cpy yend
        bne t_lf
        rts
t_w0:   tf lda, F_X1L
t_w2:   sec                         ; b - W (its low byte: b < 2 W)
        sbc #W
        tax
        vs 4                        ; at b - W: - 2 depth
        sec
        lda ACC_LO,x
        vs 4
        sbc d2z
        sta ACC_LO,x
        vs 4
        bcs :+
        vs 4
        dec ACC_HI,x
:       vs 4                        ; the rest: + 2 depth
        clc
        lda bas
        vs 4
        adc d2z
        sta bas
        vs 4
        bcc t_la
        vs 4
        inc bas + 1
        clv
        bvc t_la                    ; (always)
tmpl_end:
TSIZE = tmpl_end - tmpl
        .assert TSIZE <= 256, error, "the loop: a page"

tf_off: .repeat ntf, I
        .byte .ident (.sprintf ("tfo%d", I))
        .endrepeat
; (the bit 1 ones, then 2, then 4)
vn1 .set 0
vn2 .set 0
vs_off: .repeat 3, B
        .repeat nvs, I
        .if .ident (.sprintf ("vsb%d", I)) = 1 << B
        .byte .ident (.sprintf ("vso%d", I))
        .if B = 0
vn1     .set vn1 + 1
        .elseif B = 1
vn2     .set vn2 + 1
        .endif
        .endif
        .endrepeat
        .endrepeat

; the group of fault Y in A (fld: its chunk's fields patched)
grp:    fld lda, F_FL
        and #LEFT0 | LEFT1 | $80
        bpl :+
        eor #$80 | 4
:       rts

; topo_faults_init's end (the random numbers made): each chunk counted by
; group, a piece each group that has any, the chunk copied in the groups'
; order to ORB_FLT; then topo_flt is ORB_FLT, and the loops made where
; the faults were
hsort:  lda _topo_flt + 1
        sta page
        sta lpg
        lda #>ORB_FLT
        sta dpg
        lda #0
        sta npc
        lda _topo_nf
        sta cnt
        lda _topo_nf + 1
        sta cnt + 1
        ora cnt
        bne hs_chunk
        jmp hs_end                  ; (no faults)
hs_chunk:
        lda cnt + 1                 ; 256 or more: 256 (0), the rest
        beq :+
        lda #0
        beq :++
:       lda cnt
:       sta son
        lda page                    ; its fields (grp)
        jsr patch_fields
        ldx #7                      ; the counts
        lda #0
:       sta gcl,x
        sta gch,x
        dex
        bpl :-
        ldy #0
hs_cnt: jsr grp
        sta ORB_PACKED,y
        tax
        inc gcl,x
        bne :+
        inc gch,x
:       iny
        cpy son
        bne hs_cnt
        ldx #0                      ; each group's first place, a piece
        lda #0
hs_pl:  sta gnx,x
        ldy npc
        sta pc_y0,y
        clc
        adc gcl,x
        sta pc_y1,y                 ; (its end; the next one's first)
        pha
        lda gcl,x
        ora gch,x
        beq :+                      ; (none: no piece)
        lda dpg
        sta pc_pg,y
        txa
        sta pc_g,y
        inc npc
:       pla
        inx
        cpx #8
        bne hs_pl
        ldy #0                      ; each fault's place
:       ldx ORB_PACKED,y
        lda gnx,x
        inc gnx,x
        sta ORB_PACKED,y
        iny
        cpy son
        bne :-
        lda page                    ; each field copied there
        sta hs_s + 2
        lda dpg
        sta hs_d + 2
        lda #NFLD
        sta fcn
hs_f:   ldy son
hs_c:   dey
        ldx ORB_PACKED,y
hs_s:   lda $FF00,y
hs_d:   sta $FF00,x
        tya
        bne hs_c
        inc hs_s + 2
        inc hs_d + 2
        dec fcn
        bne hs_f
        lda cnt + 1                 ; the next chunk
        beq hs_end
        dec cnt + 1
        lda cnt
        ora cnt + 1
        beq hs_end
        clc
        lda page
        adc #NFLD
        sta page
        clc
        lda dpg
        adc #NFLD
        sta dpg
        jmp hs_chunk
hs_end: lda #<ORB_FLT
        sta _topo_flt
        lda #>ORB_FLT
        sta _topo_flt + 1
        ; each piece's loop: the template on its page, its chunk's field
        ; pages, its group's opcodes
        lda #0
        sta ptr1
        tax
hg_pc:  cpx npc
        bne :+
        rts
:       stx pci
        txa
        clc
        adc lpg
        sta ptr1 + 1
        lda pc_pg,x
        sta gpg
        lda pc_g,x
        sta gg
        ldy #TSIZE - 1
:       lda tmpl,y
        sta (ptr1),y
        dey
        cpy #$FF
        bne :-
        ldx #ntf - 1
:       ldy tf_off,x
        lda (ptr1),y
        clc
        adc gpg
        sta (ptr1),y
        dex
        bpl :-
        ldx #nvs - 1
hg_v:   lda #1
        cpx #vn1
        bcc :+
        lda #2
        cpx #vn1 + vn2
        bcc :+
        lda #4
:       and gg
        beq hg_vn
        ldy vs_off,x
        lda (ptr1),y
        lsr a
        lda #$20
        bcc :+
        lda #$80
:       eor (ptr1),y
        sta (ptr1),y
hg_vn:  dex
        bpl hg_v
        ldx pci
        inx
        bne hg_pc                   ; (always)

; the row: each piece's loop; the first row the steep lines' m back after
; (fixl); then the sums
_topo_faults_row:
        lda _topo_base0
        sta bas
        lda _topo_base0 + 1
        sta bas + 1
        lda _topo_depth
        asl a
        sta d2z
        ldx #0
fr_pc:  cpx npc
        beq fr_end
        stx pci
        txa
        clc
        adc lpg
        sta fr_j + 2
        lda pc_y1,x
        sta yend
        ldy pc_y0,x
fr_j:   jsr $FF00
        ldx pci
        inx
        bne fr_pc                   ; (always)
fr_end: lda frst
        beq :+
        lda #0
        sta frst
        lda #<fixl
        ldx #>fixl
        jsr each
:       jmp sum

.else

; --- the faults' groups (LANDER) ----------------------------------------

; the sums at X: + 2 depth, - 2 depth
        .macro eadd
        .local d
        clc
        lda ACC_LO,x
        adc d2z
        sta ACC_LO,x
        bcc d
        inc ACC_HI,x
d:
        .endmacro

        .macro esub
        .local d
        sec
        lda ACC_LO,x
        sbc d2z
        sta ACC_LO,x
        bcs d
        dec ACC_HI,x
d:
        .endmacro

; a line a row on (the form above): x += q, + 1 if g + r carries (g then
; 108 more); to the left the same, subtracted.  The carry's case shares
; the rest: its C set (to the left clear) for the x's sum
        .macro lstep fg, fr, fq, fx, fxh, left
        .local n, m, d
        clc
        fld lda, fg
        fld adc, fr
        bcc n
        adc #255 - DY               ; (C: 108; C clear after)
.if left
        bcc m
n:      sec
m:      fld sta, fg
        fld lda, fx
        fld sbc, fq
        fld sta, fx
.ifnblank fxh
        bcs d
        fld lda, fxh
        sbc #0
        fld sta, fxh
.endif
.else
        sec
n:      fld sta, fg
        fld lda, fx
        fld adc, fq
        fld sta, fx
.ifnblank fxh
        bcc d
        fld lda, fxh
        adc #0
        fld sta, fxh
.endif
.endif
d:
        .endmacro

; group G's faults (bits: 0 l0 to the left, 1 l1, 2 -depth) from Y to
; yend (0: 256): as the bits' code above, the sums at a and b in either
; order
        .macro floop G
        .local lf0, la0, ls0, lw0, lw2
lf0:    fld lda, F_X1H
        bne lw0                     ; b >= 256: past W
        fld lda, F_X1L
        fld cmp, F_X0
        beq ls0
        bcc ls0                     ; b <= a: nothing
        cmp #W + 1
        bcs lw2                     ; b > W
        tax
.if G & 4
        eadd
la0:    fld ldx, F_X0
        esub
.else
        esub
la0:    fld ldx, F_X0
        eadd
.endif
ls0:    lstep F_G0, F_R0, F_Q0, F_X0, , G & 1
        lstep F_G1, F_R1, F_Q1, F_X1L, F_X1H, G & 2
        iny
        cpy yend
        bne lf0
        rts
lw0:    fld lda, F_X1L
lw2:    sec                          ; b - W (its low byte: b < 2 W)
        sbc #W
        tax
.if G & 4
        eadd
        sec                         ; the rest: - 2 depth
        lda bas
        sbc d2z
        sta bas
        bcs la0
        dec bas + 1
.else
        esub
        clc                         ; the rest: + 2 depth
        lda bas
        adc d2z
        sta bas
        bcc la0
        inc bas + 1
.endif
        jmp la0
        .endmacro

; the group of fault Y in A (fld: its chunk's fields patched)
grp:    fld lda, F_FL
        and #LEFT0 | LEFT1 | $80
        bpl :+
        eor #$80 | 4
:       rts

; each chunk's faults sorted by their group (topo_faults_init's end, the
; random numbers made): the counts, then each one swapped to its group's
; next place (an American flag sort); the pieces (chunk, group) noted
fsort:  lda #0
        sta pci
        lda _topo_flt + 1
        sta page
        lda _topo_nf
        sta cnt
        lda _topo_nf + 1
        sta cnt + 1
        ora cnt
        bne so_chunk
        sta npc
        rts
so_chunk:
        lda cnt + 1                 ; 256 or more: 256 (0), the rest
        beq :+
        lda #0
        beq :++
:       lda cnt
:       sta son
        lda page
        jsr patch_fields
        ldx #7
        lda #0
:       sta gcl,x
        sta gch,x
        dex
        bpl :-
        ldy #0                      ; the counts
so_cnt: jsr grp
        tax
        inc gcl,x
        bne :+
        inc gch,x
:       iny
        cpy son
        bne so_cnt
        ldx #0                      ; the places: each group's first, end
        lda #0
so_pl:  sta gnx,x
        ldy pci
        sta pc_y0,y
        clc
        adc gcl,x
        sta gen,x
        sta pc_y1,y
        lda gcl,x
        ora gch,x
        sta pc_on,y
        inc pci
        lda gen,x
        inx
        cpx #8
        bne so_pl
        ldx #0
so_g:   stx sog
so_l:   ldx sog
        lda gnx,x
        cmp gen,x
        beq so_ng                   ; the group's place full
        tay
        jsr grp
        cmp sog
        bne so_sw
        inc gnx,x                   ; in its place
        jmp so_l
so_sw:  tax                         ; to its group's next place, and that
        lda gnx,x                   ; one here
        inc gnx,x
        jsr swap
        jmp so_l
so_ng:  ldx sog
        inx
        cpx #8
        bne so_g
        lda cnt + 1                 ; the next chunk
        beq so_end
        dec cnt + 1
        lda cnt
        ora cnt + 1
        beq so_end
        lda page
        clc
        adc #NFLD
        sta page
        jmp so_chunk
so_end: lda pci
        sta npc
        rts

; faults Y and A of the chunk at page swapped, field by field
swap:   sty ptr1
        sta ptr2
        lda page
        sta ptr1 + 1
        sta ptr2 + 1
        ldx #NFLD
        ldy #0
:       lda (ptr1),y
        pha
        lda (ptr2),y
        sta (ptr1),y
        pla
        sta (ptr2),y
        inc ptr1 + 1
        inc ptr2 + 1
        dex
        bne :-
        rts

; the row: each chunk's pieces, a group's loop each; the first row the
; steep lines' m back after (fixone); then the sums
_topo_faults_row:
        lda _topo_base0
        sta bas
        lda _topo_base0 + 1
        sta bas + 1
        lda _topo_depth
        asl a
        sta d2z
        lda _topo_flt + 1
        sta page
        lda #0
        sta pci
fr_chk: lda page
        jsr patch_fields
fr_pc:  ldx pci
        lda pc_on,x
        beq fr_nx
        lda pc_y1,x
        sta yend
        ldy pc_y0,x
        txa
        and #7
        tax
        lda flo,x
        sta fr_j + 1
        lda fhi,x
        sta fr_j + 2
fr_j:   jsr $FFFF
fr_nx:  inc pci
        lda pci
        cmp npc
        beq fr_end
        and #7
        bne fr_pc
        lda page                    ; the next chunk
        clc
        adc #NFLD
        sta page
        jmp fr_chk
fr_end: lda frst
        beq :+
        lda #0
        sta frst
        lda #<fixl
        ldx #>fixl
        jsr each
:       jmp sum

flo:    .lobytes fg0, fg1, fg2, fg3, fg4, fg5, fg6, fg7
fhi:    .hibytes fg0, fg1, fg2, fg3, fg4, fg5, fg6, fg7
fg0:    floop 0
fg1:    floop 1
fg2:    floop 2
fg3:    floop 3
fg4:    floop 4
fg5:    floop 5
fg6:    floop 6
fg7:    floop 7
.endif

        ; the first row: the steep lines' m back (x -= the step's sign m)
fixl:   fld lda, F_FL               ; (from each: its bits first)
        sta fl
        lda fl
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

.ifdef TOPO_HALF
        ; the row: the sums from the left, clamped (the sums cleared),
        ; two cells a turn: the odd cell's sum only added (topo_compact
        ; keeps the even cells; the craters change a cell alone).  T =
        ; the sum + 128, its high byte in Y: in range when it is 0 (the
        ; cell T's low byte - 128).  (C clear in the loop: cpx; after
        ; the even cell's high byte, clc)
sum:    clc
        lda bas
        adc #$80
        sta blo
        lda bas + 1
        adc #0
        tay
        ldx #0
        clc
s_cell: lda blo
s_lo:   adc ACC_LO,x
        sta blo
        tya
s_hi:   adc ACC_HI,x
        tay
        bne s_cl
        lda blo
        eor #$80
r_sum:  sta a:ROW,x
s_odd:  lda #0
s_lz:   sta ACC_LO,x
s_hz:   sta ACC_HI,x
        clc
        lda blo
s_lo1:  adc ACC_LO + 1,x
        sta blo
        tya
s_hi1:  adc ACC_HI + 1,x
        tay
        lda #0
s_lz1:  sta ACC_LO + 1,x
s_hz1:  sta ACC_HI + 1,x
        inx
        inx
        cpx #W
        bne s_cell
        lda #0                      ; acc[W] (b = W)
a_lo5:  sta ACC_LO,x
a_hi5:  sta ACC_HI,x
        rts
s_cl:   bmi :+                      ; (Y's sign)
        lda #127
        bne r_sum
:       lda #$80
        bne r_sum
        .assert W .mod 2 = 0, error, "the sum's pairs"
.else
        ; the row: the sums from the left, clamped (the sums cleared).
        ; T = the sum + 128, its high byte in Y: in range when it is 0
        ; (the cell T's low byte - 128).  (C clear in the loop: cpx)
sum:    clc
        lda bas
        adc #$80
        sta blo
        lda bas + 1
        adc #0
        tay
        ldx #0
        clc
s_cell: lda blo
        adc ACC_LO,x
        sta blo
        tya
        adc ACC_HI,x
        tay
        bne s_cl
        lda blo
        eor #$80
r_sum:  sta $FFFF,x
        lda #0
        sta ACC_LO,x
        sta ACC_HI,x
        inx
        cpx #W
        bne s_cell
        sta ACC_LO + W              ; acc[W] (b = W)
        sta ACC_HI + W
        rts
s_cl:   bmi :+                      ; (Y's sign)
        lda #127
        bne r_sum
:       lda #$80
        bne r_sum
.endif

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

; the fields' pages into the code: A the chunk's first page.  TOPO_HALF:
; unrolled here; else the same code made at the start by pf_make (from
; pf_tab, at the end: a byte a site, not the code's 3; the groups' loops
; have 152 of the 170 sites), in pf_code
.ifdef TOPO_HALF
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
.else
patch_fields = pf_code

; patch_fields' code to pf_code: tax, then each field's sites' stx
; (site + 2) and an inx, then rts
pf_make:
        lda #<pf_code
        sta ptr1
        lda #>pf_code
        sta ptr1 + 1
        lda #$AA                    ; tax
        jsr pm_b
        ldx #0                      ; (pf_tab's index)
pm_f:   lda pf_tab,x                ; a field: its first site
        clc
        adc #<fsite0
        sta ptr2
        lda pf_tab + 1,x
        adc #>fsite0
        sta ptr2 + 1
        inx
        inx
pm_s:   lda #$8E                    ; stx abs
        jsr pm_b
        lda ptr2
        jsr pm_b
        lda ptr2 + 1
        jsr pm_b
pm_n:   lda pf_tab,x                ; the next: 0 the field's end, 255
        inx                         ; 254 on (no site there), else on
        cmp #1                      ; to it
        bcc pm_e
        cmp #255
        bne pm_d
        lda #254
        jsr pm_add
        jmp pm_n
pm_d:   jsr pm_add
        jmp pm_s
pm_e:   lda #$E8                    ; inx
        jsr pm_b
        cpx #pf_end - pf_tab
        bne pm_f
        lda #$60                    ; rts
pm_b:   ldy #0                      ; A to (ptr1), on
        sta (ptr1),y
        inc ptr1
        bne :+
        inc ptr1 + 1
:       rts
pm_add: clc                         ; ptr2 += A
        adc ptr2
        sta ptr2
        bcc :+
        inc ptr2 + 1
:       rts
.endif

; --- DitherMap's row ----------------------------------------------------

; row[x] += 4 - (A & 7), x one on (its row's operands: dither_sites)
ndsites .set 0
        .macro dcell
        .local rd, rs
        and #DITHER - 1
        tay
        lda dtab,y
        clc
rd:     adc a:ROW,x
rs:     sta a:ROW,x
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
r_vl:   sbc a:ROW,x
        bvs v_big
v_ok:
r_vl2:  lda a:ROW,x
        sta tmp1
        inx
        cpx #RW
        bne v_cell
        beq v_end
v_big:  cmp #$80
        beq v_ok
        lda tmp1
r_vs:   sta a:ROW,x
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
r_c1:   lda ROW,y
r_c2:   sta a:ROW,x
        iny
        iny
        inx
        cpx #RW
        bne r_c1
        rts
.endif

; the row's address (A, X) into the dither's operands (after them: their
; count known)
.ifndef TOPO_HALF
dpatch: .repeat ndsites, I
        patch .ident (.sprintf ("dsite%d", I))
        .endrepeat
        rts
.endif

.ifndef TOPO_HALF
; patch_fields' sites (pf_make): for each field, its first site + 2 from
; fsite0 (a word), then each next one's distance from the last (255: 254
; on, with no site there; 1..254), then 0
        .rodata
pf_tab:
        .repeat NFLD, F
pf_n    .set 0
        .repeat nsites, I
        .if .ident (.sprintf ("ffld%d", I)) = F
        .if pf_n = 0
        .word .ident (.sprintf ("fsite%d", I)) + 2 - fsite0
        .else
pf_d    .set .ident (.sprintf ("fsite%d", I)) - fsite0 - pf_at
        .repeat (pf_d - 1) / 254
        .byte 255
        .endrepeat
        .byte pf_d - (pf_d - 1) / 254 * 254
        .endif
pf_at   .set .ident (.sprintf ("fsite%d", I)) - fsite0
pf_n    .set pf_n + 1
        .endif
        .endrepeat
        .assert pf_n > 0, error, "patch_fields: a field with no site"
        .byte 0
        .endrepeat
pf_end:
        .assert pf_end - pf_tab < 256, error, "pf_tab: over 255 bytes"
        .bss
pf_code: .res 1 + nsites * 3 + NFLD + 1
.endif

; --- the craters' sizes and places -----------------------------------------

; (generate's loop: crater_size, its place; topo64.c)
        .bss
cn:     .res 1                      ; the craters
cw:     .res 1                      ; ... this one's size
cpx_:   .res 1                      ; ... its place
cpy_:   .res 1
chf:    .res 1                      ; ... its half size
cbad:   .res 1                      ; 1: one left out
crp:    .res 2                      ; its record

        .code
_topo_craters_init:
        sta cn
        lda #0
        sta ci
        sta cbad
        lda _topo_crt
        sta crp
        lda _topo_crt + 1
        sta crp + 1
ci_next:
        lda ci
        cmp cn
        bne :+
        lda cbad
        ldx #0
        rts
:       jsr _TFB_Random             ; crater_size (its low word)
        sta q0
        txa
        and #31
        beq cs_q                    ; 0: % (H >> 2) + (H >> 2)
        cmp #5
        bcc cs_e                    ; 1 .. 4: % (H >> 3) + (H >> 3)
        lda q0                      ; else % (H >> 4) + 4
        and #(H >> 4) - 1
        clc
        adc #4
        bne cs_d                    ; (always)
cs_q:   ldx #H >> 2
        bne :+
cs_e:   ldx #H >> 3
:       stx q1
        lda q0
        jsr mod8
        clc
        adc q1
cs_d:   sta cw
        lsr a
        sta chf
        jsr _TFB_Random             ; its place (its low word)
        sta q0
        lda #W                      ; x: the high byte % (W - size)
        sec
        sbc cw
        sta q1
        txa
        jsr mod8
        sta cpx_
        lda #H                      ; y: the low byte % (H - size)
        sec
        sbc cw
        sta q1
        lda q0
        jsr mod8
        sta cpy_
        jsr ci_rec
        ldy #CHALF
        lda chf
        sta (ptr1),y
        clc                         ; its centre
        lda cpx_
        adc chf
        ldy #CA
        sta (ptr1),y
        clc
        lda cpy_
        adc chf
        ldy #CB
        sta (ptr1),y
        lda chf                     ; its radius walked before: its spans
        asl a
        tax
        lda _topo_walked,x
        ora _topo_walked + 1,x
        beq ci_walk
        sec
        lda _topo_walked,x
        sbc #1
        ldy #CSPAN
        sta (ptr1),y
        lda _topo_walked + 1,x
        sbc #0
        iny
        sta (ptr1),y
        jmp ci_list
ci_walk:
        lda ptr1                    ; (topo_walk: the C's)
        ldx ptr1 + 1
        jsr _topo_walk
        tax
        jsr ci_rec
        txa
        beq ci_list
        sta cbad                    ; (1) left out: not listed
        lda #$FF
        ldy #CHALF
        sta (ptr1),y
        bne ci_on                   ; (always)
ci_list:
        ldx cpy_                    ; listed by its first row
        lda _topo_first,x
        ldy #CNEXT
        sta (ptr1),y
        lda ci
        sta _topo_first,x
ci_on:  inc ci
        clc
        lda crp
        adc #6                      ; (topo64.c's crater: 6 bytes)
        sta crp
        bcc :+
        inc crp + 1
:       jmp ci_next

; ptr1 = the record (TFB_Random, topo_walk use ptr1)
ci_rec: lda crp
        sta ptr1
        lda crp + 1
        sta ptr1 + 1
        rts

; A % q1 (q1 > 0) by subtraction
mod8:   cmp q1
        bcc :+
        sbc q1                      ; (C set: A >= q1, and after)
        bcs mod8
:       rts
