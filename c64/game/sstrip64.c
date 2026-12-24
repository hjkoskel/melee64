/*
 *  sstrip64.c - the trip's pilot (sstrip64.h), as game/sstest64.c's.
 *
 *  Strict C89.
 */

#include "sstrip64.h"
#include "res64.h"
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* (used only as it starts) */
#endif
#include "sstarget64.h"
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

/* how far off (tx, ty) the last steer's facing was (0..15) */
static ph_u8 diff;

/* the controls toward (tx, ty), display */
static ph_u8
steer (ph_i16 tx, ph_i16 ty)
{
    ph_u8 want;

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
#ifdef TRIP_SLICE
/* the autopilot's next leg: set on the way out (any thrust in the
 * system takes it off, ss64.c) */
static ph_i16 ap_x, ap_y;
#endif

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
ph_u8
ss_trip_init (void)
{
#ifdef TRIP_SLICE
    ph_u8 sol = (ph_u8) (g_uqm.star.x == TRIP_SOL_X
            && g_uqm.star.y == TRIP_SOL_Y);
#endif

    ss_target (g_uqm.star.index, &p, &m);
#ifdef TRIP_SLICE
    ap_x = sol ? TRIP_X : TRIP_SOL_X;
    ap_y = sol ? TRIP_Y : TRIP_SOL_Y;
    if (!sol || g_res.prev == PRG_ID_ORBIT)
        return 1;                   /* out, to the next star */
    if (!GET_GAME_STATE (STARBASE_AVAILABLE))
    {
        /* the first time: the starbase, allied (its menu, not the
         * first visit's talk and battle) */
        SET_GAME_STATE (STARBASE_AVAILABLE, 1);
        p = 2;                      /* Earth's first moon */
        m = 0;
    }
#endif
    return 0;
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
    {
        /* away from the view's centre: out of it */
        i = steer ((ph_i16) (g_uqm.ship_x * 2 - (SS_W >> 1)),
                (ph_i16) (g_uqm.ship_y * 2 - (SS_H >> 1)));
#ifdef TRIP_SLICE
        if (g_uqm.autopilot_x == ap_x && g_uqm.autopilot_y == ap_y)
            return 0;               /* (set: hands off, any key ends it) */
        dx = (ph_i16) (g_uqm.ship_x - (SS_W >> 1));
        dy = (ph_i16) (g_uqm.ship_y - (SS_H >> 1));
        if (back && (diff <= 3 || diff >= 13) && !g_ss.inner
                && (dx > SS_W / 4 || dx < -SS_W / 4
                || dy > SS_H / 4 || dy < -SS_H / 4))
        {
            /* outward (near enough: the flagship turns as it flies, its
             * facing chases the way out), clear of the planets: the
             * autopilot (it flies on, straight out: no thrust) */
            g_uqm.autopilot_x = ap_x;
            g_uqm.autopilot_y = ap_y;
            return 0;
        }
#endif
        return i;
    }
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
