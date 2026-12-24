/*
 *  test_lander.c - the lander's rules (game/lander64.c) on the host: a
 *  landing on the first ordinary world of each type that is landed on
 *  (a new game's galaxy, the port's generator), played by
 *  game/lndauto64.c, the invariants checked each step:
 *    - the crew 0..12, the hold within its room, the bio within 50;
 *    - the elements within the pool, on the map (y), none twice;
 *    - a node taken only once, its cargo counted once;
 *    - after lnd_finish: the crew back (or the lander lost), the
 *      cargo in the bays.
 *  Prints each landing's line (the steps, the crew, the cargo, the
 *  disasters seen, the checksum).
 *
 *  -w star planet moon (moon -1: the planet): that world only, -v each
 *  step's checksum (tools/vicelander.py compares them with the C64's).
 *  -i: the worlds' types, temperatures and nodes only.
 *  -o FILE: the (last) world's hand-over for the C64's check
 *  (main_lander.c LND_RCHK: a PRG to LND_HO_AT, cc65's layout, the
 *  game's seed and CrewEnlisted after it).
 *  -p FILE: the (last) world's surface as the C64 shows it
 *  (game/lnddraw64.c's map and characters), a PPM, 1 pixel per lander
 *  unit; and each landing's line ends with the map's sum.
 *
 *  Strict C89.
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/gstate64.h"
#include "game/sysgen64.h"
#include "game/side64.h"
#include "game/lander64.h"
#include "game/lndauto64.h"
#include "game/lnddraw64.h"
#include "game/topo64.h"
#include "data/stars64.h"
#include "evside.h"

static const unsigned char new_game[] = { OP_NEW, OP_END };
static void no_day (const unsigned char *r) { (void) r; }

static uqm_game saved;
static unsigned fails, verbose;

static void
FAIL (const char *fmt, ...)
{
    va_list ap;

    va_start (ap, fmt);
    printf ("  FAIL: ");
    vprintf (fmt, ap);
    printf ("\n");
    va_end (ap);
    ++fails;
}
static const char *preview, *ho_file;

/* the hand-over in cc65's layout (no padding, little-endian) */
static void
put (FILE *f, unsigned long v, unsigned n)
{
    while (n--)
    {
        fputc ((int) (v & 0xFF), f);
        v >>= 8;
    }
}

static void
write_ho (unsigned star, unsigned planet, int moon)
{
    FILE *f = fopen (ho_file, "wb");
    unsigned i;
    const lnd_node *n;

    if (!f)
        return;
    put (f, LND_HO_AT, 2);
    put (f, LND_HO_MAGIC0, 1);
    put (f, LND_HO_MAGIC1, 1);
    put (f, star + 1, 2);
    put (f, planet + 1, 1);
    put (f, (unsigned) (moon + 2), 1);
    for (i = 0; i < NUM_SCAN_TYPES; ++i)
        put (f, 0, 4);
    put (f, lnd_w.type, 1);
    put (f, lnd_w.seed, 4);
    put (f, lnd_w.tectonics, 1);
    put (f, lnd_w.weather, 1);
    put (f, (unsigned) lnd_w.temperature & 0xFFFF, 2);
    put (f, (unsigned) lnd_w.land_x, 2);
    put (f, (unsigned) lnd_w.land_y, 2);
    put (f, lnd_w.free_space, 2);
    put (f, lnd_w.n_nodes, 1);
    for (i = 0, n = lnd_w.node; i < LND_MAX_NODES; ++i, ++n)
    {
        put (f, n->scan_n, 1);
        put (f, n->x, 1);
        put (f, n->y, 1);
        put (f, n->type, 1);
        put (f, n->size, 1);
        put (f, n->amount, 1);
    }
    put (f, g_uqm.seed, 4);
    put (f, g_uqm.crew_enlisted, 2);
    fclose (f);
}

/* the C64's colours (the VICE palette, as tools/png2c64.py's) */
static const unsigned char pal[16][3] =
{
    { 0, 0, 0 }, { 255, 255, 255 }, { 136, 57, 50 }, { 103, 182, 189 },
    { 139, 63, 150 }, { 85, 160, 73 }, { 64, 49, 141 }, { 191, 206, 114 },
    { 139, 84, 41 }, { 87, 66, 0 }, { 184, 105, 98 }, { 80, 80, 80 },
    { 120, 120, 120 }, { 148, 224, 137 }, { 120, 105, 196 },
    { 159, 159, 159 }
};

static ph_u8 work[TOPO_WORK];
static ph_u8 set[2048];

/* the surface (ld_map and the characters) of lnd_w: its map's sum */
static unsigned
surface (void)
{
    unsigned sum = 0, i;

    ld_begin (topo_base (lnd_w.type));
    if (topo_generate (lnd_w.seed, lnd_w.type, work, work + TOPO_WORK_A,
            ld_row))
        FAIL ("the craters' spans");
    memset (set, 0, sizeof set);
    ld_chars (set);
    ld_nodes (set);
    for (i = 0; i < LD_ROWS * LD_COLS; ++i)
        sum = (sum * 31 + ld_map[i]) & 0xFFFF;
    return sum;
}

static void
write_preview (void)
{
    FILE *f = fopen (preview, "wb");
    unsigned x, y, r, c, ch, b, v, k;
    const unsigned char *rgb;

    if (!f)
        return;
    fprintf (f, "P6\n%d %d\n255\n", LD_COLS * 8, LD_ROWS * 8);
    for (y = 0; y < LD_ROWS * 8u; ++y)
        for (x = 0; x < LD_COLS * 8u; ++x)
        {
            r = y >> 3;
            c = x >> 3;
            ch = ld_map[r * LD_COLS + c];
            b = set[ch * 8 + (y & 7)];
            v = (b >> (6 - ((x & 7) >> 1) * 2)) & 3;
            k = v < 3 ? ld_col[v] : ch >= LD_NODE ? ld_ncol[ch - LD_NODE]
                    : 2;
            rgb = pal[k & 15];
            fwrite (rgb, 1, 3, f);
        }
    fclose (f);
}


/* the hand-over, as ORBIT makes it (main_orbit.c) */
static void
handover (sys_desc *w)
{
    ph_u8 k;
    lnd_node *n;

    memset (&lnd_w, 0, sizeof lnd_w);
    lnd_w.type = (ph_u8) (w->data_index & ~PLANET_SHIELDED);
    lnd_w.seed = w->rand_seed;
    lnd_w.tectonics = (ph_u8) g_sys.info.Tectonics;
    lnd_w.weather = (ph_u8) g_sys.info.Weather;
    lnd_w.temperature = g_sys.info.SurfaceTemperature;
    lnd_w.land_x = LND_W / 2;
    lnd_w.land_y = LND_H / 2;
    lnd_w.free_space = 500;
    lnd_w.n_nodes = side_n;
    for (k = 0, n = lnd_w.node; k < side_n; ++k, ++n)
    {
        n->scan_n = side_scan[k];
        n->x = side_x[k];
        n->y = side_y[k];
        n->type = side_type[k];
        n->size = side_size[k];
        n->amount = side_amt[k];
    }
}

static void
check (void)
{
    ph_u8 i, n = 0, seen[LND_MAX_OBJ];
    const lnd_obj *o;
    unsigned sum = 0;

    if (lnd.crew > 12)
        FAIL ("crew %u", lnd.crew);
    if (lnd.element_level > lnd.max_element_level)
        FAIL ("hold %u of %u", lnd.element_level, lnd.max_element_level);
    if (lnd.bio_level > MAX_SCROUNGED)
        FAIL ("bio %u", lnd.bio_level);
    for (i = 0; i < 8; ++i)
        sum += lnd.element_amounts[i];
    if (sum != lnd.element_level)
        FAIL ("the amounts %u, the level %u", sum, lnd.element_level);
    if (lnd.x < 0 || lnd.x >= LND_W || lnd.y < 0 || lnd.y >= LND_H)
        FAIL ("the lander at %d,%d", lnd.x, lnd.y);
    memset (seen, 0, sizeof seen);
    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = &lnd_obj_pool[i];
        if (seen[i]++)
        {
            FAIL ("element %u twice", i);
            break;
        }
        if (++n > LND_MAX_OBJ)
            break;
        if (o->x < 0 || o->x >= LND_W)
            FAIL ("element %u kind %u at x %d", i, o->kind, o->x);
        if (o->kind != LK_SHOT && (o->y < 0 || o->y >= LND_H))
            FAIL ("element %u kind %u at y %d", i, o->kind, o->y);
    }
}

static unsigned
count_kind (ph_u8 kind)
{
    unsigned n = 0;
    ph_u8 i;

    for (i = lnd_head; i != LND_NONE; i = lnd_obj_pool[i].next)
        n += lnd_obj_pool[i].kind == kind;
    return n;
}

/* a landing on w: its line */
static void
land (sys_desc *w, unsigned k, unsigned p, int m)
{
    unsigned steps = 0, quakes = 0, lava = 0, light = 0, most = 0, nobj;
    unsigned crew0, landers0, mass0, bio0, taken = 0, i, went;
    ph_u8 j;

    handover (w);
    if (ho_file)
        write_ho (k, p, m);
    lnd_start ();
    if (preview)
        printf ("  the surface's map: %04x, %u node characters\n",
                surface (), ld_n_ch);
    crew0 = g_uqm.crew_enlisted + lnd.crew;
    went = lnd.crew;
    landers0 = g_uqm.landers;
    mass0 = g_uqm.element_mass;
    bio0 = g_uqm.bio_mass;
    lnd_auto_init (35 * 60);
    while (lnd_step (lnd_auto_input ()))
    {
        ++steps;
        check ();
        quakes += (lnd.events & LE_QUAKE) != 0;
        nobj = 0;
        for (j = lnd_head; j != LND_NONE; j = lnd_obj_pool[j].next)
            ++nobj;
        if (nobj > most)
            most = nobj;
        lava += count_kind (LK_LAVA) != 0;
        light += count_kind (LK_LIGHTNING) != 0;
        if (verbose)
            printf ("  %u %04x\n", steps, lnd_checksum ());
        if (steps > 35 * 120)
        {
            FAIL ("no end");
            break;
        }
    }
    for (i = 0; i < lnd_w.n_nodes; ++i)
        taken += lnd.node_gone[i];
    printf ("star %3u planet %u moon %2d type %2u T%4d tec %u wea %u: "
            "%4u steps, crew %2u, minerals %2u, bio %2u, nodes %2u/%2u "
            "taken, most %2u elements, lava %u quake %u light %u, %04x\n",
            k, p, m, lnd_w.type, lnd_w.temperature, lnd_w.tectonics,
            lnd_w.weather, steps, lnd.crew, lnd.element_level,
            lnd.bio_level, taken, lnd_w.n_nodes, most, lava, quakes,
            light, lnd_checksum ());
    lnd_finish ();
    if (lnd.crew)
    {
        if (g_uqm.crew_enlisted != crew0 - (went - lnd.crew))
            FAIL ("crew %u back, %u went, %u came back",
                    g_uqm.crew_enlisted, went, lnd.crew);
        if (g_uqm.element_mass != mass0 + lnd.element_level)
            FAIL ("the bays %u", g_uqm.element_mass);
        if (g_uqm.bio_mass != bio0 + lnd.bio_level)
            FAIL ("the bio %u", g_uqm.bio_mass);
    }
    else if (g_uqm.landers + 1 != landers0)
        FAIL ("the lander not lost");
}

int
main (int argc, char **argv)
{
    unsigned k, i, j, done[NUMBER_OF_PLANET_TYPES], info = 0;
    int wk = -1, wp = -1, wm = -2;
    sys_desc *w;

    for (i = 1; i < (unsigned) argc; ++i)
        if (!strcmp (argv[i], "-v"))
            verbose = 1;
        else if (!strcmp (argv[i], "-i"))
            info = 1;
        else if (!strcmp (argv[i], "-p") && i + 1 < (unsigned) argc)
            preview = argv[++i];
        else if (!strcmp (argv[i], "-o") && i + 1 < (unsigned) argc)
            ho_file = argv[++i];
        else if (!strcmp (argv[i], "-w") && i + 3 < (unsigned) argc)
        {
            wk = atoi (argv[i + 1]);
            wp = atoi (argv[i + 2]);
            wm = atoi (argv[i + 3]);
            i += 3;
        }
    ev_run (new_game, no_day);
    memcpy (&saved, &g_uqm, sizeof saved);
    memset (done, 0, sizeof done);
    sys_side_hook = side_generate;
    for (k = 0; k < NUM_STARS; ++k)
    {
        if (wk >= 0 && (int) k != wk)
            continue;
        memcpy (&g_uqm, &saved, sizeof g_uqm);
        g_uqm.star_index = star_table[k].index;
        sys_load ((ph_u16) k);
        for (i = 0; i < g_sys.sun.NumPlanets; ++i)
        {
            for (j = 0; j <= g_sys.planet[i].NumPlanets; ++j)
            {
                int m = (int) j - 1;
                ph_u8 t;

                if (wk >= 0 && ((int) i != wp || m != wm))
                    continue;
                memcpy (&g_uqm, &saved, sizeof g_uqm);
                sys_load ((ph_u16) k);
                w = &g_sys.planet[i];
                if (m >= 0)
                {
                    sys_moons (w);
                    w = &g_sys.moon[m];
                }
                t = (ph_u8) (w->data_index & ~PLANET_SHIELDED);
                if (w->data_index >= NUMBER_OF_PLANET_TYPES
                        || (w->data_index & PLANET_SHIELDED)
                        || PLANALGO (plan_frame[t].type) == GAS_GIANT_ALGO
                        || (wk < 0 && done[t]))
                    continue;
                memset (g_sys.retrieved, 0, sizeof g_sys.retrieved);
                sys_enter_orbit (w);
                if (g_sys.comm != SYS_NO_COMM || !g_sys.orbit)
                    continue;
                done[t] = 1;
                if (info)
                {
                    printf ("star %u planet %u moon %d type %u T %d: %u "
                            "nodes\n", k, i, m, t,
                            g_sys.info.SurfaceTemperature, side_n);
                    continue;
                }
                land (w, k, i, m);
            }
        }
    }
    for (i = j = 0; i < NUMBER_OF_PLANET_TYPES; ++i)
        j += done[i];
    if (preview)
        write_preview ();
    printf ("test_lander: %u world types landed on, %u failures\n", j,
            fails);
    return fails != 0;
}
