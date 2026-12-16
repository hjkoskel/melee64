/*
 *  supox.c - Supox Blade (race64.h), from UQM supox/supox.c (GPL).
 *
 *  Weapon: a glob straight ahead (speed 120, life 10, damage 1).
 *  Special (held, no energy): thrust and the turn buttons push the ship
 *  backwards / sideways (and diagonally back) without turning it
 *  (supox_preprocess: inertial_thrust with a facing turned by 180 / 90 /
 *  135 degrees, and the normal turn / thrust held off for the frame).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_s8 add = 0;
    if (!(in & B64_SPECIAL))
        return in;
    if (in & B64_THRUST)
    {
        if (s->thrust_wait == 0)
            ++s->thrust_wait;
        add = 8;                            /* HALF_CIRCLE */
    }
    if (in & (B64_LEFT | B64_RIGHT))
    {
        if (s->turn_wait == 0)
            ++s->turn_wait;
        if (in & B64_LEFT)
            add = (ph_s8) (add ? add + 2 : -4); /* back-left / left */
        else
            add = (ph_s8) (add ? add - 2 : 4);  /* back-right / right */
    }
    if (add)
    {
        ph_u8 facing = s->facing;
        s->facing = NORMALIZE_FACING (facing + add);
        s->status = (ph_u8) ((s->status
                & ~(SS_AT_MAX | SS_BEYOND_MAX | SS_IN_GRAVITY))
                | b64_thrust (s));
        s->facing = facing;
    }
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship_desc *d = B64_SHIP (&g_battle, side)->d;
    b64_element *w = b64_spawn (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;                   /* plain shot */
    w->color = C_LTGREEN;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* supox_intelligence, reduced: dodge sideways from close enemy weapons */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_thr < 60 && B64_SHIP (&g_battle, side)->turn_wait == 0)
    {
        in = (ph_u8) ((in & ~(B64_THRUST | B64_LEFT | B64_RIGHT))
                | B64_SPECIAL
                | ((b64_rand (&g_battle) & 1) ? B64_LEFT : B64_RIGHT));
    }
    AI_LOOSE_FIRE (in, side, 4);        /* host trials: 32 -> 44 in 120 */
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty18.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_supox =
{
    NULL, NULL, pre, fire, special, NULL, NULL, NULL, NULL, NULL, ai, ditty_18, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
