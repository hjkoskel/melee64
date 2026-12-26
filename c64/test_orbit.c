/*
 *  test_orbit.c - the orbits on the host (game/orbit64.c, game/orbr64.c):
 *  runs the check (game/ortest64.c) on a new game and prints each mark
 *  (the orbit's checksum, the screen's hash), which the C64 build must
 *  match (make vice-orbit).  -p DIR: each report as DIR/NN.ppm.  Then
 *  the turning planets of the first worlds of each type (OR_PLANETS)
 *  through the overlays' C and the model of their code
 *  (tools/orbcheck/orbmodel.c): each the sprites' CRC after the first
 *  picture ("orbit"), its records ("star"), after ORB_TURNS ("bm").
 *
 *  usage: test_orbit [-p DIR]
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/ortest64.h"
#include "game/res64.h"
#include "game/orbr64.h"
#include "game/bitmap64.h"
#include "game/sysgen64.h"
#include "data/plan64.h"
#include "data/sphere64.h"
#define LANDER64_TERRAIN
#include "data/lander64.h"
#include "tools/orbcheck/orbmodel.h"

#define OR_PLANETS 10               /* (main_orbit.c's) */
#define AT(a) (orb_mem + (a))

static const char *ppm_dir;
static unsigned long all;

/* the C64 palette (Pepto), as test_starmap.c */
static const unsigned char pal[16][3] =
{
    { 0x00, 0x00, 0x00 }, { 0xFF, 0xFF, 0xFF }, { 0x68, 0x37, 0x2B },
    { 0x70, 0xA4, 0xB2 }, { 0x6F, 0x3D, 0x86 }, { 0x58, 0x8D, 0x43 },
    { 0x35, 0x28, 0x79 }, { 0xB8, 0xC7, 0x6F }, { 0x6F, 0x4F, 0x25 },
    { 0x43, 0x39, 0x00 }, { 0x9A, 0x67, 0x59 }, { 0x44, 0x44, 0x44 },
    { 0x6C, 0x6C, 0x6C }, { 0x9A, 0xD2, 0x84 }, { 0x6C, 0x5E, 0xB5 },
    { 0x95, 0x95, 0x95 }
};

static void
write_ppm (unsigned n)
{
    char path[512];
    FILE *f;
    int x, y;

    sprintf (path, "%s/%02u.ppm", ppm_dir, n);
    f = fopen (path, "wb");
    if (!f)
    {
        perror (path);
        exit (1);
    }
    fprintf (f, "P6\n320 200\n255\n");
    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
        {
            unsigned c = BM_SCREEN[(y >> 3) * 40 + (x >> 3)];
            unsigned b = BM_BITMAP[(y >> 3) * 320 + (x & ~7) + (y & 7)];
            fwrite (pal[(b & (0x80 >> (x & 7))) ? c >> 4 : c & 15], 1, 3, f);
        }
    fclose (f);
}

static unsigned shot;

/* the planets (main_orbit.c rchk_reported: the same) */
static orb_sph chk_sp[OR_PLANETS];
static unsigned chk_n;
static ph_u8 chk_types[NUMBER_OF_PLANET_TYPES];

/* main_orbit.c planet_params */
static ph_u8
planet_params (sys_desc *world)
{
    const sys_desc *p = worldIsMoon (world) ? world->prev : world;
    ph_i16 temp = g_sys.info.SurfaceTemperature;
    ph_u8 t = (ph_u8) (world->data_index & ~PLANET_SHIELDED);

    if (t >= NUMBER_OF_PLANET_TYPES)
        return 0;
    orb_sp.seed = world->rand_seed;
    orb_sp.type = world->data_index;
    orb_sp.band = (ph_u8) (temp > HOT_THRESHOLD ? 2
            : temp > COLD_THRESHOLD ? 1 : 0);
    orb_sp.sun_x = p->x;
    orb_sp.sun_y = p->y;
    orb_sp.tilt = (ph_u8) g_sys.info.AxialTilt;
    memcpy (orb_sp.terr, lnd_terrain[t][orb_sp.band], 5);
    memcpy (orb_sp.topo, plan_topo[t], sizeof orb_sp.topo);
    return 1;
}

static ph_u16
reported (sys_desc *world)
{
    ph_u16 h;
    ph_u8 s;

    if (chk_n < OR_PLANETS && planet_params (world)
            && !chk_types[orb_sp.type & ~PLANET_SHIELDED])
    {
        chk_types[orb_sp.type & ~PLANET_SHIELDED] = 1;
        chk_sp[chk_n++] = orb_sp;
    }

    orbr_init ((ph_u8) (planetIndex (world) + 1));
    orbr_count (world);
    orbr_report (world);
    orbr_menu (ORBR_MINERAL);
    h = bm_hash ();
    for (s = 0; s < NUM_SCAN_TYPES; ++s)
    {
        orbr_scan (world, s, 0);
        h = (ph_u16) ((h << 1 | h >> 15) ^ bm_hash ());
        if (ppm_dir)                /* each world's scans: 100 + n * 3 + s */
            write_ppm (100 + shot * 3 + s);
    }
    ++shot;
    return h;
}

static void
marked (ph_u8 n, ph_u16 star, ph_u16 sum)
{
    ph_u16 h = bm_hash ();

    printf ("%2u star %3u index %2u orbit %04x bm %04x\n", n, star,
            g_uqm.star.index, sum, h);
    all = (all * 31 + sum + h * 3u) & 0xFFFFu;
    if (ppm_dir)
        write_ppm (n);
}

res_state g_res;                   /* (the C64's resident state) */

int
main (int argc, char **argv)
{
    unsigned i, k;
    ph_u16 c, h;

    if (argc == 3 && !strcmp (argv[1], "-p"))
        ppm_dir = argv[2];
    else if (argc != 1)
    {
        fprintf (stderr, "usage: test_orbit [-p DIR]\n");
        return 2;
    }
    uqm_new_game ();
    bm_init ();
    or_selftest (marked, reported);
    for (i = 0; i < chk_n; ++i)
    {
        orb_sp = chk_sp[i];
        memset (orb_mem, 0x55, 0x10000L);
        orb_topo_main ();
        orb_sph_main ();
        c = orb_crc (AT (ORB_SPR), 768, 0xFFFF);
        for (k = 0; k < ORB_TURNS * 5; ++k)
            orb_model_tick ();
        h = orb_crc (AT (ORB_SPR), 768, 0xFFFF);
        h = orb_crc (AT (0xC3F8u), 6, h);
        printf ("%2u star %3u index %2u orbit %04x bm %04x\n", 54 + i,
                AT (ORB_RENDT)[SPH_SY - 1], orb_sp.type, c, h);
        all = (all * 31 + c + h * 3u) & 0xFFFFu;
    }
    printf ("all %04lx\n", all);
    return 0;
}
