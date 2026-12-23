/*
 *  hytest64.c - hyperspace's simulation check: the same flights on the
 *  host (test_hyper.c) and on the C64 (main_hyper.c, HY_RCHK); the
 *  caller takes hy_checksum () at each mark.
 *
 *    1 sol        a new game, in hyperspace at Sol (the Starbase
 *                 visited): the flagship appears
 *    2 to_star    the autopilot to the star nearest Sol, into it
 *    3 manual     out of that system, thrust and turns by hand
 *    4 menu       fire: the menu (the program left and resumed)
 *    5 spathi     into the Spathi sphere: an encounter comes, is met
 *    6 reform     after it, in peace: the globe forms again and goes
 *                 (the other encounter may meet the flagship again)
 *    7 portal     near Sol, a portal opened by hand: into QuasiSpace
 *    8 quasi_out  the autopilot to a QuasiSpace portal: out of it
 *
 *  Strict C89.
 */

#include "hyper64.h"
#include "hytest64.h"
#include "data/stars64.h"

static void (*mark_fn) (ph_u8 n, const char *name);
static void (*step_fn) (ph_u8 events);
static ph_u8 mark_n;

/* a frame, and the caller's look at it */
static ph_u8 step (ph_u8 input)
{
    ph_u8 ev = hy_step (input);
    if (step_fn)
        step_fn (ev);
    return ev;
}

static void mark (const char *name)
{
    mark_fn (mark_n++, name);
}
#ifdef __CC65__
/* (the names are the host's: the C64 records the sums alone) */
#define mark(name) mark ((const char *) 0)
#endif

/* frames with the same input until the flagship has gone (or max) */
static ph_u8 run (ph_u16 max, ph_u8 input)
{
    while (max--)
        if (step (input) & HE_LEFT)
            return 1;
    return 0;
}

/* frames until an encounter's globe is solid (or max) */
static ph_u8 wait_globe (ph_u16 max)
{
    ph_u8 k;
    while (max--)
    {
        if (step (0) & HE_LEFT)
            return 1;
        for (k = 0; k < g_uqm.n_enc; ++k)
            if (g_hy.globe[k].alive && !g_hy.globe[k].nonsolid)
                return 1;
    }
    return 0;
}

/* the star nearest Sol (but Sol) */
static ph_u16 nearest_sol (void)
{
    ph_u16 i, best = 0;
    ph_u32 bd = 0xFFFFFFFFuL;
    for (i = 0; i < NUM_STARS; ++i)
    {
        ph_i32 dx = (ph_i32) star_table[i].x - SOL_X;
        ph_i32 dy = (ph_i32) star_table[i].y - SOL_Y;
        ph_u32 d = (ph_u32) (dx * dx + dy * dy);
        if (d && d < bd)
        {
            bd = d;
            best = i;
        }
    }
    return (ph_u16) (best + 1);
}

void hy_selftest (void (*marked) (ph_u8 n, const char *name),
        void (*stepped) (ph_u8 events), void (*entered) (void))
{
    ph_u16 i, cur;
    ph_i16 x, y;
    ph_u8 t;

    mark_fn = marked;
    step_fn = stepped;
    mark_n = 0;

    /* 1: the new game leaves Sol (the system's program is to come) */
    uqm_new_game ();
    /* the Starbase visited: else the Slylandro come at once (100%) */
    SET_GAME_STATE (STARBASE_AVAILABLE, 1);
    g_uqm.cur_star = hy_find_star (SOL_X, SOL_Y, 1, 1);
    g_uqm.hyper_entry = HYPER_APPEAR;
    hy_enter ();
    if (entered)
        entered ();
    run (40, 0);
    mark ("sol");

    /* 2: the autopilot to the nearest star (once: HY_ONESEG's profiles
     * repeat the test) */
    {
        static ph_u16 near_sol;
        if (!near_sol)
            near_sol = nearest_sol ();
        cur = near_sol;
    }
    hy_star_at (cur, &x, &y, &t);
    g_uqm.autopilot_x = x;
    g_uqm.autopilot_y = y;
    run (3000, 0);
    mark ("to_star");

    /* 3: out of it; by hand */
    hy_return ();
    if (entered)
        entered ();
    run (40, 0);
    for (i = 0; i < 160; ++i)
        step ((ph_u8) (B64_THRUST | ((i & 32) ? B64_LEFT : 0)));
    run (60, B64_RIGHT);
    mark ("manual");

    /* 4: the menu: the program is left and comes back */
    for (i = 0; i < 20; ++i)
        if (step (B64_THRUST | B64_WEAPON) & HE_MENU)
            break;
    hy_save ();
    hy_enter ();
    if (entered)
        entered ();
    run (50, B64_THRUST);
    mark ("menu");

    /* 5: at the Spathi's centre, still: an encounter finds the flagship */
    g_uqm.log_x = UNIVERSE_TO_LOGX (g_uqm.fleet[SPATHI_SHIP].loc_x);
    g_uqm.log_y = UNIVERSE_TO_LOGY (g_uqm.fleet[SPATHI_SHIP].loc_y);
    ph_velocity_zero (&g_uqm.velocity);
    g_uqm.hyper_entry = HYPER_APPEAR;
    hy_enter ();
    if (entered)
        entered ();
    wait_globe (6000);
    run (3000, 0);
    mark ("spathi");

    /* 6: in peace: the globe forms again, and goes (ONE_SHOT) */
    hy_return ();
    if (entered)
        entered ();
    run (200, 0);
    mark ("reform");

    /* 7: a portal opened by hand (the Portal Spawner's PORTAL_COUNTER),
     * flying: away from the Spathi (the other encounter may have met the
     * flagship again), near Sol, where no sphere reaches yet */
    if (g_hy.ship.mode == HM_GONE)
        hy_return ();
    g_uqm.n_enc = 0;
    g_uqm.log_x = UNIVERSE_TO_LOGX (1750);
    g_uqm.log_y = UNIVERSE_TO_LOGY (1540);
    ph_velocity_zero (&g_uqm.velocity);
    g_uqm.hyper_entry = HYPER_APPEAR;
    hy_enter ();
    if (entered)
        entered ();
    run (20, B64_THRUST);
    SET_GAME_STATE (PORTAL_COUNTER, 1);
    run (200, B64_THRUST);
    mark ("portal");

    /* 8: in QuasiSpace, to a portal and out of it */
    hy_return ();
    if (entered)
        entered ();
    run (40, 0);
    hy_star_at (CUR_QUASI + 0, &x, &y, &t);
    g_uqm.autopilot_x = x;
    g_uqm.autopilot_y = y;
    run (3000, 0);
    hy_return ();
    if (entered)
        entered ();
    run (40, 0);
    mark ("quasi_out");
}
