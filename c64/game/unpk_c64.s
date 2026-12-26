;
;  unpk_c64.s - comm_unpack: tools/pack.py's format unpacked from C
;  (game/unpack.inc), for the COMM program's text banks and script
;  overlays, unpacked in place (main_comm.c load_packed).
;
;  void __fastcall__ comm_unpack (void *dst, const void *src);
;  void __fastcall__ comm_unpack_io (void *dst, const void *src);
;      the same with the I/O out (and the interrupts off): to the RAM
;      under it (the dialogue's banks, COMM_TBANK_BUF)
;
        .export _comm_unpack, _comm_unpack_io
        .import popax
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3

src     = ptr1
dst     = ptr2
cp      = ptr3
lenlo   = tmp1
lenhi   = tmp2
bitbuf  = tmp3

        .code
_comm_unpack:
        sta src
        stx src+1
        jsr popax
        sta dst
        stx dst+1
        jmp unpack

_comm_unpack_io:
        sta src
        stx src+1
        jsr popax
        sta dst
        stx dst+1
        sei
        lda #$34                    ; RAM everywhere (irq_c64.s: $35)
        sta $01
        jsr unpack
        lda #$35
        sta $01
        cli
        rts

        .include "unpack.inc"
        rts                         ; (unp_done)
