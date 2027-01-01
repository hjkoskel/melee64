/*
 *  topo64.h - a world's elevation map (planets/plangen.c
 *  GeneratePlanetSurface's generating part, gentopo.c DeltaTopography),
 *  made a row at a time: the random numbers drawn in UQM's order (from
 *  the world's rand_seed; the game's seed is kept), the cells handed
 *  over row by row (0 .. MAP_HEIGHT - 1), so the map (18,150 bytes) is
 *  never held whole: the lander turns each row into its characters.
 *
 *  - DeltaTopography: the faults' lines are walked down the rows all
 *    together, a row's +delta band and -delta rest summed in a
 *    difference array (500 faults x 75 rows of small steps instead of
 *    500 x 18,150 cell updates).  UQM leaves a cell alone when a step
 *    would take it past -128..127; summed, a cell is clamped at the end
 *    instead.  The two differ only where a cell met the limit on the
 *    way (high or deep ground): tools/topocheck compares them on every
 *    world of the galaxy.
 *  - MakeCrater: each crater's walk (an ellipse's, here a circle) is
 *    made once, its spans kept by distance from its centre row, and
 *    added to each row it covers.  The adds wrap, as UQM's.
 *  - DitherMap, ValidateMap: UQM's, row by row.
 *
 *  Not the gas giants (MakeGasGiant): they are not landed on (the half
 *  map below has their bands).
 *
 *  Strict C89.
 */

#ifndef TOPO64_H
#define TOPO64_H

#include "physics64.h"
#include "data/plan64.h"

#define TOPO_SIZE ((unsigned) MAP_WIDTH * MAP_HEIGHT)

/* the work areas' sizes: A the faults (12 + 1 bytes each), B the
 * difference array, the craters (6 bytes each), their spans (each radius
 * once: 336 bytes at most, make topo-check), a row.  The C64's (the
 * LANDER program's overlay, game/topo_c64.s): A the faults' chunks of
 * 256 (10 pages each); the sums' low bytes a page, their high bytes the
 * next (ACC_LO: work B's start, page aligned) */
#define TOPO_MAX_FAULTS  500
#define TOPO_MAX_CRATERS 200
#define TOPO_SPANS       512
#ifdef __CC65__
#define TOPO_WORK_A ((TOPO_MAX_FAULTS + 255) / 256 * 2560u)
#define TOPO_ACC    512u
#else
#define TOPO_WORK_A (TOPO_MAX_FAULTS * 13u)
#define TOPO_ACC    ((MAP_WIDTH + 1) * 2u)
#endif
#define TOPO_WORK_B (TOPO_ACC + TOPO_MAX_CRATERS * 6u + TOPO_SPANS + MAP_WIDTH)
#define TOPO_WORK (TOPO_WORK_A + TOPO_WORK_B)

/* row (y, cells): a row of the map, MAP_WIDTH cells */
typedef void (*topo_row_fn) (ph_u8 y, const ph_s8 *cells);

/* the map of world type type (data_index without PLANET_SHIELDED, not
 * a gas giant) from seed, its rows to row in order; work_a, work_b:
 * TOPO_WORK_A and TOPO_WORK_B bytes (apart: the C64 has them where
 * there is room before the lander's sprites come).  0, or 1 if the
 * craters' spans did not fit (tools/topocheck: the galaxy's most) */
ph_u8 topo_generate (ph_u32 seed, ph_u8 type, void *work_a, void *work_b,
        topo_row_fn row);

/* world type type's base_elevation (RenderTopography's colours are of
 * a cell + it) */
ph_i16 topo_base (ph_u8 type);

/* the C64 (the LANDER program): the overlay lndtopo (lndovl.cfg), its
 * entry at TOPO_OVL topo_generate (topo_base: the program's own, which
 * has plan_topo) */
#define TOPO_OVL 0xE000u

/* the spans' bytes the last map used */
extern ph_u16 topo_spans_used;

/* --- the half map (ORBIT's turning planet, game/orbsph64.h) --------- */

/* not the LANDER program's overlay: the half map; ORBIT's overlay
 * (game/orbtopo64.c) has the half map alone */
#ifndef PRG_LANDER
#define TOPO_HALF
#endif
#ifdef PRG_ORBIT
#define TOPO_HALF_ONLY
/* (ORBIT's overlay: the world type's plan_topo row and the row's RAM,
 * its caller's) */
extern const ph_u16 *topo_t;
extern ph_s8 *topo_row;
/* (... and the map's rows it makes: up to the last half row the caller
 * keeps; nothing after that row changes the rows before) */
extern ph_u8 topo_h;
#endif

#define TOPO_HW (MAP_WIDTH / 2)             /* 121 cells a row        */
#define TOPO_HH ((MAP_HEIGHT + 1) / 2)      /* 38 rows                */

/* the half map of world type type (a gas giant too) from seed: the map's
 * even rows' even cells, its rows (0 .. TOPO_HH - 1, TOPO_HW cells) to
 * row in order.  The faults and the craters exactly topo_generate's; the
 * dither its own random numbers (a TFB_Random for 4 of its cells), so a
 * cratered world's cells are the map's +-4 at most there; ValidateMap
 * on its rows (the cell before a row's first: the last half row's last,
 * which differs from the map only where a step went past 128).  A gas
 * giant: MakeGasGiant's bands from its random numbers (their edges'
 * faults, the storms and the dither left out); a cell is the band's
 * value (0 .. 255, as a ph_s8).  0, or 1 as topo_generate */
ph_u8 topo_half (ph_u32 seed, ph_u8 type, void *work_a, void *work_b,
        topo_row_fn row);

#ifndef __CC65__
/* the host's checks (tools/topocheck -2): 0 leaves the dither out of
 * both maps */
extern ph_u8 topo_dither_on;
#endif

#endif
