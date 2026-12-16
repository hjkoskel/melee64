/*
 *  display.h - the ONE video interface MELEE64 game code uses.
 *
 *  Two implementations, selected at build time:
 *    display_host.c  - backed by the fake VIC-II (c64/vicii.c), for
 *                      PC development and automated testing.
 *    display_c64.c   - backed by the real VIC-II: disp_poke() is a store
 *                      to the actual $D000.. address space, disp_render()
 *                      and disp_advance() are no-ops.
 *
 *  The game logic (battle.c, menu code, ...) is compiled against this
 *  header and is identical in both builds.  Addresses used by the game
 *  are the real C64 addresses ($D011, $D018, $0400 screen RAM, ...),
 *  which is exactly why the fake VIC-II models the same address space.
 */

#ifndef DISPLAY_H
#define DISPLAY_H

typedef unsigned char  disp_u8;
typedef unsigned short disp_u16;
typedef unsigned long  disp_u32;

void disp_init (void);
void disp_reset (void);

/* Memory-mapped access.  C64: direct load/store (macros, so cc65 emits a
 * plain STA/LDA).  Host: function calls into the fake VIC bus. */
#if defined(__CC65__)
#define disp_poke(addr, val) (*(volatile disp_u8 *) (addr) = (disp_u8) (val))
#define disp_peek(addr)      (*(volatile disp_u8 *) (addr))
#else
void  disp_poke (disp_u16 addr, disp_u8 val);
disp_u8 disp_peek (disp_u16 addr);
#endif

/* Write window to the RAM under the I/O area ($D000-$DFFF).  Between
 * begin/end, disp_poke() to $D000-$DFFF stores into RAM (the VIC in bank 3
 * can show it) instead of the chips.  C64: interrupts off and $01 = $34
 * (all RAM).
 * Only plain RAM writes are allowed inside the window. */
void disp_ram_begin (void);
void disp_ram_end (void);

/* Frame timing.  C64: no-op (hardware runs the beam).
 * Host: advances the fake raster and fires the raster IRQ callback. */
void    disp_advance (disp_u32 cycles);
disp_u16 disp_raster (void);

/* Present one frame.  C64: no-op.  Host: renders fake VIC to framebuffer. */
void disp_render_frame (void);

/* Current mode geometry (320x200 / 160x200 / ...). */
void disp_frame_size (disp_u16 *w, disp_u16 *h);

/* Host only: rendered framebuffer, RGB888, w*h*3 bytes, row-major.
 * Returns NULL in the C64 build. */
const disp_u8 *disp_framebuffer (disp_u16 *w, disp_u16 *h);

/* Host only: install a raster-IRQ callback (for testing IRQ-driven
 * effects).  NULL user pointer disables. */
typedef void (*disp_irq_fn) (void *user);
void disp_set_irq_callback (disp_irq_fn cb, void *user);

#endif /* DISPLAY_H */