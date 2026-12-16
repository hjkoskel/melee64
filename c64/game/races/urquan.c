/*
 *  urquan.c - Ur-Quan Dreadnought (race64.h), from UQM urquan/urquan.c
 *  (GPL).
 *
 *  Weapon: a fusion blast straight ahead (speed 80, life 20, damage 6).
 *  Special: two fighters (one with only 2 crew left), each taking one
 *  crew member, launched backwards.  They fly and fire by themselves
 *  (EL_FIGHTER: weapons64.h; the fast loop is the engine's) and bring
 *  the crew back when they dock.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->shape = SH_BIG;
    w->color = C_LTGREEN;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 n = (ph_u8) (s->crew > 2 ? 2 : 1), k;
    if (s->crew <= 1)
        return 0;
    for (k = 0; k < n; ++k)
    {
        ph_u8 a = (ph_u8) (FACING_TO_ANGLE (s->facing) + HALF_CIRCLE
                + (k ? 4 : -4));
        b64_element *f = b64_spawn (side, a, 32, FIGHTER_SPEED,
                FIGHTER_LIFE);
        if (f == NULL)
            break;
        f->type = EL_FIGHTER;
        f->flags = EF_FINITE;
        f->damage = 0;
        f->hit_points = 1;
        f->radius = 2;
        f->mass = 0;
        f->shape = SH_FIGHTER;
        f->color = C_GREEN;
        --s->crew;
    }
    return 1;
}

/* urquan_intelligence, simplified: fighters when the enemy is within
 * reach and the ship can spare crew and energy */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    if (ai_ds < 300 && s->crew > 6 && s->energy >= s->d->max_energy / 2)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty07.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_urquan =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_07, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
