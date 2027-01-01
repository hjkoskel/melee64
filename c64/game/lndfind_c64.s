; lndfind_c64.s - the special finds' symbols on the lander's map
; (game/lnddraw64.c's C on the host: ld_sym_xy, sym_cell, ld_finds; the
; check: tools/vicelander.py's map against the host's).  A symbol is
; 2 x 2 node characters, from the top of them down, four each.

        .export _ld_sym_xy, _ld_fcell, _ld_finds, _ld_fx, _ld_fy
        .import _ld_sym, _ld_n_ch, _ld_node_ch, _ld_ground, _ld_ncol
        .import _ld_fcol, _ld_box, _ld_rpat, _ld_fput, _ld_level
        .import _lnd, _lnd_w, rows_lo, rows_hi
        .import pushax
        .importzp ptr1, ptr2, tmp1, tmp2, sreg

COLS       = 121                    ; LD_COLS
ROWS       = 38                     ; LD_ROWS
LD_NODE    = 120
LD_NODE_N  = 72
MAX_NODES  = 96                     ; LND_MAX_NODES
L_GONE     = 75                     ; offsetof (lnd_state, node_gone)
W_N_NODES  = 20                     ; offsetof (lnd_world, n_nodes)
W_NODE     = 21                     ; offsetof (lnd_world, node)
N_SIZE     = 6                      ; sizeof (lnd_node)
N_SCAN     = 0                      ; offsetof (lnd_node, scan_n)
N_X        = 1                      ; offsetof (lnd_node, x)
N_Y        = 2                      ; offsetof (lnd_node, y)
ENERGY_SCAN = 1

        .bss
_ld_fx: .res 1                      ; ld_sym_xy's: the column
_ld_fy: .res 1                      ; ... the row
lf_set: .res 2                      ; ld_finds's: the characters
lf_n:   .res 2                      ; ... the node
lf_k:   .res 1                      ; ... its number
lf_i:   .res 1                      ; ... a character of its symbol
lf_b:   .res 1                      ; ... its node character (- LD_NODE)
lf_p:   .res 2                      ; ... the first's bytes

        .code
; void __fastcall__ ld_sym_xy (const lnd_node *n): its symbol's top left
; character's map column, row (ld_fx, ld_fy): the characters' corner
; nearest its cell (the column around, the row in the map)
_ld_sym_xy:
        sta ptr1
        stx ptr1 + 1
        ldy #N_X
        lda (ptr1),y
        clc
        adc #1
        lsr a
        sec
        sbc #1
        bcs :+
        lda #COLS - 1               ; (0: the last)
:       sta _ld_fx
        ldy #N_Y
        lda (ptr1),y
        clc
        adc #1
        lsr a
        beq :+
        sec
        sbc #1
:       cmp #ROWS - 1
        bcc :+
        lda #ROWS - 2
:       sta _ld_fy
        rts

; ph_u8 * __fastcall__ ld_fcell (ph_u8 i): the map's place of the
; symbol's character i at ld_fx, ld_fy (0 top left, 1 top right, 2
; bottom left, 3 bottom right)
_ld_fcell:
        tax
        and #1
        clc
        adc _ld_fx
        cmp #COLS
        bcc :+
        lda #0                      ; (around)
:       sta tmp1
        txa
        lsr a
        clc
        adc _ld_fy
        tay
        lda rows_lo,y
        clc
        adc tmp1
        sta tmp2
        lda rows_hi,y
        adc #0
        tax
        lda tmp2
        rts

; void __fastcall__ ld_finds (ph_u8 *set): the node characters none,
; then the energy nodes (before the deposits: lnddraw64.c ld_nodes):
; each its world's find's symbol, where its four characters are the
; ground's (else under another's, or none left: not drawn): their
; ground's characters, then ld_fput's symbol in ld_fbox's box of the
; level at the node; their colour ld_fcol
_ld_finds:
        sta lf_set
        stx lf_set + 1
        lda #0
        sta _ld_n_ch
        ldy #MAX_NODES - 1
:       sta _ld_node_ch,y
        dey
        bpl :-
        sta lf_k
        lda #LD_NODE_N
        sta _ld_sym
        lda #<(_lnd_w + W_NODE)
        sta lf_n
        lda #>(_lnd_w + W_NODE)
        sta lf_n + 1
@node:  ldx lf_k
        cpx _lnd_w + W_N_NODES
        bcc :+
        rts
:       lda lf_n
        sta ptr1
        lda lf_n + 1
        sta ptr1 + 1
        ldy #N_SCAN
        lda (ptr1),y
        and #$E0
        cmp #ENERGY_SCAN << 5
        bne @skip
        lda _lnd + L_GONE,x
        bne @skip
        lda _ld_sym
        cmp #4
        bcc @skip
        lda lf_n
        ldx lf_n + 1
        jsr _ld_sym_xy
        lda #3                      ; its four the ground's?
        sta lf_i
:       lda lf_i
        jsr _ld_fcell
        sta ptr1
        stx ptr1 + 1
        ldy #0
        lda (ptr1),y
        cmp #LD_NODE
        bcs @skip
        dec lf_i
        bpl :-
        bmi @put
@skip:  jmp @next
@put:
        ldy #N_X                    ; the box: ld_level (x << 2, y << 2)
        jsr lf_arg
        jsr pushax
        ldy #N_Y
        jsr lf_arg
        jsr _ld_level
        tax
        lda _ld_box + 8 * 3,x       ; (ld_fbox)
        sta _ld_rpat
        lda _ld_sym                 ; its characters
        sec
        sbc #4
        sta _ld_sym
        sta lf_b
        clc
        adc #LD_NODE
        ldx lf_k
        sta _ld_node_ch,x
        jsr lf_bytes
        sta lf_p
        stx lf_p + 1
        sta sreg
        stx sreg + 1
        lda #0
        sta lf_i
@cell:  lda lf_i
        jsr _ld_fcell
        sta ptr2
        stx ptr2 + 1
        ldy #0
        lda (ptr2),y                ; the ground's
        ldx lf_b
        sta _ld_ground,x
        jsr lf_bytes0
        sta ptr1
        stx ptr1 + 1
        ldy #7
:       lda (ptr1),y
        sta (sreg),y
        dey
        bpl :-
        lda sreg
        clc
        adc #8
        sta sreg
        bcc :+
        inc sreg + 1
:       lda lf_b
        clc
        adc #LD_NODE
        ldy #0
        sta (ptr2),y
        ldx lf_b
        lda _ld_fcol
        sta _ld_ncol,x
        inc lf_b
        inc lf_i
        lda lf_i
        cmp #4
        bne @cell
        lda lf_p
        ldx lf_p + 1
        jsr _ld_fput
@next:  lda lf_n
        clc
        adc #N_SIZE
        sta lf_n
        bcc :+
        inc lf_n + 1
:       inc lf_k
        jmp @node

; (ld_finds's) the node's field y << 2, in A, X
lf_arg:
        lda lf_n
        sta ptr1
        lda lf_n + 1
        sta ptr1 + 1
        lda (ptr1),y
        ldx #0
        stx tmp1
        asl a
        rol tmp1
        asl a
        rol tmp1
        ldx tmp1
        rts

; (ld_finds's) character lf_b + LD_NODE's bytes (lf_bytes), or A's
; (lf_bytes0), in lf_set: A, X
lf_bytes:
        lda lf_b
        clc
        adc #LD_NODE
lf_bytes0:
        ldx #0
        stx tmp1
        asl a
        rol tmp1
        asl a
        rol tmp1
        asl a
        rol tmp1
        clc
        adc lf_set
        pha
        lda tmp1
        adc lf_set + 1
        tax
        pla
        rts
