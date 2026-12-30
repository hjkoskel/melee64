/*
 *  starmap64.h - the starmap (UQM's planets/pstarmap.c), the STARMAP
 *  program's logic and drawing, shared by the C64 program
 *  (main_starmap.c) and the host test (test_starmap.c).
 *  C64FULLUQMPORT.md §7.5.
 *
 *  The map is the 256x200 left part of the hires bitmap (bitmap64.h),
 *  the status panel the 64 pixels right of it.  UQM's 5 zoom levels;
 *  the universe (0..9999 both ways) maps to the screen as in UQM's
 *  universeToDispx/y, in 16.16 fixed point:
 *
 *    x = ((ux - origin.x) * SM_KX[zoom]) >> 16 + 127
 *    y = ((origin.y - uy) * SM_KY[zoom]) >> 16 + 99
 *
 *  Each cell of the bitmap has one foreground colour: a cell takes the
 *  colour of what matters most in it (SM_PRIO_*: a star over a sphere
 *  over the grid).  The fuel range is the cells' background colour.
 *
 *  Strict C89.
 */

#ifndef STARMAP64_H
#define STARMAP64_H

#include "gstate64.h"

#define SM_W        256             /* the map, pixels */
#define SM_H        200
#define SM_CX       127             /* its centre */
#define SM_CY       99
#define SM_COLS     32              /* the map, cells */
#define SM_PANEL_X  256             /* the status panel */
#define SM_MAX_ZOOM 4               /* UQM's MAX_ZOOM_SHIFT */

/* cell priorities: a cell's colour comes from the highest */
#define SM_PRIO_GRID   0
#define SM_PRIO_SPHERE 1
#define SM_PRIO_STAR   2            /* + STAR_TYPE */

/* the map's state */
extern ph_u8 sm_zoom;
extern ph_i16 sm_ox, sm_oy;         /* the universe at the centre */
extern ph_i16 sm_cux, sm_cuy;       /* the cursor, universe */
extern ph_i16 sm_star;              /* the star at the cursor, or -1 */

/* entering the map: the spheres catch up with the fleets (UpdateMap,
 * without the animation), zoom 0, the cursor at the autopilot target
 * or the ship */
void sm_enter (void);
/* the spheres catch up with the fleets: every race whose sphere is
 * known is seen where it is now and as strong (UpdateMap's end) */
void sm_update_spheres (void);

/* the universe on the map: screen x / y, or a value off the map */
ph_i16 sm_disp_x (ph_i16 ux);
ph_i16 sm_disp_y (ph_i16 uy);

/* the whole map and the panel (and sm_find_star) */
void sm_draw (void);
/* the panel only (the cursor moved) */
void sm_draw_panel (void);
/* only the panel's lines that follow the cursor */
void sm_draw_panel_cursor (void);

/* move the cursor by dx, dy screen pixels (UQM's UpdateCursorLocation):
 * returns 1 if the map was redrawn (the cursor left it) */
ph_u8 sm_move_cursor (ph_i16 dx, ph_i16 dy);
/* (sm_draw if it left the map: 1)                                      */
/* zoom in (dir > 0) or out on the cursor (ZoomStarMap); 1 if changed */
ph_u8 sm_zoom_by (ph_s8 dir);
/* the star at the cursor, if any: the cursor goes onto it and its name
 * is in sm_name (UpdateCursorInfo) */
void sm_find_star (void);
/* the cursor's star's name ("" if none) */
extern char sm_name[40];
/* the fuel to go from the ship to the cursor, in FUEL_TANK_SCALE units
 * (UpdateFuelRequirement) */
ph_u16 sm_fuel_required (void);

/* --- the search by name (game/smsearch64.c, UQM's DoStarSearch) --- */
#define SS_TEXT_SIZE 24             /* the typed text, with its NUL */
extern char ss_text[SS_TEXT_SIZE];  /* as typed (ASCII) */
extern ph_i16 ss_cur;               /* the match, in star_sorted; -1 */
extern ph_u8 ss_single_clust, ss_single_match;
/* the next match (MatchNextStar): reset 1 as the text changed */
void ss_match (ph_u8 reset);
/* the match's star (star_table's index), or -1 */
ph_i16 ss_star (void);
/* the cursor onto star k (star_table's), the map drawn again around it
 * if it is off the map, its name in sm_name (UpdateCursorLocation) */
void sm_goto_star (ph_i16 k);
/* the cursor back at ux, uy (a search undone) */
void sm_goto (ph_i16 ux, ph_i16 uy);
/* the panel's lower lines: the keys (on 0), the search's (1), only
 * the search's text (2) */
void sm_draw_search (ph_u8 on);

/* the screen position of the cursor, of the ship and of the autopilot
 * target (C64: the sprites); x < 0: not on the map */
void sm_markers (ph_i16 *cx, ph_i16 *cy, ph_i16 *shx, ph_i16 *shy,
        ph_i16 *apx, ph_i16 *apy);

#endif /* STARMAP64_H */
