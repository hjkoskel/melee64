/*
 *  orbtopo64.c - ORBIT's overlay orbtopo (orbsph64.h; orbsph.cfg at
 *  ORB_OVL_AT, its entry first: game/orbovl_c64.s): the turning
 *  planet's half map (game/topo64.c topo_half, its rows' work in
 *  game/topo_c64.s), each half row the sphere shows (data/sphere64.h
 *  sph_hrow, each once) in levels at ORB_PACKED (the lander's:
 *  lnd_terrain's cuts on the cell + the world's base elevation; a gas
 *  giant's on its band), 2 bits a cell, the darkest level 0, the first
 *  cell highest; the colours, the darkest first (a shielded world's
 *  red).  The screen blank, the I/O out while it works (its work and the
 *  planet data under it: ORBIT no longer wants them).
 *
 *  The host's check (tools/orbcheck) runs it too, without the C64's
 *  places.
 *
 *  Strict C89.
 */

#include <string.h>

#ifdef __CC65__
#define SPHERE64_HROW               /* (the host: orbsph64.c's) */
#endif
#include "orbsph64.h"
#include "topo64.h"
#include "sysgen64.h"
#include "text64.h"
#include "data/sphere64.h"

#ifdef __CC65__
#pragma static-locals (on)
void tfb_init (void);               /* (its own: rand_c64.s RAND_TAB) */
#define WORK_A ((void *) 0xC000u)
#define WORK_B ((void *) ORB_ACC)
#define PACKED ((ph_u8 *) ORB_PACKED)
#else
static ph_u8 work[TOPO_WORK];
#define WORK_A ((void *) work)
#define WORK_B ((void *) (work + TOPO_WORK_A))
extern ph_u8 orb_mem[];            /* (game/orbsph64.c's 64 K) */
#define PACKED (orb_mem + ORB_PACKED)
orb_sph orb_sp;
#endif

/* a cell's level, the next row's place (orbtopo_c64.s's too) */
ph_u8 orb_level[256], *orb_out;
#define level orb_level
#define out orb_out
#ifdef __CC65__
void __fastcall__ orb_pack (const ph_s8 *cells);
#endif

/* each colour's brightness (its luminance's order) */
static const ph_u8 lum[16] =
{
    0, 15, 4, 10, 6, 8, 2, 13, 6, 2, 8, 4, 7, 13, 7, 10
};

/* half row y: kept if the sphere shows it */
static void
take (ph_u8 y, const ph_s8 *cells)
{
    ph_u8 j;
#ifndef __CC65__
    ph_u8 x, b, k, *p;
#endif

    for (j = 0; j < SPH_SY && sph_hrow[j] != y; ++j)
        ;
    if (j == SPH_SY)
        return;
#ifdef __CC65__
    orb_pack (cells);
#else
    p = out;
    for (x = 0, b = 0, k = 0; x < TOPO_HW; ++x)
    {
        b = (ph_u8) (b << 2 | level[(ph_u8) cells[x]]);
        if (++k == 4)
        {
            *p++ = b;
            k = 0;
        }
    }
    *p = (ph_u8) (b << 6);          /* (the last cell: 121 = 4 x 30 + 1) */
    out += ORB_HROW;
#endif
}

void
orb_topo_main (void)
{
    orb_sph *s = &orb_sp;
    ph_u8 t = (ph_u8) (s->type & ~PLANET_SHIELDED);
    const ph_u8 *c = s->terr;
    ph_i16 v, base;
    ph_u16 i;
    ph_u8 up = lum[c[2]] <= lum[c[4]], l, gas;

    for (i = 0; i < 3; ++i)
    {
        /* (black: the space around it) */
        l = c[2 + (up ? i : 2 - i)];
        s->col[i] = (ph_u8) (l ? l : C_DGREY);
    }
    if (s->type & PLANET_SHIELDED)
    {
        /* (UQM tints the shielded world red) */
        s->col[0] = C_BROWN;
        s->col[1] = C_RED;
        s->col[2] = C_LTRED;
    }
#ifdef __CC65__
    /* (its screen's RAM, work: off, or the loading message's bank 0,
     * main_orbit.c planet_build) */
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x34;
    tfb_init ();
#endif
    /* the levels: the lander's (game/lnddraw64.c ld_begin), the darkest
     * 0; a gas giant's cell is its band (0 .. 255) */
    gas = (ph_u8) (s->topo[4] == GAS_GIANT_ALGO);
    base = gas ? 0 : (ph_i16) s->topo[3];
    for (i = 0; i < 256; ++i)
    {
        v = gas ? (ph_i16) i : (ph_i16) ((ph_s8) (ph_u8) i + base);
        if (v < 0)
            v = 0;
        else if (v > 255)
            v = 255;
        l = (ph_u8) (v < c[0] ? 0 : v < c[1] ? 1 : 2);
        level[i] = (ph_u8) (up ? l : 2 - l);
    }
    out = PACKED;
#ifdef __CC65__
    topo_t = s->topo;
    topo_row = orb_row;
    /* the rows up to the last half row the sphere shows (sph_hrow, in
     * order: tools/mksphere.py): a map row's work changes no row before
     * it (the row's cells go to take alone; ValidateMap and the dither's
     * random numbers run forward), and the seed is put back after */
    topo_h = (ph_u8) (sph_hrow[SPH_SY - 1] * 2 + 1);
#endif
    s->ok = (ph_u8) !topo_half (s->seed, t, WORK_A, WORK_B, take);
#ifdef __CC65__
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
#endif
}
