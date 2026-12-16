/*
 *  fake VIC-II (MOS 6569) - C89 software model of the C64 video chip.
 *
 *  Purpose
 *  -------
 *  The MELEE64 port is developed on a host first: game/display logic is
 *  written against this small API, so the exact same display layer can be
 *  compiled two ways:
 *
 *    - host build   : links against the fake VIC-II in vicii.c (fast,
 *                     testable, framebuffer rendered to PPM/SDL)
 *    - C64 build    : links against real hardware (vicii_poke() becomes a
 *                     store to $D000..$D02E, vicii_render() is a no-op)
 *
 *  The fake chip models (PAL 6569 only):
 *    - the full 64 KiB address space as seen by the CPU (vicii ram[])
 *    - VIC-II registers $D000-$D02F (stored in ram[], re-read every frame)
 *    - CIA #2 $DD00 VIC bank select and $D018 memory mapping, including
 *      the character-ROM shadow at $1000-$1FFF of banks 0 and 2
 *    - colour RAM $D800-$DBE7, one byte per cell (low nibble)
 *    - text / MC text / ECM / hires bitmap / MC bitmap modes
 *    - 8 sprites: pointers at screen+$3F8, hires 24x21 or MC 12x21
 *      (2-wide pixels), X/Y expand, $D01B priority, collisions
 *    - raster counter + raster IRQ ($D01A bit 0), PAL timing
 *
 *  Remaining approximations: whole-frame rendering (no mid-frame raster
 *  splits), no border/badline cycle stealing, the display window is
 *  rendered as 320x200 without the border area.  VICE (x64sc -pal) is
 *  the reference for anything timing-related.
 *
 *  C89: no // comments, declarations at block start, no stdint/bool.
 */

#ifndef VICII_H
#define VICII_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned char vic_u8;
typedef unsigned short vic_u16;
typedef unsigned long vic_u32;

/* --- VIC-II register offsets from $D000 ------------------------------- */
#define VIC_M0X        0x00    /* sprite 0-7 X (low 8 bits), interleaved  */
#define VIC_M7Y        0x0F    /*   with Y at +1, +3, ... +15            */
#define VIC_SPX8       0x10    /* bit n = sprite n X bit 8               */
#define VIC_CR1         0x11    /* RST8 ECM BMM DEN RSEL YSCROLL         */
#define VIC_RASTER      0x12    /* read: raster low 8, write: IRQ compare */
#define VIC_LPX         0x13
#define VIC_LPY         0x14
#define VIC_SPRITE_EN   0x15    /* bit n = sprite n enable               */
#define VIC_CR2         0x16    /* RES MCM CSEL XSCROLL                  */
#define VIC_SPRITE_YE   0x17    /* bit n = sprite n Y expand             */
#define VIC_MEMSETUP    0x18    /* bits 7-4: screen (1K units)           */
                                /* bits 3-1: charset (2K units)          */
#define VIC_IRQSTA      0x19
#define VIC_IRQENB      0x1A
#define VIC_SPRITE_DP   0x1B    /* data priority (not modeled)           */
#define VIC_SPRITE_MC   0x1C    /* multicolor select (not modeled)       */
#define VIC_SPRITE_XE   0x1D    /* bit n = sprite n X expand             */
#define VIC_COLLIDES    0x1E    /* sprite-sprite collision               */
#define VIC_COLSBG      0x1F    /* sprite-background collision           */
#define VIC_BORDER      0x20
#define VIC_BG0         0x21
#define VIC_BG1         0x22
#define VIC_BG2         0x23
#define VIC_BG3         0x24
#define VIC_MM0         0x25
#define VIC_MM1         0x26
#define VIC_M0C         0x27    /* sprite 0-7 color, $D027-$D02E        */

/* CIA #2 (not part of the VIC, but needed for the VIC bank select) */
#define CIA2_VICBANK    0xDD00

/* --- CR1 bit masks ------------------------------------------------- */
#define VIC_CR1_RST8    0x80
#define VIC_CR1_ECM     0x40
#define VIC_CR1_BMM     0x20
#define VIC_CR1_DEN     0x10
#define VIC_CR1_RSEL    0x08
#define VIC_CR1_YSCROL  0x07

/* --- CR2 bit masks ------------------------------------------------- */
#define VIC_CR2_MCM     0x10
#define VIC_CR2_XSCROL  0x07

/* --- timing constants (PAL 6569: the only machine MELEE64 supports) ---- */
#define VIC_CYCLES_PER_LINE   63      /* PAL: 63 cycles/line              */
#define VIC_LINES_PER_FRAME   312     /* PAL: 312 lines/frame, 50.125 Hz  */

typedef void (*vic_irq_fn) (void *user);

typedef struct vicii_s vicii_t;

struct vicii_s
{
    vic_u8 ram[65536];       /* RAM, as the VIC sees it (incl. under I/O) */
    vic_u8 io[4096];         /* $D000-$DFFF I/O: VIC regs, colour RAM, CIAs */
    vic_u8 ram_under_io;     /* 1: CPU $D000-$DFFF accesses hit RAM ($01) */
    vic_u32 cycles;           /* master cycle counter */
    vic_u16 raster;           /* current raster line 0..311 */
    vic_u8 irq_pending;       /* raster IRQ latched */
    const vic_u8 *charset;    /* 2048-byte char ROM image, may be NULL */
    vic_irq_fn irq_cb;
    void *irq_user;
};

/* Lifecycle.  vicii_t contains 64 KiB of RAM: allocate it statically or
 * with a heap allocator suitable for the target (on the C64 the game talks
 * to real hardware instead and this struct is not used at all). */
void vicii_init (vicii_t *v);
void vicii_reset (vicii_t *v);

/* CPU-bus access.  $D000-$DFFF goes to the I/O area unless ram_under_io
 * is set (the C64's $01 CHAREN=0 configuration), like the real machine.
 * These are the only memory primitives the port's display layer uses; on
 * real hardware they compile to plain loads/stores. */
vic_u8 vicii_peek (vicii_t *v, vic_u16 addr);
void vicii_poke (vicii_t *v, vic_u16 addr, vic_u8 val);

/* Provide the 2 KiB character ROM image (all 256 glyphs x 8 bytes).
 * May be NULL (charset reads then return 0). */
void vicii_set_charset (vicii_t *v, const vic_u8 *rom2k);

/* Raster IRQ callback (optional). */
void vicii_set_irq_callback (vicii_t *v, vic_irq_fn cb, void *user);

/* Advance the beam by `cycles` CPU cycles; fires the IRQ callback for each
 * raster line where the raster crosses the $D012 compare value while the
 * raster IRQ is enabled ($D014 bit 5). */
void vicii_advance (vicii_t *v, vic_u32 cycles);
vic_u16 vicii_get_raster (const vicii_t *v);

/* Rendering ---------------------------------------------------------- */

/* Frame geometry for the current mode combination.
 * Returns 1 and fills w/h, or 0 for an illegal mode (black screen). */
int vicii_frame_size (const vicii_t *v, vic_u16 *w, vic_u16 *h);

/* Render the 320x200 display window into an RGB888 buffer (320*200*3
 * bytes, row-major R,G,B triplets). */
void vicii_render (vicii_t *v, vic_u8 *rgb);

/* The 16-color C64 palette as RGB888 triplets (48 bytes). */
extern const vic_u8 vicii_palette[16][3];

#ifdef __cplusplus
}
#endif

#endif /* VICII_H */