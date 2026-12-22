/*
 *  gnew64.c - a new game's state: UQM's InitGameStructures (the fleets
 *  and the SIS, so far as the port has them), InitGameClock and
 *  AddInitialGameEvents, as starcon.c starts a game.  Apart from gstate64.c so that only the program that starts a
 *  game links it (and the starting fleets).
 *
 *  Strict C89.
 */

#include "gstate64.h"

#include <string.h>

#define FLEET64_DATA
#undef FLEET64_DATA_H
#include "data/fleet64.h"

void
uqm_new_game (void)
{
    ph_u8 i;
    fleet64 *f;

    memset (&g_uqm, 0, sizeof g_uqm);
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

    /* the SIS */
    g_uqm.crew_enlisted = CREW_POD_CAPACITY;
    g_uqm.fuel = 10 * FUEL_TANK_SCALE;
    g_uqm.activity = IN_INTERPLANETARY | START_INTERPLANETARY;
    g_uqm.crew_cost = 3;
    g_uqm.fuel_cost = 20;
    ActivateStarShip (HUMAN_SHIP, SET_ALLIED);
    g_uqm.ship_x = 1752;                /* SOL_X */
    g_uqm.ship_y = 1450;
    g_uqm.star_index = NO_STAR_INDEX;
    g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;

    InitGameClock ();
    AddInitialGameEvents ();
}
