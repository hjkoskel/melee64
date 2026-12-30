/*
 *  orbit64.c - the ORBIT program's start (orbit64.h).
 *
 *  Strict C89.
 */

#include "orbit64.h"
#include "grp64.h"

sys_desc *
orb_load (void)
{
    sys_desc *planet, *world;
    ph_u8 i;

    sys_load ((ph_u16) (g_uqm.cur_star - 1));
    planet = &g_sys.planet[g_uqm.ip_planet - 1];
    sys_moons (planet);
    i = (ph_u8) (g_uqm.in_orbit - 1);
    world = i ? &g_sys.moon[i - 1] : planet;
    g_uqm.in_orbit = 0;
    grp_unpark ();                  /* the system's IP groups (ss_save) */
    return world;
}

void
orb_end (void)
{
    g_uqm.activity &= (ph_u16) ~END_INTERPLANETARY;
    grp_uninit_npcs ();
    SET_GAME_STATE (USED_BROADCASTER, 0);
    g_uqm.hyper_entry = HYPER_APPEAR;
}

#if !(defined (__CC65__) && defined (PRG_ORBIT) && !defined (OR_RCHK))  /* (ORBIT: its check's) */
ph_u16
orb_checksum (void)
{
    const sys_info *si = &g_sys.info;
    ph_u16 s = 0x4F52;

    s = (ph_u16) ((s << 3 | s >> 13) ^ (ph_u16) si->SurfaceTemperature);
    s = (ph_u16) ((s << 3 | s >> 13) ^ si->PlanetRadius);
    s = (ph_u16) ((s << 3 | s >> 13) ^ si->AtmoDensity);
    s = (ph_u16) ((s << 3 | s >> 13) ^ (ph_u16) si->ScanSeed[0]);
    s = (ph_u16) ((s << 3 | s >> 13) ^ (ph_u16) si->ScanSeed[1]);
    s = (ph_u16) ((s << 3 | s >> 13) ^ (ph_u16) si->ScanSeed[2]);
    s = (ph_u16) ((s << 3 | s >> 13) ^ si->disc);
    s = (ph_u16) ((s << 3 | s >> 13) ^ g_sys.orbit);
    s = (ph_u16) ((s << 3 | s >> 13) ^ g_uqm.activity);
    return s;
}
#endif
