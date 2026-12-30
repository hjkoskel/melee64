;
; orbovl_c64.s - the head of ORBIT's overlays (orbovl.cfg, orbsph.cfg):
; the PRG's load address, then its entry (game/orbsph64.h): its
; variables (not in the file) cleared, then orbtopo's orb_topo_main,
; orbsph's (SPH) orb_sph_main or gevo's (CLK, game/orbclk64.c)
; orb_clock_main.
;
        .import __SLOT_START__, __BSS_RUN__, __BSS_SIZE__
        .importzp ptr1
.if .defined (SPH)
        .import _orb_sph_main
.elseif .defined (CLK)
        .import _orb_clock_main
.else
        .import _orb_topo_main
.endif
        .segment "LOADADDR"
        .addr __SLOT_START__
        .segment "SHDR"
        jmp start

        .code
start:  lda #<__BSS_RUN__
        sta ptr1
        lda #>__BSS_RUN__
        sta ptr1 + 1
        lda #0
        tay
        ldx #>__BSS_SIZE__          ; the whole pages
        beq @part
@page:  sta (ptr1),y
        iny
        bne @page
        inc ptr1 + 1
        dex
        bne @page
@part:  ldy #<__BSS_SIZE__          ; the rest
        beq @go
@byte:  dey
        sta (ptr1),y
        bne @byte
@go:
.if .defined (SPH)
        jmp _orb_sph_main
.elseif .defined (CLK)
        jmp _orb_clock_main
.else
        jmp _orb_topo_main
.endif
