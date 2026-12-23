/*
 *  sstrip64.c - the trip's pilot (sstrip64.h), as game/sstest64.c's.
 *
 *  Strict C89.
 */

#include "sstrip64.h"
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* (used only as it starts) */
#endif
#include "sstarget64.h"
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

/* the controls toward (tx, ty), display */
static ph_u8
steer (ph_i16 tx, ph_i16 ty)
{
    ph_u8 want, diff;

    want = (ph_u8) NORMALIZE_FACING (ANGLE_TO_FACING (
            ARCTAN ((ph_i16) (tx - g_uqm.ship_x),
                    (ph_i16) (ty - g_uqm.ship_y))));
    diff = (ph_u8) NORMALIZE_FACING (want - g_ss.facing);
    if (diff == 0)
        return SS_THRUST;
    return diff < 8 ? SS_RIGHT : SS_LEFT;
}

/* how near another planet the pilot turns away from it (the outer
 * view: one in the way would take it into its inner view, again and
 * again) */
#define SHY 24

/* the system's special world: planet p, moon m (ss_trip_init) */
static ph_u8 p, m;

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
void
ss_trip_init (void)
{
    ss_target (g_uqm.star.index, &p, &m);
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

ph_u8
ss_trip_input (ph_u8 back)
{
    ph_u8 i;
    ph_i16 dx, dy;

    if (back || (g_ss.inner && g_ss.orbital != &g_sys.planet[p]))
        /* away from the view's centre: out of it */
        return steer ((ph_i16) (g_uqm.ship_x * 2 - (SS_W >> 1)),
                (ph_i16) (g_uqm.ship_y * 2 - (SS_H >> 1)));
    if (!g_ss.inner)
    {
        for (i = 0; i < g_sys.sun.NumPlanets; ++i)
        {
            dx = (ph_i16) (g_uqm.ship_x - g_ss.planet[i].x);
            dy = (ph_i16) (g_uqm.ship_y - g_ss.planet[i].y);
            if (i != p && dx > -SHY && dx < SHY
                    && dy > -SHY && dy < SHY)
                return steer ((ph_i16) (g_uqm.ship_x + dx),
                        (ph_i16) (g_uqm.ship_y + dy));
        }
        return steer (g_ss.planet[p].x, g_ss.planet[p].y);
    }
    if (m != MATCH_PLANET)
        return steer (g_ss.moon[m].x, g_ss.moon[m].y);
    return steer (SS_W >> 1, SS_H >> 1);
}
