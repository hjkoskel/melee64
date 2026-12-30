;
;  sspanel_c64.s - SOLARSYS's flight panel picture, from UQM's status
;  panel (sis.c: DrawPC_SIS's FUEL and CREW, DrawFlagshipStats' gauges,
;  the flagship with DrawThrusters, DrawTurningJets and DrawModules,
;  DrawSupportShips' escorts): the panel's cell rows PN_CY..24
;  (game/ipdraw64.h); the rows above them and the date are ipdraw64.c's
;  (ip_panel, ip_date).
;
;  It is the file spnl (tools/mkspnl.sh: its head game/pnovl_c64.s,
;  ssovl.cfg at the events' slot, packed), run once as the program
;  starts and again after the rare events' file (main_solarsys.c
;  pn_load): the picture stays in the bitmap, which the flight's redraws
;  leave alone (bitmap64.c BM_KEEP_PANEL).  It loads into the bitmap's
;  RAM below the picture's first panel byte (PN_SIZE, the Makefile),
;  over the program's entry code (done by then) or the events' file.
;
;  The picture's cells, the pieces and the icons: data/panel64.inc
;  (tools/mkpanel.py).  The gauges' numbers: ipdraw64.c's tiny font
;  (bm_text).
;
        .export _pn_draw
        .import _bm_text, _bm_text_width
        .import _bm_x0, _bm_x1, _bm_y0, _bm_y1
        .import pushax, pusha
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

; (C constants: make chkasm)
RES_GAME    = $B6E0                 ; g_uqm (game/res64.h)
PN_CY       = 9                     ; ipdraw64.h
PANEL_X     = 248                   ; SSR_PANEL_X
UG_DRIVE    = 825                    ; offsetof (uqm_game, drive_slots)
UG_JET      = 836                    ; offsetof (uqm_game, jet_slots)
UG_MODULE   = 844                    ; offsetof (uqm_game, module_slots)
UG_NESC     = 2208                  ; offsetof (uqm_game, n_escorts)
UG_ESCRACE  = 2209                  ; offsetof (uqm_game, escort_race)
UG_FUEL     = 790                    ; offsetof (uqm_game, fuel)
UG_CREW     = 788                    ; offsetof (uqm_game, crew_enlisted)
N_DRIVE     = 11                    ; NUM_DRIVE_SLOTS
N_JET       = 8                     ; NUM_JET_SLOTS
N_MODULE    = 16                    ; NUM_MODULE_SLOTS
P_THRUSTER  = 1                     ; FUSION_THRUSTER
P_JETS      = 2                     ; TURNING_JETS
P_EMPTY     = 20                    ; EMPTY_SLOT
MAX_ESC     = 12                    ; MAX_BUILT_SHIPS
C_DGREY_BG  = $1B                   ; C_WHITE << 4 | C_DGREY

BMP     = $E000
SCR     = $C000
CX0     = PANEL_X / 8 + 1            ; (cell 31: the margin, ip_panel's)
NROWS   = 25 - PN_CY                ; the picture's and the rows below

        .include "data/panel64.inc"

; each cell row's first panel byte in the bitmap, its first colour
rowlo:
.repeat NROWS, I
        .byte <(BMP + (PN_CY + I) * 320 + CX0 * 8)
.endrep
rowhi:
.repeat NROWS, I
        .byte >(BMP + (PN_CY + I) * 320 + CX0 * 8)
.endrep
crowlo:
.repeat NROWS, I
        .byte <(SCR + (PN_CY + I) * 40 + CX0)
.endrep
crowhi:
.repeat NROWS, I
        .byte >(SCR + (PN_CY + I) * 40 + CX0)
.endrep

; the escorts' places (sis.h SUPPORT_SHIP_PTS): escort i on the left
; (even i) or the right, in grid row esc_row[i / 2] (2 cells each)
esc_row:
        .byte 2, 3, 1, 4, 0, 5

; the variables (in the file: zero as it loads)
mapi:   .byte 0                     ; the picture's cell
cy:     .byte 0
cx:     .byte 0
slot:   .byte 0
px:     .byte 0                     ; an escort's icon's x
pcx:    .byte 0                     ; a piece's x
b0:     .byte 0                     ; its three bytes
b1:     .byte 0
b2:     .byte 0
nrow:   .byte 0
num:    .word 0                     ; a gauge's value
buf:    .res 6                      ; its digits

; ptr1 = row Y's first bitmap byte, ptr2 = its first colour
row_ptrs:
        lda rowlo,y
        sta ptr1
        lda rowhi,y
        sta ptr1+1
        lda crowlo,y
        sta ptr2
        lda crowhi,y
        sta ptr2+1
        rts

; void pn_draw (void)
_pn_draw:
        ; the picture's cells
        lda #0
        sta mapi
        sta cy
@row:   ldy cy
        jsr row_ptrs
        lda #0
        sta cx
@cell:  ldx mapi
        lda pn_map,x
        tax
        ldy cx
        lda pn_ccol,x
        sta (ptr2),y
        txa                         ; ptr3 = pn_cell + 8 * index
        ldx #0
        stx ptr3+1
        asl a
        rol ptr3+1
        asl a
        rol ptr3+1
        asl a
        rol ptr3+1
        clc
        adc #<pn_cell
        sta ptr3
        lda ptr3+1
        adc #>pn_cell
        sta ptr3+1
        ldy #7
@copy:  lda (ptr3),y
        sta (ptr1),y
        dey
        bpl @copy
        lda ptr1
        clc
        adc #8
        sta ptr1
        bcc :+
        inc ptr1+1
:       inc mapi
        inc cx
        lda cx
        cmp #PN_W
        bne @cell
        inc cy
        lda cy
        cmp #PN_ROWS
        bne @row

        ; the rows below it empty (the date's: ip_date)
@below: ldy cy
        jsr row_ptrs
        ldy #PN_W * 8 - 1
        lda #0
:       sta (ptr1),y
        dey
        bpl :-
        ldy #PN_W - 1
        lda #C_DGREY_BG
:       sta (ptr2),y
        dey
        bpl :-
        inc cy
        lda cy
        cmp #NROWS
        bne @below

        ; the flagship: its thrusters, turning jets and modules
        ldx #0
@drive: lda RES_GAME + UG_DRIVE,x
        cmp #P_THRUSTER
        bne :+
        stx slot
        lda #0
        jsr piece
        lda #1
        jsr piece
        ldx slot
:       inx
        cpx #N_DRIVE
        bne @drive
        ldx #0
@jet:   lda RES_GAME + UG_JET,x
        cmp #P_JETS
        bne :+
        stx slot
        lda #2
        jsr piece
        lda #3
        jsr piece
        ldx slot
:       inx
        cpx #N_JET
        bne @jet
        ldx #0
@mod:   lda RES_GAME + UG_MODULE,x
        cmp #P_EMPTY
        bcs :+
        stx slot
        clc
        adc #1                      ; (UQM's frame: the module + 3)
        jsr piece
        ldx slot
:       inx
        cpx #N_MODULE
        bne @mod

        ; the escorts' icons, each over 2 x 2 cells of its grid
        lda #0
        sta slot
@esc:   lda slot
        cmp RES_GAME + UG_NESC
        bcc :+
        jmp gauges
:       cmp #MAX_ESC
        bcc :+
        jmp gauges
:       tax
        lda RES_GAME + UG_ESCRACE,x
        and #$1F                    ; (gstate64.h ESC_RACE)
        cmp #PN_NRACES
        bcs @next
        tax
        lda pn_icon_lo,x
        sta ptr3
        lda pn_icon_hi,x
        sta ptr3+1
        lda slot                    ; px: 0 or 48
        and #1
        beq :+
        lda #48
:       sta px
        lda slot
        lsr a
        tax
        lda esc_row,x
        asl a
        sta cy                      ; the grid row's first cell row
        jsr esc_cells
        inc cy
        jsr esc_cells
        dec cy
        ldy #1                      ; y: the grid row's, + the first row
        lda cy
        asl a
        asl a
        asl a
        clc
        adc (ptr3),y
        tax
        iny
        lda (ptr3),y
        sta nrow
        lda ptr3                    ; ptr3: the rows
        clc
        adc #3
        sta ptr3
        bcc @irow
        inc ptr3+1
@irow:  lda nrow
        beq @next
        ldy #0
        lda (ptr3),y
        sta b0
        iny
        lda (ptr3),y
        sta b1
        txa
        pha
        tay
        lda px
        jsr or16
        pla
        tax
        inx
        lda ptr3
        clc
        adc #2
        sta ptr3
        bcc :+
        inc ptr3+1
:       dec nrow
        jmp @irow
@next:  inc slot
        jmp @esc

        ; the gauges (UQM: the fuel in whole units), in their rows'
        ; colours
gauges: lda #<(CX0 * 8)
        sta _bm_x0
        lda #>(CX0 * 8)
        sta _bm_x0+1
        lda #<320
        sta _bm_x1
        lda #>320
        sta _bm_x1+1
        lda #0
        sta _bm_y0
        sta _bm_y0+1
        sta _bm_y1+1
        lda #200
        sta _bm_y1
        ; the fuel / 100 (FUEL_TANK_SCALE), by subtraction
        lda RES_GAME + UG_FUEL
        sta b0
        lda RES_GAME + UG_FUEL+1
        sta b1
        lda RES_GAME + UG_FUEL+2
        sta b2
        lda #0
        sta num
        sta num+1
@div:   lda b0
        sec
        sbc #100
        tax
        lda b1
        sbc #0
        tay
        lda b2
        sbc #0
        bcc @divd
        sta b2
        sty b1
        stx b0
        inc num
        bne @div
        inc num+1
        bne @div
@divd:  ldx #1
        lda #PN_FUEL_C
        jsr number
        lda RES_GAME + UG_CREW
        sta num
        lda RES_GAME + UG_CREW+1
        sta num+1
        ldx #PN_ROWS - 1
        lda #PN_CREW_C
        ; (to number, which returns from pn_draw)

; num in decimal centred in the picture's middle cells (2..5) of cell
; row X, colour A
number: pha
        txa
        clc
        adc #PN_CY
        asl a
        asl a
        asl a
        sta cy                      ; its pixel row
        ldx #5                      ; the digits from buf + 5 down
        lda #0
        sta buf+5
@dig:   lda #0                      ; num /= 10, the remainder in A
        ldy #16
@bit:   asl num
        rol num+1
        rol a
        cmp #10
        bcc :+
        sbc #10
        inc num
:       dey
        bne @bit
        ora #'0'
        dex
        sta buf,x
        lda num
        ora num+1
        bne @dig
        stx cx                      ; the first digit's offset
        ; x = the picture's x + 16 + (32 - width) / 2
        txa
        clc
        adc #<buf
        sta ptr3
        lda #>buf
        adc #0
        sta ptr3+1
        lda ptr3
        ldx ptr3+1
        jsr _bm_text_width
        sta tmp1
        lda #32
        sec
        sbc tmp1
        lsr a
        clc
        adc #<(CX0 * 8 + 16)
        ldx #>(CX0 * 8 + 16)
        bcc :+
        inx
:       jsr pushax                  ; x
        lda cy
        ldx #0
        jsr pushax                  ; y
        lda ptr3
        ldx ptr3+1
        jsr pushax                  ; s
        pla
        jsr pusha                   ; fg
        lda #$FF                    ; prio
        jmp _bm_text

; piece A (UQM's frame A + 2) in slot `slot' (3 pixels up a slot)
piece:  asl a
        asl a
        asl a
        tax                         ; its 8 bytes
        lda slot
        sta tmp1
        asl a
        adc tmp1                    ; 3 * slot (< 48: no carry)
        sta tmp1
        lda pn_piece+1,x
        sec
        sbc tmp1
        sta tmp2                    ; y
        lda pn_piece,x
        sta pcx                     ; x
        lda #3
        sta tmp3
@r:     lda pn_piece+2,x
        sta b0
        lda pn_piece+3,x
        sta b1
        txa
        pha
        lda pcx
        ldy tmp2
        jsr or16
        pla
        tax
        inx
        inx
        inc tmp2
        dec tmp3
        bne @r
        rts

; the 2 cells of an escort's icon in cell row cy at px: empty, the
; icon's colour (ptr3: the icon)
esc_cells:
        ldy cy
        jsr row_ptrs
        lda px
        clc
        adc ptr1
        sta ptr1
        bcc :+
        inc ptr1+1
:       ldy #15
        lda #0
:       sta (ptr1),y
        dey
        bpl :-
        ldy #0
        lda (ptr3),y
        asl a
        asl a
        asl a
        asl a                       ; (fg << 4 | black)
        pha
        lda px
        lsr a
        lsr a
        lsr a
        tay
        pla
        sta (ptr2),y
        iny
        sta (ptr2),y
        rts

; b0 b1 (16 pixels, bit 7 of b0 the leftmost) ORed in at the picture's
; pixel A (x), Y (y)
or16:
        pha
        tya
        and #7
        sta tmp4
        tya
        lsr a
        lsr a
        lsr a
        tay
        lda rowlo,y
        sta ptr1
        lda rowhi,y
        sta ptr1+1
        pla
        pha
        and #$F8
        clc
        adc tmp4
        adc ptr1
        sta ptr1
        bcc :+
        inc ptr1+1
:       lda #0
        sta b2
        pla
        and #7
        beq @or
        tax
@sh:    lsr b0
        ror b1
        ror b2
        dex
        bne @sh
@or:    ldy #0
        lda b0
        ora (ptr1),y
        sta (ptr1),y
        ldy #8
        lda b1
        ora (ptr1),y
        sta (ptr1),y
        ldy #16
        lda b2
        ora (ptr1),y
        sta (ptr1),y
        rts
