/*
 *  ipdraw64.h - what the SOLARSYS and ORBIT programs both draw on the
 *  hires bitmap (game/bitmap64.c): UQM's SIS window of 242 x 227 at x
 *  SSR_X0, its rows scaled by 7/8 to the screen's 200, the panel right
 *  of it; the worlds from their masks (data/ip64.h) in their colours.
 *  Strict C89.
 */

#ifndef IPDRAW64_H
#define IPDRAW64_H

#include "sysgen64.h"
#include "data/ip64.h"

#define SSR_X0      3               /* the window's left edge          */
#define SSR_PANEL_X 248             /* the panel: cells 31..39         */
#define SSR_W       242             /* SIS_SCREEN_WIDTH                */
#define SSR_H       227             /* SIS_SCREEN_HEIGHT               */

/* a SIS window row on the screen */
#define SSR_Y(y) ((ph_i16) (((ph_i16) (y) * 7) >> 3))

/* the cells' priorities: the background's stars give way to the
 * orbits, the orbits to the worlds, the worlds to the text */
#define PRIO_STAR  0
#define PRIO_ORBIT 1
#define PRIO_WORLD 2

/* the masks' bytes from offset off on (ip_frame_off: a frame's rows):
 * with IP64_MASK_IO (SOLARSYS) the masks are in the RAM under the I/O
 * (prg.cfg IODATA), and ip_mask_row copies a row's 8 bytes out
 * (game/io_c64.s; the next call reuses the buffer) */
#ifdef IP64_MASK_IO
const ph_u8 *__fastcall__ ip_mask_row (ph_u16 off);
ph_u8 __fastcall__ ip_mask_byte (ph_u16 off);
#else
#define ip_mask_row(off) (ip_mask + (off))
#define ip_mask_byte(off) (ip_mask[off])
#endif

/* frame f's mask at its hot spot (x, y: the SIS window), colour fg */
void ip_stamp (ph_u8 f, ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio);

/* SetPlanetColorMap: a world's colour */
ph_u8 ip_world_color (const sys_desc *world);

/* a world's frame in the inner view (ValidateInnerOrbits: a planet 3
 * sizes up, a moon 2; lit from the sun) */
ph_u8 ip_world_frame (const sys_desc *world);

/* the panel: the star's name (g_uqm.star_name), its coordinates, and
 * "Planet n" when planet (1..) is not 0 */
void ip_panel (ph_u8 planet);

/* SS_PANEL (the game's SOLARSYS): the panel as UQM's status panel.
 * ip_panel draws its rows above PN_CY (the place, the captain, the
 * ship's name, the landers: ip_landers); the file spnl
 * (game/sspanel64.c pn_draw) its picture from row PN_CY on, kept by
 * the view's redraws (bitmap64.c
 * BM_KEEP_PANEL); ip_date the date in row PN_DATE when it changed (or
 * after ip_panel) */
#define PN_CY   9
#define PN_DATE 22
#define PN_X    256                 /* the panel: cells 32..39 (31: black,
                                     * the space) */
#ifdef SS_PANEL
void ip_date (void);
/* the landers in the row above the picture (game/ssr_c64.s): each
 * 3 x 3, 2 pixels apart, centred on a black strip, as sis.c
 * DrawLanders */
void ip_landers (void);
#endif

#endif
