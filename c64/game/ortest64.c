/*
 *  ortest64.c - the ORBIT program's check (ortest64.h).
 *
 *  Strict C89.
 */

#include "ortest64.h"
#include "side64.h"
#include "sstarget64.h"
#include "data/ssstar64.h"

void
or_selftest (or_mark_fn marked, ph_u16 (*reported) (sys_desc *world))
{
    ph_u8 i, p, m;
    sys_desc *world;
    ph_u16 h;

    sys_side_hook = side_generate;

    for (i = 0; i < SS_STARS; ++i)
    {
        /* the star, as HYPER sets it (uqm_set_star; no name) */
        g_uqm.cur_star = (ph_u16) (ss_star_k[i] + 1);
        g_uqm.star = ss_star[i];
        g_uqm.star_rainbow = ss_star_rb[i];
        g_uqm.star_name[0][0] = g_uqm.star_name[1][0] = 0;

        /* the world, as SOLARSYS hands it over */
        sys_load (ss_star_k[i]);
        ss_target (ss_star[i].index, &p, &m);
        g_uqm.ip_planet = (ph_u8) (p + 1);
        g_uqm.in_orbit = (ph_u8) (m == MATCH_PLANET ? 1 : m + 2);
        g_uqm.ship_facing = 1;
        g_uqm.activity = IN_INTERPLANETARY;

        world = orb_load ();
        sys_enter_orbit (world);
        while (g_sys.comm != SYS_NO_COMM)
        {
            npc_reinit ();          /* the conversation's ships: gone */
            sys_comm_over (world);
        }
        /* the report and the three scans' screens (also a
         * conversation's: a title) */
        h = reported ? reported (world) : 0;
        marked (i, ss_star_k[i],
                (ph_u16) (orb_checksum () ^ side_checksum () ^ h));
    }
}
