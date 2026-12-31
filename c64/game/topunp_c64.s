;
;  topunp_c64.s - LANDER's unpacker for its own files (lndtopo,
;  lndspr: tools/toppack.py), at $FE00 (prg.cfg TOPCODE: a segment of
;  the packed program, tools/pack.py --top, which the resident block's
;  switch unpacks there).  The world's map and the sprites take the
;  rest of the RAM from $C000 (main_lander.c), so the unpacker lives
;  above them, where nothing else goes.
;
;  A file packed for it loads so that it ends at TOP_END: tools/lzb.py's
;  stream, then the stream's start and the address it unpacks to
;  (words).  top_unpack unpacks the file loaded last in place
;  (game/unlzb.inc; toppack.py checks that the writing never overtakes
;  the reading).  $01 as LANDER keeps it ($35: the RAM under the
;  KERNAL; $34 for lndspr, whose first part goes under the I/O, with
;  interrupts off); cc65's scratch zero page (the lander's interrupts are not on
;  yet, and the music's player has its own).
;
        .export _top_unpack
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

TOP_END = $FE00                     ; (tools/toppack.py's END)

src     = ptr1                      ; (unlzb.inc's)
dst     = ptr2
cp      = ptr3
lenlo   = tmp1
lenhi   = tmp2
lit     = tmp3
tok     = tmp4

        .segment "TOPCODE"

; void top_unpack (void): the file that ends at TOP_END, to its place
_top_unpack:
        .assert dst = src + 2, error, "src, dst: cc65's ptr1, ptr2"
        ldx #3
:       lda TOP_END - 4,x           ; src, then dst
        sta src,x
        dex
        bpl :-
        jmp unpack

        .include "unlzb.inc"
        rts                         ; (unp_done)

; (unlzb.inc: src entered a page; the input is all there)
unp_page:
        ldy #0
        rts
