/*
 *  test_fuzz.c - random battles that check the battle state after every
 *  step (melee64port.md section 6).
 *
 *  Each battle has random fleets (all 25 races), and each side is either
 *  the computer player (a random rating) or a random "player" who holds
 *  random buttons for a random while.  After every step:
 *
 *    - every element: a known type, owner 0..2, inside the world, angle
 *      0..63;
 *    - each ship in play: its element is a ship of its side, d points to
 *      the battle's own copy of its row, crew and energy within that row,
 *      facing 0..15;
 *    - the fleets: next <= count <= 14, the planet stays the planet, at
 *      most 6 lines, frame counts up by one, a winner never changes;
 *
 *  Every third battle is a campaign's (game64.c): the flagship (a random
 *  build of modules, drives, jets and crew: races/flagship.c) at the end
 *  of one side's fleet, random crews as the ships enter, at times an
 *  endless fleet, and the ships at times run away (b64_flee);
 *
 *  and every battle runs twice: the same checksum at every step (no
 *  hidden state outside g_battle, which the C64 comparison would miss
 *  only when the benchmark fleets don't reach the code).
 *
 *  usage: test_fuzz [battles [steps [first seed]]]   (default 300 1200 1)
 *  A battle depends on its seed only: "test_fuzz 1 3000 <seed>" replays a
 *  failure alone.
 *  Build with the sanitizers (make sanitize) to catch memory errors and
 *  undefined behaviour in the same battles.
 *
 *  Strict C89.
 */

#include "game/physics64.h"
#include "game/battle64.h"
#include "game/ships64.h"
#include "game/ai64.h"
#include "game/race64.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the races' draw hooks draw nowhere here (as in test_physics.c) */
ph_i16 race_ldx, race_ldy;
void race_plot (ph_u8 x, ph_i16 y, const ph_u8 *m, ph_u8 n, ph_u8 c)
{ (void) x; (void) y; (void) m; (void) n; (void) c; }
const b64_line *race_line_from (const b64_element *e, ph_u8 c)
{ (void) e; (void) c; return NULL; }
void rk_line (const b64_line *l) { (void) l; }
/* the Sa-Matra's background (races/samatra.c): nowhere either */
ph_u8 g_dyn_n, g_bgchar[32 * 25], g_bgcol[32 * 25];
void (*r64_bg_hook) (void);
void disp_poke (unsigned short addr, unsigned char val)
{ (void) addr; (void) val; }

/* the test's own random numbers (never the battle's) */
static unsigned long g_r;
static unsigned rnd (unsigned n)
{
    g_r = g_r * 1103515245UL + 12345UL;
    return (unsigned) ((g_r >> 16) & 0x7FFF) % n;
}

typedef struct
{
    ph_u16 seed;
    ph_u8 f[2][B64_MAX_FLEET], n[2];
    int cpu[2];                 /* -1: random input, else the rating */
    /* a campaign's battle: the crews as the ships enter (0: full), the
     * endless fleets, the flagship's build */
    int camp;
    ph_u8 crew[2][B64_MAX_FLEET], inf[2];
    b64_sis sis;
} setup;

static int g_bad;
static const setup *g_s;
static unsigned g_run, g_step;

static void fail (const char *what, int a, int b)
{
    int s;
    if (g_bad++ >= 20)
        return;
    printf ("FAIL seed %u step %u (run %u): %s (%d, %d)  fleets:",
            (unsigned) g_s->seed, g_step, g_run, what, a, b);
    for (s = 0; s < 2; ++s)
    {
        int i;
        printf (" [");
        for (i = 0; i < g_s->n[s]; ++i)
            printf ("%s%s", i ? " " : "", b64_ship_get (g_s->f[s][i])->name);
        printf ("%s]", g_s->cpu[s] < 0 ? " random" : " cpu");
    }
    printf ("\n");
}

#define EXPECT(c, what, a, b) do { if (!(c)) fail (what, (int) (a), (int) (b)); } while (0)

static void check (const b64_battle *b, ph_u8 winner_before, ph_u16 frame_before)
{
    int i, s;
    EXPECT (b->frame == (ph_u16) (frame_before + 1), "frame counts up", b->frame, frame_before);
    EXPECT (b->winner == 0xFF || b->winner <= 2, "winner value", b->winner, 0);
    EXPECT (winner_before == 0xFF || b->winner == winner_before,
            "winner changed", winner_before, b->winner);
    EXPECT (b->num_lines <= B64_MAX_LINES, "lines", b->num_lines, B64_MAX_LINES);
    EXPECT (b->planet < B64_MAX_ELEMENTS && b->el[b->planet].type == EL_PLANET,
            "planet element", b->planet, b->el[b->planet].type);
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        const b64_element *e = &b->el[i];
        if (e->type == EL_FREE)
            continue;
        EXPECT (e->type <= EL_BLAST, "element type", i, e->type);
        EXPECT (e->side <= 2, "element side", i, e->side);
        EXPECT (e->x >= 0 && e->x < B64_WORLD_W, "element x in the world", i, e->x);
        EXPECT (e->y >= 0 && e->y < B64_WORLD_H, "element y in the world", i, e->y);
        EXPECT (e->angle < 64, "element angle", e->type * 1000 + e->flags, e->angle);
    }
    for (s = 0; s < 2; ++s)
    {
        const b64_ship *sh = &b->ship[s];
        EXPECT (sh->fleet_count <= B64_MAX_FLEET, "fleet count", s, sh->fleet_count);
        EXPECT (sh->fleet_next <= sh->fleet_count, "fleet next", s, sh->fleet_next);
        if (!sh->active)
            continue;
        EXPECT (sh->d == &b->sd[s], "ship desc is the battle's copy", s, 0);
        EXPECT (sh->type < B64_NUM_TYPES, "ship type", s, sh->type);
        EXPECT (sh->elem < B64_MAX_ELEMENTS, "ship element", s, sh->elem);
        if (sh->elem < B64_MAX_ELEMENTS)
        {
            const b64_element *e = &b->el[sh->elem];
            EXPECT (e->type == EL_SHIP, "ship element type", s, e->type);
            EXPECT (e->side == s, "ship element side", s, e->side);
        }
        EXPECT (sh->crew <= b->sd[s].max_crew, "crew <= max", sh->crew, b->sd[s].max_crew);
        EXPECT (sh->energy <= b->sd[s].max_energy, "energy <= max", sh->energy,
                b->sd[s].max_energy);
        EXPECT (sh->facing < 16, "facing", s, sh->facing);
    }
}

/* the state before each step of the first run, to name what differs in
 * the second: the first differing byte's place in b64_battle */
static b64_battle *g_snap;
static unsigned g_snap_n;
static ph_u8 (*g_in)[2];

static void where (const b64_battle *a, const b64_battle *b)
{
    const unsigned char *p = (const unsigned char *) a;
    const unsigned char *q = (const unsigned char *) b;
    size_t i, el = sizeof a->el, sh = (size_t) ((const char *) &a->ship - (const char *) a);
    for (i = 0; i < sizeof *a; ++i)
        if (p[i] != q[i])
            break;
    if (i == sizeof *a)
        return;
    if (i < el)
        printf ("    first difference: el[%u] byte %u (type %u), %u -> %u\n",
                (unsigned) (i / sizeof a->el[0]), (unsigned) (i % sizeof a->el[0]),
                a->el[i / sizeof a->el[0]].type, p[i], q[i]);
    else if (i >= sh && i < sh + sizeof a->ship)
        printf ("    first difference: ship[%u] byte %u, %u -> %u\n",
                (unsigned) ((i - sh) / sizeof a->ship[0]),
                (unsigned) ((i - sh) % sizeof a->ship[0]), p[i], q[i]);
    else
        printf ("    first difference: b64_battle byte %u, %u -> %u\n",
                (unsigned) i, p[i], q[i]);
}

/* one battle; ck: the checksum of each step (filled on the first run,
 * compared on the second).  Returns the steps run. */
static unsigned battle (const setup *st, unsigned steps, ph_u16 *ck, int second)
{
    b64_battle *b = &g_battle;
    unsigned long r0 = g_r;
    ph_u8 hold[2] = { 0, 0 }, held[2] = { 0, 0 };
    unsigned i;
    if (st->camp)
    {
        int s;
        g_sis = st->sis;
        b64_setup (b, st->seed);
        for (s = 0; s < 2; ++s)
        {
            b64_fleet (b, (ph_u8) s, st->f[s], st->n[s]);
            memcpy (b64_fleet_crew[s], st->crew[s], B64_MAX_FLEET);
            b->ship[s].infinite = st->inf[s];
        }
        b64_begin (b);
    }
    else
        b64_init (b, st->seed, st->f[0], st->n[0], st->f[1], st->n[1]);
    g_r = st->seed * 2654435761UL;      /* the same random input twice */
    for (i = 0; i < steps; ++i)
    {
        ph_u8 in[2], wb = b->winner;
        ph_u16 fb = b->frame;
        int s;
        for (s = 0; s < 2; ++s)
        {
            if (st->cpu[s] >= 0)
                in[s] = b64_ai_input (b, s, (b64_ai_rating) st->cpu[s]);
            else
            {
                if (hold[s] == 0)
                {
                    held[s] = (ph_u8) rnd (32);     /* any of the 5 buttons */
                    hold[s] = (ph_u8) (1 + rnd (20));
                }
                --hold[s];
                in[s] = held[s];
            }
        }
        g_step = i;
        if (st->camp && rnd (500) == 0)
            b64_flee ((ph_u8) rnd (2));
        if (second && i < g_snap_n
                && memcmp (&g_snap[i], b, sizeof *b) != 0)
        {
            fail ("not repeatable: the state before the step differs", 0, 0);
            where (&g_snap[i], b);
            break;
        }
        if (second && i < g_snap_n
                && (g_in[i][0] != in[0] || g_in[i][1] != in[1]))
        {
            fail ("not repeatable: the input differs (side 0, side 1 xor)",
                    g_in[i][0] ^ in[0], g_in[i][1] ^ in[1]);
            break;
        }
        if (!second && i < g_snap_n)
        {
            g_snap[i] = *b;
            g_in[i][0] = in[0];
            g_in[i][1] = in[1];
        }
        b64_step (b, in);
        check (b, wb, fb);
        if (!second)
            ck[i] = b64_checksum (b);
        else if (ck[i] != b64_checksum (b))
        {
            fail ("not repeatable: checksum differs", ck[i], b64_checksum (b));
            break;
        }
        if (b->winner != 0xFF)
            break;
    }
    g_r = r0;
    return i;
}

int main (int argc, char **argv)
{
    unsigned battles = argc > 1 ? (unsigned) atoi (argv[1]) : 300;
    unsigned steps = argc > 2 ? (unsigned) atoi (argv[2]) : 1200;
    unsigned first = argc > 3 ? (unsigned) atoi (argv[3]) : 1;
    unsigned k, total = 0, won = 0;
    unsigned seen[B64_NUM_TYPES], flagships = 0;
    ph_u16 *ck = (ph_u16 *) malloc (steps * sizeof (ph_u16));
    g_snap_n = steps < 4000 ? steps : 4000;
    g_snap = (b64_battle *) malloc (g_snap_n * sizeof (b64_battle));
    g_in = (ph_u8 (*)[2]) malloc (g_snap_n * 2);
    if (ck == NULL || g_snap == NULL || g_in == NULL)
        return 2;
    memset (seen, 0, sizeof seen);
    for (k = 0; k < battles; ++k)
    {
        setup st;
        int s, i;
        unsigned n1, n2;
        g_r = (first + k) * 7919UL + 17;
        st.seed = (ph_u16) (first + k);
        for (s = 0; s < 2; ++s)
        {
            st.n[s] = (ph_u8) (1 + rnd (3));
            for (i = 0; i < st.n[s]; ++i)
            {
                /* the first ships cycle through all races, so a few
                 * hundred battles meet every race several times */
                st.f[s][i] = (ph_u8) (i == 0 ? ((first + k) * (s ? 7 : 1) + s * 3) % B64_NUM_SHIPS
                                      : rnd (B64_NUM_SHIPS));
                ++seen[st.f[s][i]];
            }
            st.cpu[s] = rnd (3) == 0 ? -1 : (int) rnd (3);
        }
        st.camp = (first + k) % 3 == 0;
        memset (st.crew, 0, sizeof st.crew);
        st.inf[0] = st.inf[1] = 0;
        if (st.camp)
        {
            /* the modules a flagship may carry (sis.h) */
            static const ph_u8 mods[11] = { 20, 3, 3, 4, 5, 7, 8, 9, 10,
                                            11, 12 };
            int fs = (int) rnd (2);
            for (s = 0; s < 2; ++s)
            {
                st.n[s] = (ph_u8) (st.n[s] + rnd (B64_MAX_FLEET - 3));
                for (i = 0; i < st.n[s]; ++i)
                {
                    if (i >= 3)
                        st.f[s][i] = (ph_u8) rnd (B64_NUM_SHIPS);
                    st.crew[s][i] = (ph_u8) (rnd (2) ? 0 : 1
                            + rnd (b64_ship_get (st.f[s][i])->max_crew));
                }
            }
            st.f[fs][st.n[fs] - 1] = B64_FLAGSHIP;
            st.crew[fs][st.n[fs] - 1] = 0;
            st.inf[!fs] = rnd (4) == 0;
            for (i = 0; i < 11; ++i)
                st.sis.drive[i] = (ph_u8) (rnd (2) ? 1 : 20);
            for (i = 0; i < 8; ++i)
                st.sis.jet[i] = (ph_u8) (rnd (2) ? 2 : 21);
            for (i = 0; i < 16; ++i)
                st.sis.module[i] = rnd (3) == 0 ? 13 : mods[rnd (11)];
            {
                unsigned pods = 0;
                for (i = 0; i < 16; ++i)
                    pods += st.sis.module[i] == 3;
                st.sis.crew = (ph_u16) (1 + rnd (pods * 50 + 1));
            }
            st.sis.reserve = 0;
            ++flagships;
            for (s = 0; s < 2; ++s)
                for (i = 0; i < st.n[s]; ++i)
                    ++seen[st.f[s][i]];
        }
        g_s = &st;
        g_run = 1;
        n1 = battle (&st, steps, ck, 0);
        g_run = 2;
        n2 = battle (&st, steps, ck, 1);
        if (n1 != n2)
            fail ("not repeatable: length differs", (int) n1, (int) n2);
        total += n1;
        if (g_battle.winner != 0xFF)
            ++won;
    }
    for (k = 0; k < B64_NUM_TYPES; ++k)
        if (seen[k] == 0)
            printf ("note: %s never fought\n", b64_ship_get ((ph_u8) k)->name);
    printf ("test_fuzz: %u battles (%u decided, %u with the flagship), "
            "%lu steps x 2: %s\n", battles, won, flagships,
            (unsigned long) total,
            g_bad ? "FAILED" : "all invariants held");
    free (ck);
    free (g_snap);
    free (g_in);
    return g_bad != 0;
}
