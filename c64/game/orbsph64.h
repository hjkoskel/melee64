/*
 *  orbsph64.h - ORBIT's turning planet (C64FULLUQMPORT.md §7.6): the
 *  world's half map (game/topo64.h topo_half: the map's even cells, the
 *  lander's world) in its three colours (data/lander64.h lnd_terrain,
 *  ordered by brightness), wrapped around a sphere of 35 x 33
 *  multicolour pixels (data/sphere64.h, tools/mksphere.py: UQM's
 *  CreateSphereTiltMap without the tilt) in 6 sprites, lit from its sun
 *  (GenerateSphereMask's light: four shades, 2 x 2 dithered), turned a
 *  column every 5 frames (a turn in 12 s: UQM's 242 columns, the half
 *  map's 121), the way UQM turns it (1 - 2 (AxialTilt & 1)).
 *
 *  Two overlays, loaded in turn at ORB_OVL_AT (the bitmap's RAM: ORBIT
 *  draws its screen anew after them), after ORBIT's start (its system's
 *  generators in $C400 and its data under the I/O are no longer wanted:
 *  their room is the planet's):
 *  - orbtopo (game/orbtopo64.c): the half map with the I/O out (its
 *    work: the faults and craters in $C000-$DA57, the sums at ORB_ACC,
 *    the row in ORBIT's LOWBSS, TFB_Random's table in $E000-$E2FF), the
 *    rows the sphere shows (sph_hrow's, each once) in 2-bit levels at
 *    ORB_PACKED, the colours;
 *  - orbsph (game/orbsph64.c): the turn's data (below), its code
 *    (game/orbrend_c64.s) under the I/O, the sprites' first picture and
 *    registers (not $D015: bm_init's after it).
 *
 *  The turn's RAM (the I/O out when it runs: the raster IRQ only counts
 *  frames, a half's 9,000 cycles start after it):
 *    $C400-$C6FF  the sprites, two pictures (blocks 16-21, 22-27);
 *    $C700-$CCFF  each sprite byte the planet shows (fully lit or partly:
 *                 ORB_NREC at most, by row): its 4 pixels' map columns
 *                 (from the turn's), its light (an AND mask: 11 lit, 10
 *                 and 01 shaded, 00 dark or outside), its offset in its
 *                 sprite row's 3 sprites, a page each;
 *    $CD00-       the map rows (ORB_ROW bytes: 2-bit colours, 1 .. 3,
 *                 the first columns again after the last), continued at
 *                 $D000;
 *    $CF80-$CFE2  each sphere row's last record + 1, its map row;
 *    ORB_REND     the code (orbrend_c64.s), up to $DFFF.
 *
 *  Strict C89.
 */

#ifndef ORBSPH64_H
#define ORBSPH64_H

#include "physics64.h"

#define ORB_OVL_AT  0xE300u         /* both overlays (orbsph.cfg)     */

#define ORB_SPR     0xC400u
#define ORB_BLOCK   16              /* the first sprite's block       */
#define ORB_P0      0xC700u         /* the records' fields            */
#define ORB_P1      0xC800u
#define ORB_P2      0xC900u
#define ORB_P3      0xCA00u
#define ORB_MSK     0xCB00u
#define ORB_DST     0xCC00u
#define ORB_NREC    256
#define ORB_MAP0    0xCD00u         /* the first map rows ...         */
#define ORB_MAP0_END 0xCF80u
#define ORB_MAP1    0xD000u         /* ... the others                 */
#define ORB_REND_END 0xE000u
#define ORB_REND_N  0x130u          /* (orbsph.cfg)                   */
#define ORB_REND    (ORB_REND_END - ORB_REND_N)
#define ORB_RENDT   0xCF80u         /* rend[SPH_SY], mlo, mhi         */
#define ORB_HW      121             /* topo64.h TOPO_HW               */
#define ORB_ROW     158             /* ORB_HW + SPH_SPAN - 1          */
#define ORB_HROW    31              /* a packed row's bytes (the
                                     * first cell highest)            */
#define ORB_ACC     0xDA58u         /* orbtopo's sums (topo64.c)      */
#define ORB_RTAB    0xE000u         /* ... TFB_Random's table          */
#define ORB_PACKED  0xDC40u         /* ... its rows (not in $E000-$E2FF:
                                     * the loader's, loading orbsph)  */
#define ORB_PACKED2 0xC000u         /* ... moved by orbsph            */
/* orbtopo's faults sorted (topo_c64.s hsort): in ORBIT's main RAM, 20
 * pages to $B0FF; below them, from ORB_TOPOHI, some of its variables
 * (orbovl.cfg TOPOHI, 512 bytes): above each ORBIT build's BSS (checked
 * by tools/omain.py), free while orbtopo runs */
#define ORB_TOPOHI  0x9B00u
#define ORB_FLT     0x9D00u

/* the planet's place: its sprites' top left (the VIC's coordinates;
 * the sphere x 90 .. 159, y 2 .. 67 of the screen) */
#define ORB_SPR_X   114
#define ORB_SPR_Y   44

/* the checks' turns (main_orbit.c OR_RCHK, tools/orbcheck): the sprites
 * after ORB_TURNS columns (5 ticks each) */
#define ORB_TURNS   37

typedef struct orb_sph
{
    /* the turn's (game/orbtick_c64.s) */
    ph_u8 shown;                    /* the sprites shown, the turn on */
    ph_u8 last;                     /* frame_count when it last ran   */
    /* ORBIT's (game/main_orbit.c) */
    ph_u32 seed;                    /* the world's rand_seed          */
    ph_u8 type;                     /* its data_index                 */
    ph_u8 band;                     /* its temperature (lnd_terrain's) */
    ph_i16 sun_x, sun_y;            /* where it is (a moon: its
                                     * planet): the sun the other way */
    ph_u8 tilt;                     /* AxialTilt's low byte           */
    ph_u8 terr[5];                  /* its lnd_terrain row            */
    ph_u16 topo[5];                 /* its plan_topo row              */
    /* orbtopo's */
    ph_u8 ok;                       /* the half map valid             */
    ph_u8 col[3];                   /* its colours, the darkest first */
} orb_sph;

extern orb_sph orb_sp;              /* (ORBIT's LOWBSS) */
extern ph_s8 orb_row[];             /* (... orbtopo's row: MAP_WIDTH) */

#ifdef __CC65__
/* the turn (orbtick_c64.s): each frame's first call goes on with it */
void orb_tick (void);
void orb_tick_now (void);          /* (the check: no frame waited) */
/* the overlays' entries; each file is packed (tools/toppack.py --stub:
 * the unpacker, game/topunp_c64.s, in it at ORB_UNP), orb_unpack once
 * it is in */
#define ORB_UNP 0xFE00u
#define orb_unpack() ((void (*) (void)) ORB_UNP) ()
#define orb_topo() ((void (*) (void)) ORB_OVL_AT) ()
#define orb_sph_init() ((void (*) (void)) ORB_OVL_AT) ()
#endif

#endif
