;
;  gev_c64.s - the slot of the rare game events' file (gameev64.c
;  GEV_LOAD; the file gameevr64.c's overlay, tools/mkgev.sh, its first
;  bytes a jmp to gev_rare), and its unpacker.
;
;  SOLARSYS (GEV_SLOT): the bitmap after the loader's save ($E300): the
;  view is drawn anew after it (main_solarsys.c).  HYPER: the RAM under
;  the KERNAL after its code there (hyper.cfg GEVSLOT, GEV_SIZE bytes:
;  ld65 checks they fit).
;
;  The file is packed (tools/gevpack.py: tools/lzb.py's format), loaded
;  so that it ends at the slot's end: the packed stream, then its start
;  (a word).  gev_unpack unpacks it in place to the slot's start
;  (game/unlzb.inc; gevpack.py checks that the writing never overtakes
;  the reading).  $01 as the programs keep it ($35: the RAM under the
;  KERNAL); cc65's scratch zero page, which no interrupt uses.
;
        .export _gev_slot, _gev_unpack
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

src     = ptr1                      ; (unlzb.inc's)
dst     = ptr2
cp      = ptr3
lenlo   = tmp1
lenhi   = tmp2
lit     = tmp3
tok     = tmp4

.ifdef GEV_SLOT
_gev_slot = GEV_SLOT
        .code
.else
        .segment "GEVSLOT"
_gev_slot:
        .res GEV_SIZE
        .segment "HICODE"           ; (HYPER: with gameev64.c, under the
.endif                              ; KERNAL)
GEV_END = _gev_slot + GEV_SIZE

; void gev_unpack (void): the loaded file into the slot
_gev_unpack:
        lda GEV_END - 2
        sta src
        lda GEV_END - 1
        sta src+1
        lda #<_gev_slot
        sta dst
        lda #>_gev_slot
        sta dst+1
        jmp unpack

.ifdef PN_SIZE
; void pn_unpack (void): SOLARSYS's panel file (game/sspanel64.c,
; tools/mkspnl.sh), packed as the events' to end at PN_SIZE bytes after
; the slot's start, into the slot's start
        .export _pn_unpack
_pn_unpack:
        lda _gev_slot + PN_SIZE - 2
        sta src
        lda _gev_slot + PN_SIZE - 1
        sta src+1
        lda #<_gev_slot
        sta dst
        lda #>_gev_slot
        sta dst+1
        jmp unpack
.endif

        .include "unlzb.inc"
        rts                         ; (unp_done)

; (unlzb.inc: src entered a page; the input is all there.  Near its
; end: a branch reaches it)
unp_page:
        ldy #0
        rts
