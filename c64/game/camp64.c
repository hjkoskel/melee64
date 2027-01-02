/*
 *  camp64.c - a campaign battle in the BATTLE program (camp64.h): the
 *  part that stays (the player's pick, the run); the set-up and the end
 *  are an overlay (campovl64.c).
 *
 *  UQM encount.c BuildBattle: the player's side is the escorts
 *  (built_ship_q, in queue order) and the flagship last; the enemy's is
 *  npc_built_ship_q (g_res.u.camp: the race, the crew, endless or not).
 *  pickship.c GetEncounterStarShip: the player picks each ship (the
 *  flagship last if there is nothing else; picking the flagship ends
 *  the choosing: it fights to the end), the enemy's come in queue order
 *  (an endless fleet: its first ship again and again, at full crew).
 *  encount.c UninitEncounter: a victory when the enemy has no ships left
 *  and the player has; the escorts destroyed leave the queue, the others
 *  keep their crew; on a victory every enemy ship counts as killed and
 *  pays the race's bounty (RACE_SHIP_COST >> 3 RU), else the destroyed
 *  ones count.  The flagship destroyed: the game is over (CrewEnlisted
 *  ~0); run away: 5 tanks of fuel (pickship.c RUN_AWAY_FUEL_COST).
 *
 *  Left to the program the battle goes back to (it has the game state's
 *  bits): THRADDASH_BODY_COUNT, the encounter or the group's update.
 *  To come: the captains' names, the crew floating in space (UQM gives
 *  it to the ship left), BATTLE_PLANET's planet, the Samatra.
 *
 *  Strict C89.
 */

#include "camp64.h"
#include "gstate64.h"
#include "res64.h"
#include "race64.h"
#include "ai64.h"
#include "menu64.h"
#include "game64.h"
#include "render64.h"
#include "text64.h"
#include "input64.h"
#include "music64.h"

#include <string.h>

/* cc65: locals in static memory (as in game64.c) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

ph_u8 g_camp;
ph_u8 g_camp_run;
ph_u8 g_camp_idx[B64_MAX_FLEET];
ph_u8 g_camp_n;

/* the overlay (campovl64.c) */
#ifdef __CC65__
#define CAMP_OVL ((const camp_ovl_ops *) RACE_SLOT0)
static void camp_load (void)
{
    r64_load_file ("camp", 0);      /* (in slot 0's place: no race was
                                     * loaded yet, or none will be) */
}
#endif

void camp_take (ph_u8 cur)
{
    b64_ship *s = &g_battle.ship[0];
    ph_u8 first = s->fleet_next, k;

#define SWAP(a) k = a[cur]; a[cur] = a[first]; a[first] = k
    SWAP (b64_fleet_type[0]);
    SWAP (b64_fleet_crew[0]);
    SWAP (g_camp_idx);
#undef SWAP
    if (g_camp_idx[first] == CAMP_SIS)
        s->fleet_count = (ph_u8) (first + 1);
}

/* (the host: test_camp.c picks, and runs the battles) */
#ifdef __CC65__
ph_u8 g_capt[2][CAPT_MAX * CAPT_LEN];
ph_u8 g_capt_n[2];

void camp_captain (ph_u8 side, char *t)
{
    const char *p = g_uqm.captain_name;
    ph_u8 k = g_battle.ship[side].cur, slot = g_side_slot[side], i;

    if (side)
        k = g_res.u.camp.name[k];
    else if ((k = g_camp_idx[k]) != CAMP_SIS)
        k = ESC_NAME (k);
    if (k != CAMP_SIS)                  /* (the flagship: the commander) */
    {
        k = (ph_u8) (k - 5);            /* NAME_OFFSET */
        p = "";
        if (k < g_capt_n[slot])
            p = (const char *) g_capt[slot] + (ph_u8) (k << 3);
    }
    for (i = 0; i < CAPT_LEN; ++i)      /* (the names: no NUL in them) */
        t[i] = *p ? *p++ : ' ';
    t[CAPT_LEN] = 0;
}

static void wait_release (void)
{
    while ((in_joy (1) | in_joy (2)) & (IN_FIRE | IN_UP | IN_DOWN))
        ;
}

/* GetArmadaStarShip: the player's next ship (camp_take) */
void camp_pick (ph_u8 side)
{
    b64_ship *s = &g_battle.ship[0];
    ph_u8 first = s->fleet_next, i, k, cur, j;
    extern ph_u8 g_hud[2][2][5];

    /* the status drawn anew, its captain too (render64.c hud_newship:
     * else only for another race) */
    g_hud[0][side][4] = g_hud[1][side][4] = 0;
    if (side || (ph_u8) (s->fleet_count - first) < 2)
        return;
    if (g_res.u.camp.flags & RBF_AUTO)
    {                               /* (a test: any of them) */
        camp_take ((ph_u8) (first + (ph_u8) g_battle.frame
                % (ph_u8) (s->fleet_count - first)));
        return;
    }
#ifdef __CC65__
    plat_flip_wait ();              /* (as r64_load_ship) */
    mus_wait ();
    mus_pause (1);
#endif
    r64_text_mode ();
    r64_print_centered (2, "CHOOSE YOUR SHIP", C_WHITE);
    for (i = first; i < s->fleet_count; ++i)
    {
        k = (ph_u8) (4 + i - first);
        r64_print (12, k, r64_short_names[b64_fleet_type[0][i]], C_CYAN);
        r64_print_num (23, k, g_camp_idx[i] == CAMP_SIS ? g_sis.crew
                : b64_fleet_crew[0][i], 3, C_GREY);
    }
    wait_release ();
    cur = first;
    for (;;)
    {
        k = (ph_u8) (4 + cur - first);
        r64_print (10, k, ">", C_YELLOW);
        while (!((j = (ph_u8) (in_joy (1) | in_joy (2)))
                    & (IN_FIRE | IN_UP | IN_DOWN)))
            ;
        r64_print (10, k, " ", C_YELLOW);
        if (j & IN_FIRE)
            break;
        if ((j & IN_UP) && cur > first)
            --cur;
        if ((j & IN_DOWN) && cur + 1 < s->fleet_count)
            ++cur;
        wait_release ();
    }
    wait_release ();
    camp_take (cur);
    r64_clear ();
#ifdef __CC65__
    mus_pause (0);
#endif
    race_loaded = 1;                /* the battle screen again */
}

void camp_setup (b64_battle *b, ph_u16 seed)
{
    CAMP_OVL->setup (b, seed);
    b64_begin (b);
}

void camp_run (void)
{
    b64_menu m;
    int i;

    memset (&m, 0, sizeof m);
    m.mode = MODE_HVC;
    m.level = AI_AWESOME;           /* UQM: the enemy's AWESOME_RATING */
    m.music = 1;
    m.seed = (ph_u16) (g_uqm.seed ^ (ph_u16) g_uqm.tick_count);
    if (g_res.u.camp.flags & RBF_AUTO)
    {
        m.mode = MODE_CVC;
        g_game_step_limit = RBF_AUTO_STEPS;
    }
    g_camp = 1;
    camp_load ();                   /* (camp_setup) */
    i = game_battle (&m, 0);
    camp_load ();
    CAMP_OVL->end (i);
    r64_print_centered (R64_LOAD_TEXT_ROW, "LOADING", C_GREY);
    g_res.next = g_res.u.camp.back;
    if (g_res.u.camp.over == RB_LOST)
    {
        /* the flagship lost (encount.c: the crew ~0): COMM's game over
         * (C64FULLUQMPORT.md §7.15), nothing to take back */
        g_uqm.crew_enlisted = 0xFFFF;
        g_uqm.comm = COMM_MENU;
        g_res.battle = RES_BATTLE_NONE;
        g_res.next = PRG_ID_COMM;
    }
    g_res.prev = PRG_ID_BATTLE;
    res_switch ();
}
#endif /* __CC65__ */
