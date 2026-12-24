/*
 *  sis64.c - the flagship's capacities and gauges, the escorts' prices
 *  and captains (sis64.h).
 *
 *  Strict C89.
 */

#include "sis64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

const ph_u8 sis_ship_cost[NUM_AVAILABLE_RACES] =
{
    16, 30, 11, 23, 20, 5, 18, 16, 10, 22, 12, 23, 36, 17, 10, 21, 44,
    7, 30, 6, 13, 30, 23
};

ph_u8 sis_count (ph_u8 piece)
{
    const ph_u8 *s;
    ph_u8 i, k, n = 0;

    if (piece == FUSION_THRUSTER)
        s = g_uqm.drive_slots, k = NUM_DRIVE_SLOTS;
    else if (piece == TURNING_JETS)
        s = g_uqm.jet_slots, k = NUM_JET_SLOTS;
    else
        s = g_uqm.module_slots, k = NUM_MODULE_SLOTS;
    for (i = 0; i < k; ++i)
        if (s[i] == piece)
            ++n;
    return n;
}

ph_u16 sis_crew_cap (void)
{
    return (ph_u16) (sis_count (CREW_POD) * CREW_POD_CAPACITY);
}

ph_u32 sis_fuel_cap (void)
{
    return FUEL_RESERVE
            + (ph_u32) sis_count (FUEL_TANK) * FUEL_TANK_CAPACITY
            + (ph_u32) sis_count (HIGHEFF_FUELSYS) * HEFUEL_TANK_CAPACITY;
}

ph_u16 sis_bay_cap (void)
{
    return (ph_u16) (sis_count (STORAGE_BAY) * STORAGE_BAY_CAPACITY);
}

void sis_delta (ph_i16 crew, ph_i16 fuel, ph_i16 ru)
{
    ph_u32 cap;

    if (crew != 0 && crew != UNDEFINED_DELTA)
    {
        if (crew < 0 && g_uqm.crew_enlisted <= (ph_u16) -crew)
            g_uqm.crew_enlisted = 0;
        else
        {
            g_uqm.crew_enlisted += crew;
            cap = sis_crew_cap ();
            if (g_uqm.crew_enlisted > cap)
                g_uqm.crew_enlisted = (ph_u16) cap;
        }
    }
    if (fuel != 0 && fuel != UNDEFINED_DELTA)
    {
        if (fuel < 0 && g_uqm.fuel <= (ph_u32) (ph_u16) -fuel)
            g_uqm.fuel = 0;
        else
        {
            g_uqm.fuel += fuel;
            cap = sis_fuel_cap ();
            if (g_uqm.fuel > cap)
                g_uqm.fuel = cap;
        }
    }
    if (ru != 0 && ru != UNDEFINED_DELTA)
    {
        if (ru < 0 && g_uqm.res_units <= (ph_u32) (ph_u16) -ru)
            g_uqm.res_units = 0;
        else
            g_uqm.res_units += ru;
    }
}

ph_u8 esc_name_captain (ph_u8 race)
{
    ph_u8 name, j;

    do
    {
        name = (ph_u8) (((ph_u8) TFB_Random () & 15) + 5);  /* NAME_OFFSET */
        for (j = 0; j < g_uqm.n_escorts; ++j)
            if (ESC_RACE (j) == race && ESC_NAME (j) == name)
                break;
    } while (j < g_uqm.n_escorts);
    return name;
}
