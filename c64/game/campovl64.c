/*
 *  campovl64.c - a campaign battle's set-up and its end (camp64.h): the
 *  C64 loads it from disk into race code slot 0 (the file "camp",
 *  tools/mkovl.sh) before the first ships and again after the battle;
 *  the host links it in.
 *
 *  Strict C89.
 */

#include "camp64.h"
#include "gstate64.h"
#include "res64.h"
#include "ships64.h"
#include "race64.h"
#include "game64.h"
#include "render64.h"
#include "text64.h"
#include "input64.h"

#include <string.h>

/* a UQM race (a *_SHIP index) as a ships64.c type */
#define NUM_RACES 23                /* to YEHAT_REBEL_SHIP             */
static const ph_u8 g_race_type[NUM_RACES] =
{
    2, 10, 0, 15, 16, 4, 1, 18, 20, 22, 23, 3, 13, 11, 5, 6, 17, 21, 7,
    24, 19, 12, 3
};
/* races.h RACE_SHIP_COST / 100 */
static const ph_u8 g_race_cost[NUM_RACES] =
{
    16, 30, 11, 23, 20, 5, 18, 16, 10, 22, 12, 23, 36, 17, 10, 21, 44, 7,
    30, 6, 13, 30, 23
};
/* (URQUAN_DRONE_SHIP, the Samatra: an Ur-Quan's for now) */
#define RACE_TYPE(r) ((r) < NUM_RACES ? g_race_type[r] : 7)

#define RUN_AWAY_FUEL_COST (5 * FUEL_TANK_SCALE)

/* InitEncounter: the enemy's ships, attack or converse */
static ph_u8 meet (void)
{
    res_battle *c = &g_res.u.camp;
    ph_u8 i, t, j;

    if (c->flags & RBF_AUTO)
        return 1;                   /* (a test: no player) */
    r64_text_mode ();
    r64_print_centered (2, "ENCOUNTER", C_WHITE);
    for (i = 0; i < c->n; ++i)
    {
        t = RACE_TYPE (c->race[i]);
        r64_print (12, (ph_u8) (4 + i), r64_short_names[t], C_LTRED);
        r64_print_num (23, (ph_u8) (4 + i), c->crew[i] ? c->crew[i]
                : b64_ship_get (t)->max_crew, 3, C_GREY);
    }
    if (c->infinite)
        r64_print_centered ((ph_u8) (5 + i), "AND MORE, WITHOUT END", C_LTRED);
    r64_print_centered (21, "FIRE: ATTACK   DOWN: CONVERSE", C_YELLOW);
    while ((in_joy (1) | in_joy (2)) & (IN_FIRE | IN_DOWN))
        ;
    while (!((j = (ph_u8) (in_joy (1) | in_joy (2))) & (IN_FIRE | IN_DOWN)))
        ;
    while ((in_joy (1) | in_joy (2)) & (IN_FIRE | IN_DOWN))
        ;
    r64_clear ();
    return (ph_u8) (j & IN_FIRE ? 1 : 0);
}

static void setup (b64_battle *b, ph_u16 seed)
{
    res_battle *c = &g_res.u.camp;
    ph_u8 fl[B64_MAX_FLEET];
    ph_u8 i, n = g_uqm.n_escorts;

    for (i = 0; i < n; ++i)
    {
        fl[i] = RACE_TYPE (ESC_RACE (i));
        g_camp_idx[i] = i;
    }
    fl[n] = B64_FLAGSHIP;
    g_camp_idx[n] = CAMP_SIS;
    g_camp_n = ++n;
    b64_setup (b, seed);
    b64_fleet (b, 0, fl, n);
    for (i = 0; i + 1 < n; ++i)
        b64_fleet_crew[0][i] = ESC_CREW (i);
    b64_fleet_crew[0][i] = CAMP_SIS;    /* (flagship.c sets its crew) */
    for (i = 0; i < c->n; ++i)
    {
        fl[i] = RACE_TYPE (c->race[i]);
        b64_fleet_crew[1][i] = 0;
    }
    b64_fleet (b, 1, fl, c->n);
    for (i = 0; i < c->n; ++i)          /* (0 after: destroyed) */
        b64_fleet_crew[1][i] = c->crew[i] ? c->crew[i]
                : b64_ship_get (fl[i])->max_crew;
    b->ship[1].infinite = c->infinite;
    memcpy (g_sis.drive, g_uqm.drive_slots, NUM_DRIVE_SLOTS
            + NUM_JET_SLOTS + NUM_MODULE_SLOTS);
    g_sis.crew = (ph_u16) (g_uqm.crew_enlisted + 1);
    g_sis.reserve = 0;
    g_camp_run = (ph_u8) (c->flags & RBF_RUN);
    b64_pick = camp_pick;
}

/* UninitEncounter (and GetEncounterStarShip's end) */
static void end (int result)
{
    res_battle *c = &g_res.u.camp;
    b64_ship *s;
    ph_u8 i, k, n, over;
    ph_u16 crew = CAMP_SIS, ru = 0;
    /* the flagship still in play (else, not destroyed: it ran away) */
    ph_u8 sis_in = (ph_u8) (g_battle.ship[0].active
            && g_battle.ship[0].type == B64_FLAGSHIP);

    /* the ships still in play: their crews */
    for (i = 0; i < 2; ++i)
    {
        s = &g_battle.ship[i];
        if (s->active)
            (i ? b64_fleet_crew[1] : b64_fleet_crew[0])[s->cur] = s->crew;
    }
    /* the player's ships */
    for (i = 0; i < g_camp_n; ++i)
    {
        k = g_camp_idx[i];
        if (k == CAMP_SIS)
        {
            if (b64_fleet_crew[0][i] != CAMP_SIS)  /* (it came out) */
                crew = (ph_u16) (b64_fleet_crew[0][i] + g_sis.reserve);
        }
        else
            esc_set_crew (k, b64_fleet_crew[0][i]);
    }
    for (i = n = 0; i < g_uqm.n_escorts; ++i)
        if (ESC_CREW (i))
        {
            g_uqm.escort_race[n] = g_uqm.escort_race[i];
            g_uqm.escort_crew[n] = g_uqm.escort_crew[i];
            ++n;
        }
    g_uqm.n_escorts = n;

    /* the enemy's */
    for (i = n = 0; i < c->n; ++i)
        if ((c->crew[i] = b64_fleet_crew[1][i]) == 0)
            ++n;
    over = RB_FLED;
    if (crew == 0)
    {
        over = RB_LOST;
        g_uqm.crew_enlisted = 0xFFFF;
    }
    else if (result == 0)
    {
        over = RB_WON;
        n = c->n;
        if (c->race[0] < NUM_RACES)
        {
            ru = (ph_u16) ((g_race_cost[c->race[0]] * 100u >> 3) * n);
            g_uqm.res_units += ru;
        }
    }
    else if (crew != CAMP_SIS && !sis_in)
    {                                   /* the flagship ran away */
        g_uqm.fuel = g_uqm.fuel > RUN_AWAY_FUEL_COST
                ? g_uqm.fuel - RUN_AWAY_FUEL_COST : 0;
    }
    if (crew != CAMP_SIS && crew != 0)
        g_uqm.crew_enlisted = (ph_u16) (crew - 1);
    c->killed = n;
    c->over = over;

    r64_text_mode ();
    r64_print_centered (11, over == RB_WON ? "VICTORY"
            : over == RB_LOST ? "THE FLAGSHIP IS DESTROYED"
            : "THE BATTLE IS OVER", C_YELLOW);
    if (over == RB_WON && c->race[0] < NUM_RACES)
    {
        r64_print (13, 13, "SALVAGE:", C_GREY);
        r64_print_num (22, 13, ru, 5, C_WHITE);
        r64_print (28, 13, "RU", C_GREY);
    }
    plat_sync (150);
}

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const camp_ovl_ops camp_ovl = { meet, setup, end };
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
