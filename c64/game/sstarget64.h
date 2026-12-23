/*
 *  sstarget64.h - the special systems' worlds the checks fly to and
 *  orbit (game/sstest64.c, game/ortest64.c): each one's that its
 *  generator acts on (planets/generate/gen*.c's matchWorld); a world
 *  the system lacks falls back to planet 0, the planet itself.  Static:
 *  each check has its copy.  Strict C89.
 */

#ifndef SSTARGET64_H
#define SSTARGET64_H

#include "sysgen64.h"

/* the special worlds, by star index: planet, moon (MATCH_PLANET) */
static ph_u8
ss_target_planet (ph_u8 index)
{
    switch (index)
    {
        case SOL_DEFINED:           return 2;
        case CHMMR_DEFINED:         return 1;
        case SLYLANDRO_DEFINED:     return 3;
        case BOMB_DEFINED:          return 5;
        case TAALO_PROTECTOR_DEFINED: return 1;
        case URQUAN_WRECK_DEFINED:  return 6;
        case SAMATRA_DEFINED:       return 4;
        case ANDROSYNTH_DEFINED:    return 1;
    }
    return 0;
}

static ph_u8
ss_target_moon (ph_u8 index)
{
    switch (index)
    {
        case SOL_DEFINED:           return 1;
        case SPATHI_DEFINED:
        case SYREEN_DEFINED:
        case BURVIXESE_DEFINED:
        case SHIP_VAULT_DEFINED:
        case SAMATRA_DEFINED:       return 0;
        case BOMB_DEFINED:          return 1;
        case TAALO_PROTECTOR_DEFINED: return 2;
    }
    return MATCH_PLANET;
}

/* star index's world in the system loaded (g_sys): its planet, its
 * moon (MATCH_PLANET: the planet) */
static void
ss_target (ph_u8 index, ph_u8 *planet, ph_u8 *moon)
{
    ph_u8 p = ss_target_planet (index), m = ss_target_moon (index);

    if (p >= g_sys.sun.NumPlanets)
        p = 0;
    if (m != MATCH_PLANET && m >= g_sys.planet[p].NumPlanets)
        m = MATCH_PLANET;
    *planet = p;
    *moon = m;
}

#endif
