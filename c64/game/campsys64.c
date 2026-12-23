/*
 *  campsys64.c - a campaign battle from SOLARSYS and ORBIT (campcall64.h):
 *  npc_built_ship_q (g_sys.npc_*) to the battle and back.
 *
 *  Strict C89.
 */

#include "campcall64.h"
#include "gstate64.h"
#include "sysgen64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif
#define C g_res.u.camp

void camp_from_npcs (void)
{
    ph_u8 i;

    C.n = g_sys.npc_n;
    C.infinite = g_sys.npc_n && g_sys.npc_infinite[0];
    for (i = 0; i < g_sys.npc_n; ++i)
    {
        C.race[i] = g_sys.npc_race[i];
        C.crew[i] = C.infinite ? 0 : g_sys.npc_crew[i];
        C.name[i] = g_sys.npc_name[i];
    }
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
void camp_to_npcs (void)
{
    ph_u8 i, n;

    if (!camp_back ())
        return;
    /* UninitEncounter: the ships destroyed out of the queue (an endless
     * fleet's stay) */
    for (i = n = 0; i < C.n; ++i)
        if (C.infinite || C.crew[i])
        {
            g_sys.npc_race[n] = C.race[i];
            g_sys.npc_infinite[n] = C.infinite;
            g_sys.npc_crew[n] = C.infinite ? sys_crew_level (C.race[i])
                    : C.crew[i];
            g_sys.npc_name[n] = C.name[i];
            ++n;
        }
    g_sys.npc_n = n;
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif
