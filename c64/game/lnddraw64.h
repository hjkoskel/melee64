/*
 *  lnddraw64.h - the surface as the LANDER program shows it
 *  (C64FULLUQMPORT.md §7.8, game/lnddraw64.c): the world's map in
 *  multicolour characters, each 2 x 2 of the map's cells (a cell is 4 x 4
 *  pixels: UQM's 4x magnified view), the ground in three levels of
 *  elevation (the background and the two shared colours: data/lander64.h
 *  lnd_terrain, fitted to UQM's colour tables).  The characters:
 *
 *    0 .. 80     the ground: the four cells' levels, 27 TL + 9 TR + 3 BL
 *                + BR
 *    81 .. 119   a lava spot's 13 frames on ground of each level
 *                (LD_LAVA + frame * 3 + level), its "11" pixels the
 *                colour RAM's (red)
 *    120 .. 191  the deposits and the energy nodes: the ground they are
 *                on with their dot, the colour RAM's (ld_ncol)
 *    192 .. 255  the panel's font (the C64's own: screen codes 0..63)
 *
 *  The map (LD_ROWS x LD_COLS characters) is made a row of cells at a
 *  time as game/topo64.c hands them over (ld_row), so the elevations
 *  are never held whole.  Portable: the host's checks build the same.
 *
 *  Strict C89.
 */

#ifndef LNDDRAW64_H
#define LNDDRAW64_H

#include "lander64.h"

#define LD_COLS ((MAP_WIDTH + 1) >> 1)      /* 121 */
#define LD_ROWS ((MAP_HEIGHT + 1) >> 1)     /* 38 */
#define LD_LAVA   81
#define LD_NODE   120
#define LD_NODE_N 72
#define LD_FONT   192

/* the C64's playfield: the screen's rows 0 .. LD_VIEW_ROWS - 1 (40
 * columns, 38 shown), the panel's LD_PANEL_ROW and the one under it;
 * each buffer's colour RAM cells not LD_CL_DEF (game/lnd_c64.s), at
 * most LD_CL_N */
#define LD_VIEW_ROWS 21
#define LD_PANEL_ROW 21
#define LD_CL_N   64
#define LD_CL_DEF 8

/* the map (the C64: game/main_lander.c places it) */
#ifdef LD_MAP_AT
#define ld_map ((ph_u8 *) (LD_MAP_AT))
#else
extern ph_u8 ld_map[LD_ROWS * LD_COLS];
#endif

/* the levels' colours ($D021, $D022, $D023), the node characters'
 * (0..7: the colour RAM's, the multicolour bit added) */
extern ph_u8 ld_col[3];
extern ph_u8 ld_ncol[LD_NODE_N];
/* each node's character (0: none, a creature's or not drawn) */
extern ph_u8 ld_node_ch[LND_MAX_NODES];
/* the node characters in use (LD_NODE ..), from the top down the
 * special finds' symbols' (LD_NODE + ld_sym ..: 2 x 2 each, their top
 * left's the node's, then top right, bottom left, bottom right) */
extern ph_u8 ld_n_ch, ld_sym;
/* ld_sym_xy: a symbol's top left character's map column, row */
extern ph_u8 ld_fx, ld_fy;
void ld_sym_xy (const lnd_node *n);

/* lnd_w's world: the levels' thresholds and colours (its type, its
 * temperature: UQM's cold, normal or hot table); base: its type's
 * base_elevation (topo64.h topo_base) */
void ld_begin (ph_i16 base);
/* the topo64.h row function: cells y of the map */
void ld_row (ph_u8 y, const ph_s8 *cells);
/* the ground's and the lava's characters (0 .. LD_NODE - 1) into set
 * (8 bytes each) */
void ld_chars (ph_u8 *set);
/* the nodes not taken (lnd_w, lnd.node_gone): their characters into set
 * and the map; after ld_chars and the map */
void ld_nodes (ph_u8 *set);
/* node k was taken: 1 if its character left the map (no other node not
 * taken has it) */
ph_u8 ld_take (ph_u8 k);
/* the ground's level (0..2) at a point (lander units) */
ph_u8 ld_level (ph_i16 x, ph_i16 y);

/* the elements' categories' colours (the deposits; the finds' symbols
 * take one too) */
extern const ph_u8 ld_cat_col[8];

#endif
