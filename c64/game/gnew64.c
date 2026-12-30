/*
 *  gnew64.c - a new game's state: UQM's InitGameStructures (the fleets
 *  and the SIS, so far as the port has them), InitGameClock and
 *  AddInitialGameEvents, as starcon.c starts a game.  Apart from gstate64.c so that only the program that starts a
 *  game links it (and the starting fleets).
 *
 *  Strict C89.
 */

#include "gstate64.h"
#include "worlds64.h"

#include <string.h>

/* (SOLARSYS's check build: run once as it starts, prg.cfg ENTRY; the
 * starting fleets' tables, below, with it) */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name ("ENTCODE")
#pragma rodata-name ("ENTDATA")
#endif

#define FLEET64_DATA
#undef FLEET64_DATA_H
#include "data/fleet64.h"

/* GLOBAL (ModuleCost) as a new game has them (InitGameStructures:
 * cost / MODULE_COST_SCALE); the others 0, not for sale yet */
static const ph_u8 module_cost[20] =
{
    10, 10, 10, 40, 15, 10, 0, 40, 0, 40, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0
};

/* InitGroupInfo (TRUE): the group pool's random header, empty (its 4
 * bytes 0, game/grp64.h), no star; the defined file's byte 0 (offset
 * 0 is the random file's) */
void
grp_init_info (void)
{
    g_uqm.grp_used = 4;
    memset (g_uqm.grp_pool, 0, 4);
    g_uqm.grp_list = g_uqm.grp_list_n = g_uqm.grp_last_enc = 0;
    g_uqm.grp_star = 0xFFFF;
    g_uqm.grp_day = g_uqm.grp_month = 0;
    g_uqm.grp_year = 0;
    g_uqm.grp_def_len = 1;
    g_uqm.grp_ref = 0;
}

void
uqm_new_game (void)
{
    ph_u8 i;
    fleet64 *f;

    memset (&g_uqm, 0, sizeof g_uqm);
    WL_CLEAR ();                    /* (no world's nodes taken)        */
    for (i = 0, f = g_uqm.fleet; i < NUM_AVAILABLE_RACES; ++i, ++f)
    {
        /* copyFleetInfo and the loop after it */
        f->actual_strength = fleet_start[i][0];
        f->known_x = f->loc_x = (ph_i16) fleet_start[i][1];
        f->known_y = f->loc_y = (ph_i16) fleet_start[i][2];
        f->allied_state = BAD_GUY;
        if (i == YEHAT_REBEL_SHIP)
            f->actual_strength = 0;
        f->growth_err_term = 255 >> 1;
        f->func_index = 0xFF;
    }

    /* the SIS (InitGameStructures) */
    memset (g_uqm.drive_slots, EMPTY_SLOT + 0, NUM_DRIVE_SLOTS);
    g_uqm.drive_slots[5] = g_uqm.drive_slots[6] = FUSION_THRUSTER;
    memset (g_uqm.jet_slots, EMPTY_SLOT + 1, NUM_JET_SLOTS);
    g_uqm.jet_slots[0] = g_uqm.jet_slots[6] = TURNING_JETS;
    memset (g_uqm.module_slots, EMPTY_SLOT + 2, NUM_MODULE_SLOTS);
    g_uqm.module_slots[15] = GUN_WEAPON;
    g_uqm.module_slots[2] = CREW_POD;
    g_uqm.module_slots[8] = STORAGE_BAY;
    g_uqm.module_slots[1] = FUEL_TANK;
    g_uqm.crew_enlisted = CREW_POD_CAPACITY;
    g_uqm.fuel = 10 * FUEL_TANK_SCALE;
    g_uqm.activity = IN_INTERPLANETARY | START_INTERPLANETARY;
    g_uqm.crew_cost = 3;
    g_uqm.fuel_cost = 20;
    g_uqm.landers = 1;
    memcpy (g_uqm.module_cost, module_cost, sizeof module_cost);
    /* (gamestrings.txt, NAMING_STRING_BASE) */
    strcpy (g_uqm.ship_name, "Vindicator");
    strcpy (g_uqm.captain_name, "Zelnick");
    ActivateStarShip (HUMAN_SHIP, SET_ALLIED);
    g_uqm.log_x = UNIVERSE_TO_LOGX (1752);      /* SOL_X, SOL_Y */
    g_uqm.log_y = UNIVERSE_TO_LOGY (1450);
    g_uqm.star_index = NO_STAR_INDEX;
    g_uqm.seed = 12345;                 /* random.c's first seed */
    /* CloneShipFragment (HUMAN_SHIP, &GLOBAL (built_ship_q), 0): the
     * Earthling cruiser's crew_level (data/fleet64.h fleet_crew) and its
     * captain (NameCaptain, the queue empty: one PickCaptainName) */
    g_uqm.n_escorts = 1;
    esc_set (0, HUMAN_SHIP, 18, (ph_u8) ((TFB_Random () & 15) + 5));
    g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
    grp_init_info ();

    InitGameClock ();
    AddInitialGameEvents ();
}
