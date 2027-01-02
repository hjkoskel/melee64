/*
 *  test_camp.c - campaign battles (game/camp64.h) on the host: random
 *  escorts, flagship builds and enemy fleets, the CPU on both sides, the
 *  player's picks at random (camp_take) and at times running away; then
 *  the end's bookkeeping (campovl64.c, UQM UninitEncounter) against what
 *  the battle did:
 *
 *    - the escorts left: those with crew, in their order, each with its
 *      race and captain, its crew at most its ship's;
 *    - the flagship: destroyed (RB_LOST, CrewEnlisted ~0) or its crew
 *      back (the crew field + the reserve, less the captain), no more
 *      than it took into the battle; untouched if it never came out;
 *    - RB_WON only when the enemy has no ship left (all killed) and
 *      then the bounty, RACE_SHIP_COST >> 3 a ship; else no RU;
 *    - the fuel: 5 tanks less only when the flagship ran away;
 *    - every battle twice: the same results.
 *
 *  usage: test_camp [battles [steps]]   (default 400 3000)
 *
 *  Strict C89.
 */

#include "game/battle64.h"
#include "game/ships64.h"
#include "game/ai64.h"
#include "game/race64.h"
#include "game/gstate64.h"
#include "game/res64.h"
#include "game/camp64.h"
#include "game/text64.h"
#include "game/input64.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

res_state g_res;

/* the races' draw hooks draw nowhere here (as in test_fuzz.c) */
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
/* the end's screen (campovl64.c) */
void r64_text_mode (void) { }
void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color)
{ (void) cx; (void) cy; (void) s; (void) color; }
void r64_print_centered (ph_u8 cy, const char *s, ph_u8 color)
{ (void) cy; (void) s; (void) color; }
void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 w, ph_u8 color)
{ (void) cx; (void) cy; (void) n; (void) w; (void) color; }
unsigned char plat_sync (unsigned char frames) { return frames; }
/* the encounter screen (not shown here) */
void r64_clear (void) { }
unsigned char in_joy (unsigned char port) { (void) port; return 0; }
const char *const r64_short_names[B64_NUM_TYPES] = { "" };

static unsigned long g_r;
static unsigned rnd (unsigned n)
{
    g_r = g_r * 1103515245UL + 12345UL;
    return (unsigned) ((g_r >> 16) & 0x7FFF) % n;
}

/* the player's pick: one of the ships left at random */
void camp_pick (ph_u8 side)
{
    b64_ship *s = &g_battle.ship[0];
    if (side || (ph_u8) (s->fleet_count - s->fleet_next) < 2)
        return;
    camp_take ((ph_u8) (s->fleet_next
            + rnd ((unsigned) (s->fleet_count - s->fleet_next))));
}

static int g_bad;
static unsigned g_k;
#define EXPECT(c, what, a, b) do { if (!(c)) { ++g_bad; if (g_bad < 20) \
    printf ("FAIL battle %u: %s (%ld, %ld)\n", g_k, what, (long) (a), \
            (long) (b)); } } while (0)

static const ph_u8 g_type[23] =
{
    2, 10, 0, 15, 16, 4, 1, 18, 20, 22, 23, 3, 13, 11, 5, 6, 17, 21, 7,
    24, 19, 12, 3
};
static const ph_u8 g_cost[23] =
{
    16, 30, 11, 23, 20, 5, 18, 16, 10, 22, 12, 23, 36, 17, 10, 21, 44, 7,
    30, 6, 13, 30, 23
};

typedef struct
{
    uqm_game g;
    res_battle c;
    int result;
    ph_u8 fled;                     /* the flagship ran away           */
    ph_u8 sis_in;                   /* it came out                     */
} outcome;

/* one battle from the game state and the set-up as they are */
static void battle (unsigned steps, outcome *o, unsigned long seed)
{
    b64_battle *b = &g_battle;
    ph_u8 in[2];
    unsigned i;
    int result = 3;

    g_r = seed;
    camp_ovl.setup (b, (ph_u16) seed);
    b64_begin (b);
    o->fled = o->sis_in = 0;
    for (i = 0; i < steps; ++i)
    {
        in[0] = b64_ai_input (b, 0, AI_AWESOME);
        in[1] = b64_ai_input (b, 1, AI_AWESOME);
        if (g_camp_run && rnd (400) == 0)
            b64_flee (0);
        if (b->ship[0].active && b->ship[0].type == B64_FLAGSHIP)
        {
            o->sis_in = 1;
            if (b->ship[0].flee == 1 && !b->ship[0].boom)
                o->fled = 1;
        }
        b64_step (b, in);
        if (b->winner != 0xFF)
        {
            result = b->winner;
            break;
        }
    }
    o->result = result;
    camp_ovl.end (result);
    o->g = g_uqm;
    o->c = g_res.u.camp;
}

/* --- the last battle (races/samatra.c) ------------------------------- */

#define SAM_WX 2048                     /* the arena's middle, world */
#define SAM_WY 1600

/* the Sa-Matra's parts of a kind (samatra.c K_*) in play */
static unsigned parts (ph_u8 kind, b64_element **first)
{
    unsigned i, n = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        b64_element *e = &g_battle.el[i];
        if (e->type == EL_WEAPON && e->side == 1 && (e->flags & EF_RACE)
                && e->aux == kind)
        {
            if (n++ == 0 && first != NULL)
                *first = e;
        }
    }
    return n;
}

static void last_setup (unsigned long seed, ph_u8 escorts, int bomb)
{
    unsigned i;
    g_r = seed;
    memset (&g_uqm, 0, sizeof g_uqm);
    g_uqm.activity = IN_LAST_BATTLE;
    g_uqm.n_escorts = escorts;
    for (i = 0; i < escorts; ++i)
    {
        ph_u8 r = (ph_u8) rnd (23);
        esc_set ((ph_u8) i, r,
                (ph_u8) (1 + rnd (b64_ship_get (g_type[r])->max_crew)),
                (ph_u8) (5 + rnd (16)));
    }
    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        g_uqm.drive_slots[i] = FUSION_THRUSTER;
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        g_uqm.jet_slots[i] = TURNING_JETS;
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        g_uqm.module_slots[i] = (ph_u8) (i < 4 ? CREW_POD : 3 + rnd (10));
    g_uqm.crew_enlisted = 200;
    g_uqm.fuel = 10000;
    if (bomb)
        SET_GAME_STATE (CHMMR_BOMB_STATE, 3);
    memset (&g_res, 0, sizeof g_res);
    g_res.u.camp.n = 1;
    g_res.u.camp.race[0] = SAMATRA_SHIP;
    g_res.u.camp.flags = RBF_RUN;
    camp_ovl.setup (&g_battle, (ph_u16) seed);
    b64_begin (&g_battle);
}

/* the rules that always hold */
static void last_check (void)
{
    const b64_ship *s = &g_battle.ship[1];
    const b64_element *me = &g_battle.el[s->elem];
    unsigned i;
    EXPECT (s->active && s->type == B64_SAMATRA && !s->boom,
            "the Sa-Matra in play", s->active, s->type);
    EXPECT (s->crew == 1, "its crew", s->crew, 0);
    EXPECT (me->x == SAM_WX && me->y == SAM_WY, "it moved", me->x, me->y);
    EXPECT (g_battle.planet == s->elem, "the arena's middle",
            g_battle.planet, s->elem);
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
        EXPECT (g_battle.el[i].type != EL_PLANET
                && g_battle.el[i].type != EL_ASTEROID, "a planet/asteroid",
                i, g_battle.el[i].type);
    EXPECT (parts (4, NULL) <= 3, "comets", parts (4, NULL), 3);
    EXPECT (parts (5, NULL) <= 4, "sentinels", parts (5, NULL), 4);
    EXPECT (parts (1, NULL) <= 8 && parts (2, NULL) == 1
            && parts (3, NULL) == 2, "its parts", parts (1, NULL),
            parts (2, NULL));
}

/* steps with input in[0] for the player (0xFF: the computer), until it
 * is decided; the result */
static int last_run (unsigned steps, ph_u8 in0)
{
    ph_u8 in[2];
    unsigned i;
    for (i = 0; i < steps; ++i)
    {
        in[0] = in0 == 0xFF ? b64_ai_input (&g_battle, 0, AI_AWESOME) : in0;
        in[1] = b64_ai_input (&g_battle, 1, AI_AWESOME);
        b64_step (&g_battle, in);
        if (g_battle.winner != 0xFF)
            return g_battle.winner;
        last_check ();
    }
    return 3;
}

/* the flagship (alone) heading for the gate from below, with generators
 * left or not, the bomb aboard or not: the result */
static int at_gate (unsigned long seed, int bomb, int gens, ph_u8 *crew_lost,
        unsigned steps)
{
    b64_element *e, *g;
    ph_u8 crew;
    int r;
    unsigned i;

    last_setup (seed, 0, bomb);
    EXPECT (g_battle.ship[0].type == B64_FLAGSHIP, "flagship first",
            g_battle.ship[0].type, 0);
    EXPECT ((g_battle.flags & B64_F_BOMB) == (bomb ? B64_F_BOMB : 0),
            "the bomb flag", g_battle.flags, bomb);
    if (!gens)
        for (i = 0; i < B64_MAX_ELEMENTS; ++i)
            if (g_battle.el[i].type == EL_WEAPON && g_battle.el[i].aux == 1)
                g_battle.el[i].type = EL_FREE;
    parts (2, &g);
    g_battle.ship[0].hyper = 0;     /* (its warp in over: placed here) */
    e = &g_battle.el[g_battle.ship[0].elem];
    b64_place (e, g->x, (ph_i16) (g->y + 40 * 16));
    ph_velocity_set_angle (&e->vel, 40, ph_arctan (0, -1));
    crew = g_battle.ship[0].crew;
    r = last_run (steps, 0);
    *crew_lost = (ph_u8) (crew - g_battle.ship[0].crew);
    return r;
}

static int samatra_tests (unsigned battles, unsigned steps)
{
    unsigned won = 0, lost = 0, open = 0;
    b64_element *g, *w, *e;
    ph_u8 lost_crew;
    ph_i16 dx, dy;
    int r;

    /* the arena */
    last_setup (1, 3, 1);
    last_check ();
    EXPECT (parts (1, NULL) == 8, "8 generators", parts (1, NULL), 8);
    EXPECT (g_battle.flags == (B64_F_NO_ARENA | B64_F_BOMB), "flags",
            g_battle.flags, 0);
    /* a shot wears a generator down, and is gone */
    parts (1, &g);
    w = b64_alloc (&g_battle);
    w->type = EL_WEAPON;
    w->side = 0;
    w->flags = EF_FINITE;
    w->life = 10;
    w->damage = 5;
    w->hit_points = 1;
    w->radius = 2;
    b64_place (w, g->x, g->y);
    last_run (1, 0);
    EXPECT (g->hit_points == 10 && w->type == EL_FREE, "a shot at it",
            g->hit_points, w->type);

    /* the gate: open (generators) hurts; shut, the bomb wins */
    r = at_gate (2, 1, 1, &lost_crew, 100);
    EXPECT (r == 3 && lost_crew > 0, "the open gate", r, lost_crew);
    r = at_gate (3, 1, 0, &lost_crew, 100);
    EXPECT (r == 0, "the bomb in the shut gate", r, 0);
    camp_ovl.end (r);
    EXPECT (g_res.u.camp.over == RB_WON && g_uqm.res_units == 0
            && g_uqm.crew_enlisted == 200, "won: the end", g_res.u.camp.over,
            g_uqm.crew_enlisted);
    r = at_gate (4, 0, 0, &lost_crew, 30);    /* (contact after ~10) */
    EXPECT (r == 3, "no bomb: the gate holds", r, 0);
    e = &g_battle.el[g_battle.ship[0].elem];
    ph_velocity_get_current (&e->vel, &dx, &dy);
    EXPECT (e->y > SAM_WY + 16 * 24 && dy > 0, "no bomb: it bounced",
            e->y, dy);

    /* the fight, the computer on both sides */
    for (g_k = 0; g_k < battles; ++g_k)
    {
        last_setup (g_k * 7919UL + 5, (ph_u8) rnd (7), 1);
        r = last_run (steps, 0xFF);
        if (r == 0)
        {
            EXPECT (g_battle.xs[1].r[0] == 0
                    && g_battle.ship[0].type == B64_FLAGSHIP,
                    "won without the gate shut", g_battle.xs[1].r[0], 0);
            ++won;
        }
        else if (r == 1)
            ++lost;
        else
            ++open;
        camp_ovl.end (r);
        EXPECT (g_uqm.res_units == 0, "a bounty", g_uqm.res_units, 0);
        EXPECT ((r == 1) == (g_res.u.camp.over == RB_LOST), "lost",
                r, g_res.u.camp.over);
    }
    printf ("test_camp --samatra: %u battles: %u won, %u lost, %u not "
            "decided: %s\n", battles, won, lost, open,
            g_bad ? "FAILED" : "all rules held");
    return g_bad != 0;
}

int main (int argc, char **argv)
{
    unsigned battles = argc > 1 ? (unsigned) atoi (argv[1]) : 400;
    unsigned steps = argc > 2 ? (unsigned) atoi (argv[2]) : 3000;
    unsigned won = 0, lost = 0, fled = 0, other = 0;
    static const ph_u8 mods[11] = { 20, 3, 3, 4, 5, 7, 8, 9, 10, 11, 12 };
    uqm_game g0;
    res_battle c0;
    outcome o1, o2;

    if (argc > 1 && strcmp (argv[1], "--samatra") == 0)
        return samatra_tests (argc > 2 ? (unsigned) atoi (argv[2]) : 40,
                argc > 3 ? (unsigned) atoi (argv[3]) : 3000);

    for (g_k = 0; g_k < battles; ++g_k)
    {
        unsigned i, n, pods = 0, m;
        ph_u16 sis_crew;

        /* the game: escorts, the flagship's build and crew */
        g_r = g_k * 7919UL + 3;
        memset (&g_uqm, 0, sizeof g_uqm);
        g_uqm.n_escorts = (ph_u8) rnd (MAX_BUILT_SHIPS + 1);
        for (i = 0; i < g_uqm.n_escorts; ++i)
        {
            ph_u8 r = (ph_u8) rnd (23);
            esc_set ((ph_u8) i, r,
                    (ph_u8) (1 + rnd (b64_ship_get (g_type[r])->max_crew)),
                    (ph_u8) (5 + rnd (16)));
        }
        for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
            g_uqm.drive_slots[i] = (ph_u8) (rnd (2) ? FUSION_THRUSTER
                    : EMPTY_SLOT);
        for (i = 0; i < NUM_JET_SLOTS; ++i)
            g_uqm.jet_slots[i] = (ph_u8) (rnd (2) ? TURNING_JETS
                    : EMPTY_SLOT);
        for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        {
            g_uqm.module_slots[i] = rnd (4) == 0 ? ANTIMISSILE_DEFENSE
                    : mods[rnd (11)];
            pods += g_uqm.module_slots[i] == CREW_POD;
        }
        g_uqm.crew_enlisted = (ph_u16) rnd (pods * CREW_POD_CAPACITY + 1);
        g_uqm.fuel = rnd (2) ? rnd (400) : 1000 + rnd (50000);
        g_uqm.res_units = rnd (10000);
        /* the enemy */
        memset (&g_res, 0, sizeof g_res);
        g_res.u.camp.n = (ph_u8) (1 + rnd (RES_NPC_MAX));
        for (i = 0; i < g_res.u.camp.n; ++i)
        {
            g_res.u.camp.race[i] = (ph_u8) (i && rnd (3) ? g_res.u.camp.race[0]
                    : rnd (23));
            g_res.u.camp.crew[i] = (ph_u8) (rnd (2) ? 0 : 1
                    + rnd (b64_ship_get (g_type[g_res.u.camp.race[i]])->max_crew));
        }
        g_res.u.camp.infinite = rnd (8) == 0;
        g_res.u.camp.flags = (ph_u8) (rnd (3) ? RBF_RUN : 0);
        g0 = g_uqm;
        c0 = g_res.u.camp;
        sis_crew = (ph_u16) (g0.crew_enlisted + 1);

        battle (steps, &o1, g_k + 1UL);
        g_uqm = g0;
        g_res.u.camp = c0;
        battle (steps, &o2, g_k + 1UL);
        EXPECT (memcmp (&o1, &o2, sizeof o1) == 0, "not repeatable", 0, 0);

        /* the escorts */
        for (i = n = 0; i < g0.n_escorts; ++i)
        {
            ph_u8 r = (ph_u8) (g0.escort_race[i] & 0x1F);
            if (n < o1.g.n_escorts
                    && o1.g.escort_race[n] == g0.escort_race[i]
                    && ((o1.g.escort_crew[n] ^ g0.escort_crew[i]) & 0x80) == 0)
            {
                EXPECT ((o1.g.escort_crew[n] & 0x3F) != 0, "escort crew 0",
                        i, n);
                EXPECT ((o1.g.escort_crew[n] & 0x3F)
                        <= b64_ship_get (g_type[r])->max_crew,
                        "escort crew > max", o1.g.escort_crew[n] & 0x3F, r);
                ++n;
            }
        }
        EXPECT (n == o1.g.n_escorts, "escorts lost or changed", n,
                o1.g.n_escorts);

        /* the flagship */
        if (o1.c.over == RB_LOST)
        {
            EXPECT (o1.sis_in, "lost without the flagship", 0, 0);
            EXPECT (o1.g.crew_enlisted == 0xFFFF, "lost: CrewEnlisted",
                    o1.g.crew_enlisted, 0);
            ++lost;
        }
        else
        {
            EXPECT (o1.g.crew_enlisted <= g0.crew_enlisted,
                    "flagship crew grew", o1.g.crew_enlisted, sis_crew - 1);
            if (!o1.sis_in)
                EXPECT (o1.g.crew_enlisted == g0.crew_enlisted,
                        "flagship crew changed, not out", o1.g.crew_enlisted,
                        g0.crew_enlisted);
        }
        /* victory, bounty */
        if (o1.c.over == RB_WON)
        {
            EXPECT (o1.result == 0 && !c0.infinite, "won", o1.result,
                    c0.infinite);
            EXPECT (o1.c.killed == c0.n, "won: killed", o1.c.killed, c0.n);
            for (i = 0; i < c0.n; ++i)
                EXPECT (o1.c.crew[i] == 0, "won: enemy crew", i,
                        o1.c.crew[i]);
            m = (unsigned) (g_cost[c0.race[0]] * 100u >> 3) * c0.n;
            EXPECT (o1.g.res_units == g0.res_units + m, "bounty",
                    o1.g.res_units - g0.res_units, m);
            ++won;
        }
        else
        {
            EXPECT (o1.result != 0, "result 0 but no victory", o1.result,
                    o1.c.over);
            EXPECT (o1.g.res_units == g0.res_units, "RU without a victory",
                    o1.g.res_units, g0.res_units);
            for (i = n = 0; i < c0.n; ++i)
                n += o1.c.crew[i] == 0;
            EXPECT (o1.c.killed == n, "killed", o1.c.killed, n);
            if (o1.c.over == RB_FLED)
                ++fled;
        }
        if (o1.c.over != RB_WON && o1.c.over != RB_LOST
                && o1.c.over != RB_FLED)
            ++other;
        /* the fuel */
        if (o1.fled)
        {
            EXPECT (o1.c.over == RB_FLED, "run away: the end", o1.c.over, 0);
            EXPECT (o1.g.fuel == (g0.fuel > 500 ? g0.fuel - 500 : 0),
                    "run away: fuel", o1.g.fuel, g0.fuel);
        }
        else
            EXPECT (o1.g.fuel == g0.fuel, "fuel", o1.g.fuel, g0.fuel);
    }
    printf ("test_camp: %u battles: %u won, %u lost, %u not decided: %s\n",
            battles, won, lost, fled, g_bad || other ? "FAILED"
            : "all results held");
    return g_bad != 0 || other != 0;
}
