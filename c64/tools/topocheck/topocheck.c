/*
 *  topocheck.c - the map oracle: every world of a new game's galaxy
 *  that is landed on (no gas giant, no special world) mapped by the
 *  port (game/topo64.c) and by UQM (topouqm.c), compared cell by cell.
 *  They are the same but where UQM's DeltaTopography leaves a cell at
 *  the limit and the port's sum is clamped at the end (topo64.h): such
 *  cells are high or deep, so a differing cell must be one UQM has at
 *  |value| >= TOPO_NEAR, and by TOPO_OFF at most.
 *  The worlds are the port's (game/sysgen64.c, the same as UQM's by
 *  make syscheck).  Prints the worlds, the differing ones, a CRC of all
 *  maps (tools/topocheck/expect.txt, for the C64's check).
 *
 *  -v: each world's type, seed and CRC.
 *  -h: instead, each world type's histogram of elevation + base (0..255,
 *  as UQM's RenderTopography colours it) over its worlds, a line each
 *  (tools/mklander.py fits the C64's colours to it).
 *  -2: instead, the half map (topo64.h topo_half: ORBIT's turning planet)
 *  of every world, gas giants too, against the map's even rows' even
 *  cells (both without the dither: the faults and the craters must be
 *  the same, ValidateMap's chain may differ); the work each needs in the
 *  C64's layout (game/orbtopo64.c); a CRC of all half maps (with the
 *  dither, tools/topocheck/expect2.txt: ORBIT's check).
 *
 *  Host only.
 */

#include <stdio.h>
#include <string.h>

#include "game/gstate64.h"
#include "game/sysgen64.h"
#include "game/topo64.h"
#include "data/stars64.h"
#include "evside.h"

void uqm_topo (signed char *map, unsigned int seed, unsigned char type);

#define TOPO_NEAR 96
#define TOPO_OFF  32

static const unsigned char new_game[] = { OP_NEW, OP_END };
static void no_day (const unsigned char *r) { (void) r; }

static ph_s8 map_port[TOPO_SIZE], map_uqm[TOPO_SIZE];
static unsigned char work[TOPO_WORK];
static unsigned worlds, differ, cells, types[NUMBER_OF_PLANET_TYPES], verbose;
static unsigned hist_mode, half_mode;
static ph_s8 half_map[TOPO_HW * TOPO_HH];
static unsigned h_worlds, h_differ, h_cells, h_gas;
static unsigned long h_need_most;
static ph_u16 h_all = 0xFFFF;
static unsigned long hist[NUMBER_OF_PLANET_TYPES][256];
static int max_diff, min_abs = 128;
static ph_u16 all = 0xFFFF, spans_most;

static void
take_row (ph_u8 y, const ph_s8 *cells)
{
    memcpy (map_port + (unsigned) y * MAP_WIDTH, cells, MAP_WIDTH);
}

static void
take_half (ph_u8 y, const ph_s8 *cells)
{
    memcpy (half_map + (unsigned) y * TOPO_HW, cells, TOPO_HW);
}

static ph_u16
crc_of (const ph_s8 *map, unsigned size)
{
    ph_u16 crc = 0xFFFF;
    unsigned i, b;

    for (i = 0; i < size; ++i)
    {
        crc ^= (ph_u16) ((ph_u8) map[i] << 8);
        for (b = 0; b < 8; ++b)
            crc = (ph_u16) (crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1);
    }
    return crc;
}

#define map_crc(map) crc_of ((map), TOPO_SIZE)

/* -2: world w's half map against its map's even cells */
static void
check_half (sys_desc *w, unsigned k, unsigned p, int m)
{
    ph_u8 t = (ph_u8) (w->data_index & ~PLANET_SHIELDED);
    unsigned x, y, n = 0;
    unsigned long need;
    ph_u16 crc;

    if (t >= NUMBER_OF_PLANET_TYPES)
        return;
    topo_dither_on = 1;
    if (topo_half (w->rand_seed, t, work, work + TOPO_WORK_A, take_half))
    {
        printf ("star %u planet %u moon %d: the craters' spans do not fit\n",
                k, p, m);
        ++h_differ;
        return;
    }
    crc = crc_of (half_map, sizeof half_map);
    h_all = (ph_u16) (h_all ^ crc);
    h_all = (ph_u16) ((h_all << 3) | (h_all >> 13));
    ++h_worlds;
    if (verbose)
        printf ("star %u planet %u moon %d type %u seed %08lx crc %04x\n",
                k, p, m, t, (unsigned long) w->rand_seed, crc);
    if (PLANALGO (plan_frame[t].type) == GAS_GIANT_ALGO)
    {
        ++h_gas;
        return;
    }
    /* the C64's work: the faults' chunks of 256 (10 pages), the craters
     * (6 bytes each), their spans */
    need = (plan_topo[t][0] + 255) / 256 * 2560uL + plan_topo[t][2] * 6uL
            + topo_spans_used;
    if (need > h_need_most)
        h_need_most = need;
    topo_dither_on = 0;
    topo_half (w->rand_seed, t, work, work + TOPO_WORK_A, take_half);
    topo_generate (w->rand_seed, t, work, work + TOPO_WORK_A, take_row);
    topo_dither_on = 1;
    for (y = 0; y < TOPO_HH; ++y)
        for (x = 0; x < TOPO_HW; ++x)
            if (half_map[y * TOPO_HW + x]
                    != map_port[(2 * y) * MAP_WIDTH + 2 * x])
                ++n;
    if (n)
    {
        ++h_differ;
        h_cells += n;
        printf ("star %u planet %u moon %d type %u: %u half cells differ\n",
                k, p, m, t, n);
    }
}

static void
check (sys_desc *w, unsigned k, unsigned p, int m)
{
    ph_u8 t = (ph_u8) (w->data_index & ~PLANET_SHIELDED);
    unsigned i, n = 0, first = 0;
    ph_u16 crc;

    if (w->data_index >= NUMBER_OF_PLANET_TYPES
            && !(w->data_index & PLANET_SHIELDED))
        return;
    if (t >= NUMBER_OF_PLANET_TYPES
            || PLANALGO (plan_frame[t].type) == GAS_GIANT_ALGO)
        return;
    if (topo_generate (w->rand_seed, t, work, work + TOPO_WORK_A, take_row))
    {
        printf ("star %u planet %u moon %d: the craters' spans do not fit\n",
                k, p, m);
        ++differ;
        min_abs = 0;
        return;
    }
    if (topo_spans_used > spans_most)
        spans_most = topo_spans_used;
    uqm_topo (map_uqm, (unsigned int) w->rand_seed, t);
    for (i = 0; i < TOPO_SIZE; ++i)
        if (map_port[i] != map_uqm[i])
        {
            int d = map_port[i] - map_uqm[i], a = map_uqm[i];

            if (!n++)
                first = i;
            d = d < 0 ? -d : d;
            a = a < 0 ? -a : a;
            if (d > max_diff)
                max_diff = d;
            if (a < min_abs)
                min_abs = a;
        }
    cells += n;
    crc = map_crc (map_port);
    for (i = 0; i < TOPO_SIZE; ++i)
    {
        int d = map_port[i] + (int) plan_topo[t][3];

        ++hist[t][d < 0 ? 0 : d > 255 ? 255 : d];
    }
    all = (ph_u16) (all ^ crc);
    all = (ph_u16) ((all << 3) | (all >> 13));
    ++worlds;
    ++types[t];
    if (verbose)
        printf ("star %u planet %u moon %d type %u seed %08lx crc %04x\n",
                k, p, m, t, (unsigned long) w->rand_seed, crc);
    if (n)
    {
        ++differ;
        printf ("star %u planet %u moon %d type %u: %u cells differ, the "
                "first at %u,%u (port %d, UQM %d)\n", k, p, m, t, n,
                first % MAP_WIDTH, first / MAP_WIDTH, map_port[first],
                map_uqm[first]);
    }
}

int
main (int argc, char **argv)
{
    unsigned k, i, j, n;

    verbose = argc > 1 && !strcmp (argv[1], "-v");
    hist_mode = argc > 1 && !strcmp (argv[1], "-h");
    half_mode = argc > 1 && !strcmp (argv[1], "-2");
    if (argc > 2 && !strcmp (argv[2], "-v"))
        verbose = 1;
    ev_run (new_game, no_day);
    for (k = 0; k < NUM_STARS; ++k)
    {
        g_uqm.star_index = star_table[k].index;
        sys_load ((ph_u16) k);
        for (i = 0; i < g_sys.sun.NumPlanets; ++i)
        {
            sys_desc *p = &g_sys.planet[i];

            if (half_mode)
                check_half (p, k, i, -1);
            else
                check (p, k, i, -1);
            sys_moons (p);
            for (j = 0; j < p->NumPlanets; ++j)
                if (half_mode)
                    check_half (&g_sys.moon[j], k, i, (int) j);
                else
                    check (&g_sys.moon[j], k, i, (int) j);
        }
    }
    if (half_mode)
    {
        printf ("topocheck -2: %u worlds (%u gas giants), %u differ (%u "
                "cells); the work %lu bytes at most; crc %04x\n", h_worlds,
                h_gas, h_differ, h_cells, h_need_most, h_all);
        return 0;
    }
    for (n = i = 0; i < NUMBER_OF_PLANET_TYPES; ++i)
        n += types[i] != 0;
    if (hist_mode)
    {
        for (i = 0; i < NUMBER_OF_PLANET_TYPES; ++i)
        {
            if (!types[i])
                continue;
            printf ("H %u %u", i, types[i]);
            for (j = 0; j < 256; ++j)
                printf (" %lu", hist[i][j]);
            printf ("\n");
        }
        return 0;
    }
    printf ("topocheck: %u worlds of %u types, %u differ (%u cells, by "
            "%d at most, UQM's |value| >= %d), crc %04x; the craters' spans: "
            "%u bytes at most\n", worlds, n, differ, cells, max_diff,
            differ ? min_abs : 0, all, spans_most);
    return differ && (min_abs < TOPO_NEAR || max_diff > TOPO_OFF);
}
