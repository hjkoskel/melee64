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
 *  --story: each special world's pickups (game/lndpick64.c), landed on
 *  in its story's state: the state they give, their reports, the
 *  take-off.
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
#include "data/lander64.h"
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
    put (f, lnd_w.planet, 1);
    put (f, lnd_w.moon, 1);
    put (f, lnd_w.disc, 1);
    put (f, lnd_w.disc_index, 1);
    put (f, lnd_w.disc_n, 1);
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
    put (f, g_uqm.star_index, 1);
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
handover (sys_desc *w, unsigned p, int m)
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
    lnd_w.planet = (ph_u8) p;
    lnd_w.moon = (ph_u8) (m < 0 ? MATCH_PLANET : m);
    lnd_w.disc = g_sys.info.disc;
    lnd_w.disc_index = g_sys.info.disc_index;
    lnd_w.disc_n = DISC_VISITS (g_sys.info.disc);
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

    handover (w, p, m);
    if (ho_file)
        write_ho (k, p, m);
    lnd_start ();
    memcpy (lnd.taken, g_sys.retrieved, sizeof lnd.taken);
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


/* --- the story's worlds (--story): each special world's pickups ------ */

#define GS(n) n, END_##n
#define NONE 0xFF
typedef struct story
{
    const char *what;
    ph_u8 star;                     /* *_DEFINED                       */
    ph_u8 planet;
    int moon;                       /* -1: the planet                  */
    ph_u8 kill;                     /* a race gone first (*_SHIP)      */
    ph_u16 pre, pre_end;            /* a state set first (0: none)     */
    ph_u8 pre_v;
    ph_u16 flag, flag_end;          /* the state it must give          */
    ph_u8 flag_v;
    ph_u8 reports;                  /* the reports it must queue       */
    ph_u8 off;                      /* 1: it must take off at once     */
} story;

static const story stories[] =
{
    { "Fwiffo on Pluto", SOL_DEFINED, 8, -1, NONE, 0, 0, 0,
      GS (FOUND_PLUTO_SPATHI), 1, 1, 1 },
    { "the Moon base", SOL_DEFINED, 2, 1, NONE, 0, 0, 0,
      GS (MOONBASE_ON_SHIP), 1, 1, 1 },
    { "the Androsynth ruins", ANDROSYNTH_DEFINED, 1, -1, NONE, 0, 0, 0,
      0, 0, 0, 3, 0 },
    { "the Burvixese ruins", BURVIXESE_DEFINED, 0, -1, NONE, 0, 0, 0,
      0, 0, 0, 1, 0 },
    { "the Burvixese caster", BURVIXESE_DEFINED, 0, 0, NONE, 0, 0, 0,
      GS (BURV_BROADCASTERS_ON_SHIP), 1, 1, 1 },
    { "the Rosy Sphere", DRUUGE_DEFINED, 0, -1, DRUUGE_SHIP, 0, 0, 0,
      GS (ROSY_SPHERE_ON_SHIP), 1, 1, 1 },
    { "the Clear Spindle", PKUNK_DEFINED, 0, -1, PKUNK_SHIP, 0, 0, 0,
      GS (CLEAR_SPINDLE_ON_SHIP), 1, 1, 1 },
    { "the Ultron", SUPOX_DEFINED, 0, -1, SUPOX_SHIP, 0, 0, 0,
      GS (ULTRON_CONDITION), 1, 1, 1 },
    { "the Portal Spawner key", URQUAN_WRECK_DEFINED, 6, -1, NONE, 0, 0, 0,
      GS (PORTAL_KEY_ON_SHIP), 1, 1, 1 },
    { "the Ilwrath ruins", ILWRATH_DEFINED, 0, -1, ILWRATH_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Pet's ruins", TALKING_PET_DEFINED, 0, -1, UMGAH_SHIP,
      GS (TALKING_PET), 1, 0, 0, 0, 1, 0 },
    { "the Yehat ruins", YEHAT_DEFINED, 0, -1, YEHAT_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Zoq-Fot ruins", ZOQFOT_DEFINED, 0, -1, ZOQFOTPIK_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Orz ruins", ORZ_DEFINED, 0, -1, NONE, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Thraddash ruins", THRADD_DEFINED, 0, -1, THRADDASH_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Utwig ruins", UTWIG_DEFINED, 0, -1, UTWIG_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the VUX ruins", VUX_DEFINED, 0, -1, VUX_SHIP, 0, 0, 0, 0, 0, 0, 1, 0 },
    { "the Sun Device", SUN_DEVICE_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (SUN_DEVICE_ON_SHIP), 1, 1, 1 },
    { "egg case 0", EGG_CASE0_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (EGG_CASE0_ON_SHIP), 1, 1, 1 },
    { "egg case 1", EGG_CASE1_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (EGG_CASE1_ON_SHIP), 1, 1, 1 },
    { "egg case 2", EGG_CASE2_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (EGG_CASE2_ON_SHIP), 1, 1, 1 },
    { "the Taalo shield", TAALO_PROTECTOR_DEFINED, 1, 2, NONE, 0, 0, 0,
      GS (TAALO_PROTECTOR_ON_SHIP), 1, 1, 1 },
    { "the Aqua Helix", AQUA_HELIX_DEFINED, 0, -1, THRADDASH_SHIP, 0, 0, 0,
      GS (AQUA_HELIX_ON_SHIP), 1, 1, 1 },
    { "the Utwig bomb", BOMB_DEFINED, 5, 1, UTWIG_SHIP, GS (BOMB_UNPROTECTED), 1,
      GS (UTWIG_BOMB_ON_SHIP), 1, 1, 1 },
    { "the vault, locked", SHIP_VAULT_DEFINED, 0, 0, NONE, 0, 0, 0,
      GS (KNOW_SYREEN_VAULT), 1, 1, 0 },
    { "the vault, opened", SHIP_VAULT_DEFINED, 0, 0, NONE,
      GS (SYREEN_SHUTTLE_ON_SHIP), 1, GS (SHIP_VAULT_UNLOCKED), 1, 1, 1 },
    { "the Shofixti maidens", MAIDENS_DEFINED, 0, -1, NONE, GS (ZEX_IS_DEAD), 1,
      GS (MAIDENS_ON_SHIP), 1, 1, 1 },
    { "the Umgah caster", SPATHI_DEFINED, 0, 0, NONE, GS (SPATHI_SHIELDED_SELVES), 1,
      GS (UMGAH_BROADCASTERS_ON_SHIP), 1, 1, 1 },
    { "the Evil Ones", SPATHI_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (SPATHI_CREATURES_EXAMINED), 1, 0, 0 },
    { "Zex's beauty", VUX_BEAST_DEFINED, 0, -1, NONE, 0, 0, 0,
      GS (VUX_BEAST_ON_SHIP), 1, 1, 1 },
};
#define N_STORIES (sizeof stories / sizeof stories[0])

static unsigned
star_of (ph_u8 index)
{
    unsigned k;

    for (k = 0; k < NUM_STARS; ++k)
        if (star_table[k].index == index)
            return k;
    return NUM_STARS;
}

/* a landing on each story world: its flag, its reports */
static void
story_run (void)
{
    unsigned i, k, steps, e, off, sh;
    ph_u8 r, c;
    const story *t;
    sys_desc *w;

    lnd_auto_energy = 1;
    for (i = 0; i < N_STORIES; ++i)
    {
        t = &stories[i];
        k = star_of (t->star);
        if (k == NUM_STARS)
        {
            FAIL ("%s: no star", t->what);
            continue;
        }
        memcpy (&g_uqm, &saved, sizeof g_uqm);
        g_uqm.star_index = t->star;
        if (t->pre)
            setGameState (t->pre, t->pre_end, t->pre_v);
        if (t->kill != NONE)
        {
            g_uqm.fleet[t->kill].actual_strength = 0;
            g_uqm.fleet[t->kill].allied_state = DEAD_GUY;
        }
        sys_load ((ph_u16) k);
        w = &g_sys.planet[t->planet];
        if (t->moon >= 0)
        {
            sys_moons (w);
            w = &g_sys.moon[t->moon];
        }
        memset (g_sys.retrieved, 0, sizeof g_sys.retrieved);
        sys_enter_orbit (w);
        if (g_sys.comm != SYS_NO_COMM)
        {
            /* (its conversation over, no battle: as ORBIT goes on) */
            r = g_sys.resume;
            c = g_sys.comm;
            sys_orbit_again (w);
            g_sys.resume = r;
            sys_comm_over (w);
            if (g_sys.comm != SYS_NO_COMM)
            {
                FAIL ("%s: conversations %u, %u", t->what, c, g_sys.comm);
                continue;
            }
        }
        for (e = 0, k = 0; k < side_n; ++k)
            e += (side_scan[k] >> 5) == ENERGY_SCAN;
        if (!g_sys.orbit)
        {
            FAIL ("%s: no orbit", t->what);
            continue;
        }
        /* (a race's shield: up while it lives, down in the story) */
        sh = (w->data_index & PLANET_SHIELDED) != 0;
        w->data_index &= (ph_u8) ~PLANET_SHIELDED;
        handover (w, t->planet, t->moon);
        lnd_w.free_space = 500;
        g_uqm.crew_enlisted = 50;
        SET_GAME_STATE (LANDER_SHIELDS, 0x0F);  /* (to reach them) */
        lnd_start ();
        lnd_auto_init (35 * 240);
        off = 0;
        for (steps = 0; lnd_step (lnd_auto_input ()); ++steps)
            if (lnd.phase == LP_PLAY && lnd.in_transit)
            {
                off = 1;
                break;
            }
        printf ("%-24s star %3u planet %u moon %2d: %2u energy, %4u steps, "
                "crew %2u, bio %2u, %u reports:", t->what,
                star_of (t->star), t->planet, t->moon, e, steps, lnd.crew,
                lnd.bio_level, lnd.rep_n);
        for (k = 0; k < lnd.rep_n; ++k)
            printf (" %u.%u", lnd.rep_disc[k], lnd.rep_index[k]);
        printf ("%s%s, symbol %u\n", off ? ", taken off" : "",
                sh ? " (its shield lifted)" : "", lnd_find_sym ());
        if (t->flag && getGameState (t->flag, t->flag_end) != t->flag_v)
            FAIL ("%s: the state %u", t->what,
                    getGameState (t->flag, t->flag_end));
        if (lnd.rep_n != t->reports)
            FAIL ("%s: %u reports", t->what, lnd.rep_n);
        if (t->off != off)
            FAIL ("%s: taken off %u", t->what, off);
    }
    lnd_auto_energy = 0;
}

/* the boxes' values in -64..63: game/lander64.c's byte box test */
static unsigned
box_range (const ph_s8 *b, unsigned n, const char *name)
{
    unsigned i, bad = 0;

    for (i = 0; i < n * 4; ++i)
        if (b[i] < -64 || b[i] > 63)
        {
            printf ("test_lander: %s[%u][%u] = %d: not in -64..63\n", name,
                    i / 4, i % 4, b[i]);
            ++bad;
        }
    return bad;
}

int
main (int argc, char **argv)
{
    unsigned k, i, j, done[NUMBER_OF_PLANET_TYPES], info = 0;
    int wk = -1, wp = -1, wm = -2, st = 0;
    sys_desc *w;

    if (box_range (&lnd_spr_box[0][0], LS_COUNT, "lnd_spr_box")
            + box_range (&lnd_life_box[0][0], LND_LIFE_TYPES, "lnd_life_box")
            + box_range (&lnd_lava_box[0][0], LND_LAVA_N, "lnd_lava_box"))
        return 1;

    for (i = 1; i < (unsigned) argc; ++i)
        if (!strcmp (argv[i], "-v"))
            verbose = 1;
        else if (!strcmp (argv[i], "-i"))
            info = 1;
        else if (!strcmp (argv[i], "--story"))
            st = 1;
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
    if (st)
    {
        story_run ();
        printf ("test_lander --story: %u worlds, %u failures\n",
                (unsigned) N_STORIES, fails);
        return fails != 0;
    }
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
                g_uqm.star_index = star_table[k].index;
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
