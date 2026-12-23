/*
 *  ssr64.h - the interplanetary view on the C64 (game/ssr64.c): UQM's
 *  DrawSystem on the hires bitmap (game/bitmap64.c), the flagship as a
 *  sprite (built from its frames: ssr_ship_sprites).
 *
 *  The SIS window (242 x 227) is at x SSR_X0, its rows scaled by 7/8 to
 *  the 200 of the screen; the panel is right of it (ipdraw64.h).  The
 *  orbit's screens are the ORBIT program's (orbr64.h).  The view is drawn
 *  again only when it changes (the zoom, inner / outer): the planets
 *  stay where they are while the flagship flies (as UQM's saved
 *  SolarSysFrame).  Strict C89.
 */

#ifndef SSR64_H
#define SSR64_H

#include "ss64.h"
#include "ipdraw64.h"

/* the bitmap and the flagship's sprite on; the view drawn */
void ssr_init (void);

/* a frame: the view again if it changed (or the star: a new system),
 * the flagship's sprite */
void ssr_frame (void);

/* the next frame: the whole view drawn again */
void ssr_invalidate (void);

/* the flagship's 16 sprites (16 * 64 bytes) at d */
void ssr_ship_sprites (ph_u8 *d);

/* where the flagship's sprite is (the host's pictures, the checks):
 * pixel x, y of the screen (the hot spot), its shape, whether it shows */
extern ph_i16 ssr_spr_x, ssr_spr_y;
extern ph_u8 ssr_spr_frame, ssr_spr_on;

#endif
