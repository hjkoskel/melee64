/*
 *  display_c64.c - display seam backed by the real VIC-II.
 *
 *  Compiled with cc65 for the C64 target.  disp_poke()/disp_peek() are
 *  plain memory-mapped accesses (the compiler optimizes them to LDA/STA
 *  absolute); the frame-timing and render calls are no-ops because the
 *  hardware VIC-II does the work.
 *
 *  NOTE: this file is only compiled for the C64 build (see Makefile
 *  C64 target).  It is deliberately kept free of anything the host
 *  compiler would choke on, but it is NOT compiled by the host Makefile.
 */

#include "display.h"

#include <stddef.h>   /* NULL */

/* On the C64 the whole 64 KiB address space is memory-mapped; the VIC
 * registers live at $D000-$D02F (mirrored every $40 through $D3FF).
 * cc65 provides no portable way to mark these volatile, so we use the
 * compiler's intrinsic via a small wrapper. */

#if defined(__CC65__)

static disp_u8 g_cpu_port;

void disp_ram_begin (void)
{
    __asm__ ("sei");
    g_cpu_port = *(volatile disp_u8 *) 0x0001;
    *(volatile disp_u8 *) 0x0001 = 0x34;   /* all RAM (no I/O) */
}

void disp_ram_end (void)
{
    *(volatile disp_u8 *) 0x0001 = g_cpu_port;
    __asm__ ("cli");
}

/* (UQM64's BATTLE: the rest unused, C64FULLUQMPORT.md section 5.6) */
#ifndef UQM_CAMP
void disp_advance (disp_u32 cycles)
{
    (void) cycles;    /* hardware beam runs on its own */
}

disp_u16 disp_raster (void)
{
    /* 9-bit raster: $D012 = bits 0-7, $D011 bit 7 = bit 8 */
    disp_u8 lo, hi;
    do
    {
        hi = *(volatile disp_u8 *) 0xD011;
        lo = *(volatile disp_u8 *) 0xD012;
    } while (hi != *(volatile disp_u8 *) 0xD011);
    return (disp_u16) (((disp_u16) (hi & 0x80) << 1) | lo);
}

void disp_render_frame (void)
{
    /* no-op: the VIC-II renders continuously */
}

void disp_frame_size (disp_u16 *w, disp_u16 *h)
{
    /* Mode geometry is derived from the control registers; the game sets
     * the mode itself, so report the canonical 320x200 hires grid. */
    if (w != NULL) *w = 320;
    if (h != NULL) *h = 200;
}

const disp_u8 *disp_framebuffer (disp_u16 *w, disp_u16 *h)
{
    if (w != NULL) *w = 0;
    if (h != NULL) *h = 0;
    return NULL;    /* no framebuffer on real hardware */
}

void disp_set_irq_callback (disp_irq_fn cb, void *user)
{
    (void) cb;
    (void) user;
    /* On the C64 the raster IRQ ($D01A/$D019) is installed by
     * irq_c64.s; not modelled by this seam. */
}

void disp_init (void)
{
    /* Nothing to allocate; the address space is the hardware's. */
}

void disp_reset (void)
{
    /* KERNAL power-on VIC state (text mode, bank 0, screen $0400). */
    disp_poke (0xD011, 0x1B);
    disp_poke (0xD016, 0xC8);
    disp_poke (0xD018, 0x15);
    disp_poke (0xDD00, (disp_peek (0xDD00) & 0xFC) | 0x03);
}
#endif

#else
#error "display_c64.c must be compiled with cc65 (__CC65__ not defined)"
#endif