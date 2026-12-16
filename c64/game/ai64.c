/*
 *  ai64.c - computer control for MELEE64 (see ai64.h).
 *
 *  Strict C89.  Integer only, 16-bit where possible (runs every frame for
 *  up to two ships on a 1 MHz 6502).
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "ai64.h"
#include "race64.h"
#include <stddef.h>

/* UQM display px (reduction 0) */
#define PLANET_DANGER   AI_PLANET_DANGER

/* steer toward angle `want` (UQM TurnShip) */
#ifndef __CC65__                    /* C64: in b64_ai_input */
static ph_u8 turn_to (ph_u8 facing_angle, ph_u8 want)
{
    ph_u8 delta = NORMALIZE_ANGLE (want - facing_angle);
    if (delta <= 2 || delta >= FULL_CIRCLE - 2)
        return 0;
    return (ph_u8) (delta < HALF_CIRCLE ? B64_RIGHT : B64_LEFT);
}
#endif

/* weapon reach in UQM px: w_range, else speed * life / 4 */
static ph_u16 weapon_reach (const b64_ship_desc *d)
{
    if (d->w_range)
        return d->w_range;
    return (ph_u16) (((ph_u16) d->w_speed * d->w_life) >> ONE_SHIFT);
}

/* ARCTAN of the last b64_dist delta (b64_ddx, b64_ddy) led by k frames
 * of t's velocity.  C64: math_c64.s */
ph_u8 b64_aim (const b64_element *t, ph_u8 k);
#ifndef __CC65__
ph_u8 b64_aim (const b64_element *t, ph_u8 k)
{
    ph_i16 vx, vy;
    ph_velocity_get_current (&t->vel, &vx, &vy);
    return ph_arctan ((ph_i16) (b64_ddx + VELOCITY_TO_WORLD (vx) * k),
            (ph_i16) (b64_ddy + VELOCITY_TO_WORLD (vy) * k));
}
#endif

/* weapon reach per side, for the ship type last seen (ai_reach fills
 * the cache) */
const b64_ship_desc *g_reach_d[2];
ph_u16 g_reach[2];

void ai_reach (ph_u8 side)
{
    const b64_ship_desc *d = B64_SHIP (&g_battle, side)->d;
    g_reach_d[side] = d;
    g_reach[side] = weapon_reach (d);
}

/* the race's ai hook (every race has one or none) */
ph_u8 ai_race (ph_u8 in)
{
    const b64_race_ops *ops = RACE_OPS (ai_side);
    if (ops != NULL && ops->ai != NULL)
        in = ops->ai (ai_side, in);
    return in;
}

/* C64: math_c64.s */
#ifdef __CC65__
typedef char ai_chk_pd[1 / !(PLANET_DANGER - 110)];
#else
ph_u8 ai_side, ai_err;
ph_u16 ai_ds, ai_thr, ai_pd;

ph_u8 b64_ai_input (b64_battle *b, int side, b64_ai_rating rating)
{
    b64_ship *s = B64_SHIP (b, side);
    b64_ship *o = B64_SHIP (b, side ^ 1);
    const b64_ship_desc *d;
    b64_element *me, *en, *pl;
    ph_i16 dx, dy;
    ph_u16 dist, pdist, reach;
    ph_u8 in = 0, face, want, aim_err, margin;
    ph_u16 threat = 0xFFFF;

    if (!s->active || s->boom || s->hyper)
        return 0;
    d = s->d;
    me = B64_EL (b, s->elem);
    face = FACING_TO_ANGLE (s->facing);
    margin = (ph_u8) (rating == AI_AWESOME ? 2 : 4);

    /* --- planet avoidance (UQM: GRAVITY_MASS concern, AVOID) --- */
    pl = B64_EL (b, b->planet);
    pdist = b64_dist (me, pl);
    dx = b64_ddx;
    dy = b64_ddy;
    if (pdist < PLANET_DANGER)
    {
        ph_u8 away = NORMALIZE_ANGLE (ph_arctan (dx, dy) + HALF_CIRCLE);
        /* turn away and burn if we're heading in */
        in = turn_to (face, away);
        if (NORMALIZE_ANGLE (away - face + OCTANT) < QUADRANT)
            in |= B64_THRUST;
        if (pdist < 50)
            return in;
    }

    /* --- nearest enemy weapon (UQM: ENEMY_WEAPON concern), measured
     * on the 8-bit display grid (1 display px = 4 UQM px).  Scans the
     * previous step's collision candidate list (battle64.c: byte arrays,
     * cheap on the 6502); shots fired in that step show up next time. --- */
    {
        ph_u8 best;
        b64_thr_x = me->px;
        b64_thr_y = me->py;
        best = b64_threat ((ph_u8) side);
        threat = best == 0xFF ? 0xFFFF : (ph_u16) best << 2;
    }

    if (!o->active || o->boom || o->hyper)
        return in;
    en = B64_EL (b, o->elem);
    dist = b64_dist (me, en);
    if (d != g_reach_d[side])
        ai_reach ((ph_u8) side);
    reach = g_reach[side];

    /* AWESOME leads the target by its velocity */
    want = b64_aim (en, rating == AI_AWESOME ? (ph_u8) (dist >> 5) : 0);
    if (want == FULL_CIRCLE)
        want = face;

    if (!(in & (B64_LEFT | B64_RIGHT)))
        in |= turn_to (face, want);

    aim_err = NORMALIZE_ANGLE (want - face);
    if (aim_err > HALF_CIRCLE)
        aim_err = (ph_u8) (FULL_CIRCLE - aim_err);

    /* thrust: close in when out of reach, keep some distance otherwise
     * (UQM Pursue / Entice) */
    if (pdist >= PLANET_DANGER && aim_err < OCTANT && dist > reach)
        in |= B64_THRUST;

    /* fire (UQM ship_weapons: only when the shot can connect) */
    if (aim_err <= margin && dist <= reach + (reach >> 2))
        in |= B64_WEAPON;

    /* the race's intelligence function (race64.h ai hook): specials,
     * and changes to the general rules above */
    ai_side = (ph_u8) side;
    ai_err = aim_err;
    ai_ds = dist;
    ai_thr = threat;
    ai_pd = pdist;
    in = ai_race (in);

    return in;
}
#endif
