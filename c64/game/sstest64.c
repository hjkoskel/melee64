/*
 *  sstest64.c - interplanetary flight's check (sstest64.h).
 *
 *  The pilot: turn toward the target, thrust when facing it (UQM's
 *  turn wait and inertia do the rest); a wrong planet's inner view is
 *  left the way the flagship came.  Each special system's world is the
 *  one its generator acts on (planets/generate/gen*.c's matchWorld);
 *  a world the system lacks falls back to planet 0, the planet itself.
 *
 *  Strict C89.
 */

#include "sstest64.h"
#include "sstarget64.h"
#include "ssr64.h"
#include "data/ssstar64.h"

#define MAX_FRAMES 6000

/* SS_VISITS=n (a timing build): the first n systems only */
#ifndef SS_VISITS
#define SS_VISITS SS_STARS
#endif

static ss_mark_fn mark_fn;
static void (*step_fn) (ph_u8 ev);
static ph_u16 mark_n, frames;

/* SS_DBG=i (a debugging build): visit i marked every 8 frames, the
 * check ending after it */
#ifdef SS_DBG
static ph_u8 dbg_on;
#ifndef SS_DBG_FROM
#define SS_DBG_FROM 0
#endif
#endif


/* ss_enter: its code where the drawing was (SOLARSYS's ENTRY, prg.cfg)
 * loaded again first, the view drawn again after */
#ifdef __CC65__
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
#endif

static void
enter (void)
{
#ifdef __CC65__
    ph_u8 d011 = (ph_u8) (*(volatile ph_u8 *) 0xD011 & 0x7F);  /* (bit 7:
                                         * the beam's line; written, the
                                         * raster IRQ's: main_solarsys.c) */

    *(volatile ph_u8 *) 0xD011 = (ph_u8) (d011 & ~0x10);
    while (disk_load ("ssent", 0) != 0)
        *(volatile ph_u8 *) 0xD020 = 2;
    *(volatile ph_u8 *) 0xD020 = 0;
    *(volatile ph_u8 *) 0xD011 = d011;
#endif
    ss_enter ();
    ssr_invalidate ();
}

static void
mark (const char *name, ph_u16 osum)
{
    mark_fn (mark_n++, name, (ph_u16) (g_uqm.cur_star - 1), frames,
            ss_checksum (), osum);
}
#ifdef __CC65__
/* (the names are the host's: the C64 records the sums alone) */
#define mark(name, osum) mark ((const char *) 0, osum)
#endif

static ph_u8
step (ph_u8 input)
{
    ph_u8 ev;

#if defined (SS_RCHK) && defined (__CC65__)
    rchk_step_t0 ();                /* (the step's time: from here) */
#endif
    ev = ss_step (input);
    ++frames;
    if (ev & SE_MEET)
        ss_encounter_end ();        /* (as the player's flight) */
#ifdef SS_DBG
    if (dbg_on && frames >= SS_DBG_FROM && frames < SS_DBG_FROM + 40)
        mark ("dbg", 0);
#endif
    if (step_fn)
        step_fn (ev);
    return ev;
}

/* the controls toward (tx, ty), display */
static ph_u8
steer (ph_i16 tx, ph_i16 ty, ph_u8 thrust)
{
    ph_u8 want, diff;

    want = (ph_u8) NORMALIZE_FACING (ANGLE_TO_FACING (
            ARCTAN ((ph_i16) (tx - g_uqm.ship_x),
                    (ph_i16) (ty - g_uqm.ship_y))));
    diff = (ph_u8) NORMALIZE_FACING (want - g_ss.facing);
    if (diff == 0)
        return thrust ? SS_THRUST : 0;
    return diff < 8 ? SS_RIGHT : SS_LEFT;
}

/* away from the view's centre: out of it */
static ph_u8
steer_out (void)
{
    return steer ((ph_i16) (g_uqm.ship_x * 2 - (SS_W >> 1)),
            (ph_i16) (g_uqm.ship_y * 2 - (SS_H >> 1)), 1);
}

/* fly out of an inner view */
static ph_u8
leave_inner (void)
{
    ph_u16 n = MAX_FRAMES;

    while (n-- && g_ss.inner)
        if (step (steer_out ()) & SE_LEAVE)
            return 0;
    return !g_ss.inner;
}

/* special star i's system, as HYPER sets it (uqm_set_star; the name
 * left out: the C64's check has no names) */
static void
set_star (ph_u8 i)
{
    g_uqm.cur_star = (ph_u16) (ss_star_k[i] + 1);
    g_uqm.star = ss_star[i];
    g_uqm.star_rainbow = ss_star_rb[i];
    g_uqm.star_pre[0] = g_uqm.star_name[0] = 0;
}

static void
visit (ph_u8 i)
{
    ph_u8 index = ss_star[i].index, p, m, ev, tries;
    ph_u16 n;

    set_star (i);
    g_uqm.ship_facing = 0;
    g_uqm.ip_planet = g_uqm.in_orbit = 0;
    g_uqm.activity = IN_INTERPLANETARY | START_INTERPLANETARY;
    ph_velocity_zero (&g_uqm.velocity);
    frames = 0;
    enter ();
    mark ("enter", 0);

    ss_target (index, &p, &m);

    /* into the planet's inner view */
    for (tries = 0, n = MAX_FRAMES; n--; )
    {
        if (g_ss.inner)
        {
            if (g_ss.orbital == &g_sys.planet[p])
                break;
            if (++tries > 8 || !leave_inner ())
            {
                mark ("lost", 0);
                return;
            }
            continue;
        }
        step (steer (g_ss.planet[p].x, g_ss.planet[p].y, 1));
    }
    if (!g_ss.inner)
    {
        mark ("no inner", 0);
        return;
    }
    mark ("inner", 0);

    /* into orbit */
    for (n = MAX_FRAMES; n--; )
    {
        ph_i16 tx = SS_W >> 1, ty = SS_H >> 1;
        if (m != MATCH_PLANET && g_sys.planet[p].NumPlanets > m)
        {
            tx = g_ss.moon[m].x;
            ty = g_ss.moon[m].y;
        }
        ev = step (steer (tx, ty, 1));
        if ((ev & SE_ORBIT) || !g_ss.inner)
            break;
    }
    if (!g_ss.in_orbit)
    {
        mark ("no orbit", 0);
        return;
    }
    /* the orbit is the ORBIT program's (game/ortest64.c checks it):
     * SOLARSYS starts again after it, the flagship where it was */
    mark ("orbit", g_uqm.in_orbit);
    g_uqm.in_orbit = 0;
    enter ();
    mark ("left orbit", 0);

    if (!leave_inner ())
    {
        mark ("stuck", 0);
        return;
    }
    for (n = MAX_FRAMES; n--; )
        if (step (steer_out ()) & SE_LEAVE)
        {
            mark ("leave", 0);
            return;
        }
    mark ("no exit", 0);
}

void
ss_selftest (ss_mark_fn marked, void (*stepped) (ph_u8 ev))
{
    ph_u8 i;

    mark_fn = marked;
    step_fn = stepped;
    mark_n = 0;
    for (i = 0; i < SS_VISITS; ++i)
    {
#ifdef SS_DBG
        dbg_on = i == SS_DBG;
        visit (i);
        if (dbg_on)
            return;
#else
        visit (i);
#endif
    }

    /* Sol again: by hand, turning and drifting */
    for (i = 0; ss_star[i].index != SOL_DEFINED; ++i)
        ;
    set_star (i);
    g_uqm.ship_facing = 0;
    g_uqm.ip_planet = 0;
    g_uqm.activity = IN_INTERPLANETARY | START_INTERPLANETARY;
    frames = 0;
    enter ();
    for (i = 0; i < 40; ++i)
        step (SS_LEFT | SS_THRUST);
    for (i = 0; i < 100; ++i)
        step (0);
    mark ("drift", 0);
}
