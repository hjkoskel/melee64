/*
 *  orbcheck.c - ORBIT's turning planet on the host (game/orbsph64.h):
 *  each world of the game (topocheck's walk) through the overlays' C
 *  (game/orbtopo64.c, game/orbsph64.c) and the model of the turn's code
 *  (orbmodel.c): the sprites' CRC after the first picture and
 *  after TURNS columns, all worlds' together (the C64's check: the same).
 *
 *  orbcheck            the CRC; the records most, the map's rows
 *  orbcheck -p OUT     a picture (PPM) of the first world of each type,
 *                      its sprites as the VIC shows them
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/gstate64.h"
#include "game/sysgen64.h"
#include "data/stars64.h"
#include "evside.h"
#include "game/orbsph64.h"
#include "data/sphere64.h"
#include "data/plan64.h"
#define LANDER64_TERRAIN
#include "data/lander64.h"

#include "tools/orbcheck/orbmodel.h"

#define AT(a) (orb_mem + (a))

static const unsigned char new_game[] = { OP_NEW, OP_END };
static void no_day (const unsigned char *r) { (void) r; }

/* the VIC's palette (VICE's pepto-pal) */
static const unsigned char pal[16][3] =
{
    { 0, 0, 0 }, { 255, 255, 255 }, { 104, 55, 43 }, { 112, 164, 178 },
    { 111, 61, 134 }, { 88, 141, 67 }, { 53, 40, 121 }, { 184, 199, 111 },
    { 111, 79, 37 }, { 67, 57, 0 }, { 154, 103, 89 }, { 68, 68, 68 },
    { 108, 108, 108 }, { 154, 210, 132 }, { 108, 94, 181 },
    { 149, 149, 149 }
};

#define PW 72                       /* a picture: the sprites' pixels */
#define PH 84
#define PCOLS 8
#define PSCALE 2
static unsigned char *img;
static unsigned img_w, img_h, shots;

/* the shown sprites as the VIC shows them, at picture k */
static void
shoot (unsigned k)
{
    unsigned sx = (k % PCOLS) * (PW + 4), sy = (k / PCOLS) * (PH + 4);
    unsigned x, y, s, bits, c, i, j;
    const ph_u8 *spr;
    const ph_u8 *rgb;

    for (y = 0; y < PH; ++y)
        for (x = 0; x < PW; ++x)
        {
            s = (y / 42) * 3 + x / 24;
            spr = AT (0xC000u + AT (0xC3F8u)[s] * 64u);
            bits = spr[((y % 42) / 2) * 3 + (x % 24) / 8];
            bits = (bits >> (6 - ((x % 8) / 2) * 2)) & 3;
            c = bits == 0 ? 0 : orb_sp.col[bits - 1];
            rgb = pal[c];
            for (j = 0; j < PSCALE; ++j)
                for (i = 0; i < PSCALE; ++i)
                    memcpy (img + (((sy + y) * PSCALE + j) * img_w
                            + (sx + x) * PSCALE + i) * 3, rgb, 3);
        }
}

static unsigned worlds, recs_most, seen[NUMBER_OF_PLANET_TYPES], pic_mode;
static ph_u16 all = 0xFFFF;

static void
world (sys_desc *w, const sys_desc *planet)
{
    ph_u8 t = (ph_u8) (w->data_index & ~PLANET_SHIELDED), k;
    unsigned n;
    ph_i16 temp;
    sys_info si;

    if (t >= NUMBER_OF_PLANET_TYPES)
        return;
    memset (&si, 0, sizeof si);
    DoPlanetaryAnalysis (&si, w);
    temp = si.SurfaceTemperature;
    orb_sp.seed = w->rand_seed;
    orb_sp.type = w->data_index;
    orb_sp.band = (ph_u8) (temp > HOT_THRESHOLD ? 2
            : temp > COLD_THRESHOLD ? 1 : 0);
    orb_sp.sun_x = planet->x;
    orb_sp.sun_y = planet->y;
    orb_sp.tilt = (ph_u8) si.AxialTilt;
    memcpy (orb_sp.terr, lnd_terrain[t][orb_sp.band], 5);
    memcpy (orb_sp.topo, plan_topo[t], sizeof orb_sp.topo);
    memset (orb_mem, 0x55, 0x10000L);
    orb_topo_main ();
    orb_sph_main ();
    ++worlds;
    n = AT (ORB_RENDT)[SPH_SY - 1];
    if (n > recs_most)
        recs_most = n;
    all = orb_crc (AT (ORB_SPR), 768, all);
    for (k = 0; k < ORB_TURNS * 5; ++k)
        orb_model_tick ();
    all = orb_crc (AT (ORB_SPR), 768, all);
    all = orb_crc (AT (0xC3F8u), 6, all);
    if (pic_mode && !seen[t]++)
        shoot (shots++);
}

int
main (int argc, char **argv)
{
    unsigned k, i, j;
    FILE *f;

    pic_mode = argc > 2 && !strcmp (argv[1], "-p");
    if (pic_mode)
    {
        img_w = PCOLS * (PW + 4) * PSCALE;
        img_h = 8 * (PH + 4) * PSCALE;
        img = calloc (img_w * img_h, 3);
    }
    ev_run (new_game, no_day);
    for (k = 0; k < NUM_STARS; ++k)
    {
        g_uqm.star_index = star_table[k].index;
        sys_load ((ph_u16) k);
        for (i = 0; i < g_sys.sun.NumPlanets; ++i)
        {
            sys_desc *p = &g_sys.planet[i];

            world (p, p);
            sys_moons (p);
            for (j = 0; j < p->NumPlanets; ++j)
                world (&g_sys.moon[j], p);
        }
    }
    if (pic_mode)
    {
        f = fopen (argv[2], "wb");
        fprintf (f, "P6\n%u %u\n255\n", img_w, img_h);
        fwrite (img, 3, img_w * img_h, f);
        fclose (f);
    }
    printf ("orbcheck: %u worlds, %u records at most; crc %04x\n", worlds,
            recs_most, all);
    return 0;
}
