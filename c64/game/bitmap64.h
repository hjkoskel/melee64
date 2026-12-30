/*
 *  bitmap64.h - drawing on the hires bitmap of the bitmap programs
 *  (STARMAP, later SOLARSYS, COMM, ...: C64FULLUQMPORT.md §5.1): VIC bank
 *  3, the 320x200 bitmap at $E000 (under the KERNAL, which the programs
 *  bank out), its colours (one foreground and one background colour per
 *  8x8 cell, the high and low nibble) in the screen matrix at $C000.
 *
 *  On the host both are plain arrays, so the host draws the same bytes
 *  as the C64 (render checks: bm_hash).
 *
 *  Each cell also has a priority (bm_prio): bm_cell sets a cell's
 *  colour only over a lower or equal priority, so what matters most in
 *  a cell (a star over a sphere over the grid) keeps its colour.
 *
 *  Strict C89.
 */

#ifndef BITMAP64_H
#define BITMAP64_H

#include "physics64.h"

#define BM_WIDTH   320
#define BM_HEIGHT  200
#define BM_COLS    40
#define BM_ROWS    25

#ifdef __CC65__
#define BM_BITMAP  ((ph_u8 *) 0xE000)
#define BM_SCREEN  ((ph_u8 *) 0xC000)
#else
extern ph_u8 bm_bitmap_mem[8000];
extern ph_u8 bm_screen_mem[1000];
#define BM_BITMAP  bm_bitmap_mem
#define BM_SCREEN  bm_screen_mem
#endif

extern ph_u8 bm_prio[BM_COLS * BM_ROWS];

/* the clip rectangle: x0 <= x < x1, y0 <= y < y1 (bm_clip) */
extern ph_i16 bm_x0, bm_x1, bm_y0, bm_y1;

/* the hires bitmap on (C64: VIC bank 3, $C000 / $E000), cleared */
void bm_init (void);
/* the bitmap off: the screen blank (before a switch) */
void bm_off (void);
/* everything cleared: no pixels, colours fg / bg, priorities 0 */
void bm_clear (ph_u8 fg, ph_u8 bg);
/* cells cx..cx+w-1, cy..cy+h-1: no pixels, colours fg / bg, priority 0 */
void bm_clear_cells (ph_u8 cx, ph_u8 cy, ph_u8 w, ph_u8 h, ph_u8 fg,
        ph_u8 bg);
void bm_clip (ph_i16 x0, ph_i16 y0, ph_i16 x1, ph_i16 y1);

/* a pixel, if in the clip rectangle */
void bm_plot (ph_i16 x, ph_i16 y);
/* 16 pixels from x on in row y XORed in (bit 15 pixel x; the clip
 * rectangle's) */
void bm_xor_row (ph_i16 x, ph_i16 y, ph_u16 bits);
/* the cell of pixel x, y (in the clip rectangle) gets foreground
 * colour fg if its priority is prio or lower; returns 1 if it did */
ph_u8 bm_cell (ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio);
/* a cell's background colour */
void bm_cell_bg (ph_u8 cx, ph_u8 cy, ph_u8 bg);
/* the priority of the cell of pixel x, y (0 outside the clip) */
ph_u8 bm_cell_prio (ph_i16 x, ph_i16 y);

/* The map area: x 0..255, y 0..199.  The ovals and dotted lines clip to
 * it as well as to the clip rectangle (the 6502 routines test a
 * coordinate by its high byte). */
#define BM_MAP_W 256
#define BM_MAP_H 200

/* an oval's outline: centre, horizontal radius rx (up to 8000), and a
 * vertical one of ry_frac / 256 of it (so it never has gaps); pixels
 * only where the cell's priority is prio or lower, and those cells get
 * colour fg */
void bm_oval (ph_i16 cx, ph_i16 cy, ph_i16 rx, ph_u8 ry_frac, ph_u8 fg,
        ph_u8 prio);

/* dotted lines (every other pixel) only in cells of priority 0, in
 * the clip rectangle: the grid behind everything else */
void bm_hline_free (ph_i16 x0, ph_i16 x1, ph_i16 y);
void bm_vline_free (ph_i16 x, ph_i16 y0, ph_i16 y1);

/* text in UQM's tiny font (data/tiny64.h), ASCII; returns the x after
 * it.  Only glyphs wholly in the clip rectangle are drawn; the cells
 * they are in get colour fg at priority prio (the pixels are drawn
 * whatever the priority). */
ph_i16 bm_text (ph_i16 x, ph_i16 y, const char *s, ph_u8 fg, ph_u8 prio);
ph_i16 bm_text_width (const char *s);

/* no pixels in pixel rows y..y+h-1 of cells cx..cx+w-1 (colours kept) */
void bm_clear_rows (ph_u8 cx, ph_u8 w, ph_u8 y, ph_u8 h);

/* The cores of the above: bm_c64.s on the C64, C (bitmap64.c) on the
 * host; the render checks show they draw the same.  Their arguments: */
extern ph_u8 bm_fgs;                /* the colour, << 4 */
extern ph_u8 bm_pr;                 /* the priority */
extern ph_i16 bm_cx, bm_cy;         /* bm_oval_core: the centre, */
extern ph_i16 bm_rx;                /*   the radius (1..8000), */
extern ph_u8 bm_frac;               /*   ry_frac */
extern ph_u8 bm_lx, bm_ly;          /* the lines' x or y (map), */
extern ph_u8 bm_l0, bm_l1;          /*   from, to (inclusive) */
extern ph_u8 bm_gy;                 /* bm_text_core: y (0..192), */
extern ph_i16 bm_tx;                /*   x, */
extern const char *bm_ts;           /*   the string */
extern ph_u16 bm_gx;                /*   (a glyph's x, */
extern const ph_u8 *bm_gp;          /*   the glyph) */
extern ph_u8 bm_dx, bm_dy;          /* bm_star_dot_core: the point */

/* the oval's walk: bm_oval_core sets its state at x 0 from bm_rx and
 * bm_frac, bm_oval_run draws its steps from it while x <= y and x <=
 * bm_ostop; bm_oval_large, for a large oval, only the steps that may
 * show (bm_osmax: rx * frac / 256), jumping the walk between them */
extern ph_u16 bm_ostop;
extern ph_i16 bm_osmax;
#ifndef __CC65__                    /* (the C64's: bm_c64.s's own) */
extern ph_u16 bm_ox, bm_oy;         /* x, y */
extern ph_i16 bm_od;                /* the midpoint's d */
extern ph_u32 bm_oax, bm_oay;       /* x, y * bm_frac (24 bits) */
#endif
void bm_oval_core (void);
void bm_oval_run (void);
void bm_oval_large (void);
void bm_hline_core (void);          /* y bm_ly, x bm_l0..bm_l1 */
void bm_vline_core (void);          /* x bm_lx, y bm_l0..bm_l1 (even) */
void bm_text_core (void);           /* (bm_tx: after the text) */
void bm_star_dot_core (void);
void bm_odot_core (void);           /* the pixel when the colour was */
void bm_xor_core (void);            /* bm_xor_row's: x bm_dx (0..255), y
                                     * bm_dy, bits bm_l0 (left), bm_l1 */       /* the pixel always, the colour when
                                     * the priority allows */

/* a 16-bit hash (Fletcher) of the bitmap and the colours: the host and
 * the C64 must agree */
ph_u16 bm_hash (void);

#endif /* BITMAP64_H */
