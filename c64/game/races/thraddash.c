/*
 *  thraddash.c - Thraddash Torch (race64.h), from UQM thradd/thradd.c
 *  (GPL).
 *
 *  Weapon: a horn straight ahead (speed 120, life 15, damage 1, 2 hits).
 *  Special (held, 1 energy per frame): afterburner, thrust 12 up to 72
 *  instead of 7 / 28, leaving burning napalm behind (damage 2, 48
 *  frames).  Released at top speed the ship drifts back down to its
 *  normal maximum (SHIP_BEYOND_MAX_SPEED).
 *  Reduced: UQM drops napalm every frame; with the port's 32 elements it
 *  drops one every 4th frame.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define SPECIAL_THRUST_INCREMENT 12
#define SPECIAL_MAX_THRUST       72
#define NAPALM_DAMAGE            2
#define NAPALM_LIFE              48
#define NAPALM_EVERY             4

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_ship_desc *d = &g_battle.sd[side];
    ph_u8 inc, maxt;
    b64_element *n;

    if (!(in & B64_SPECIAL))
    {
        if ((s->prev_input & B64_SPECIAL) && (s->status & SS_AT_MAX))
            s->status |= SS_BEYOND_MAX;
        return in;
    }
    if (s->energy == 0)
        return in;
    --s->energy;
    if (!(s->prev_input & B64_SPECIAL))
        s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
    if (s->thrust_wait == 0)
        ++s->thrust_wait;
    inc = d->thrust_inc;
    maxt = d->max_thrust;
    d->thrust_inc = SPECIAL_THRUST_INCREMENT;
    d->max_thrust = SPECIAL_MAX_THRUST;
    s->status = (ph_u8) ((s->status
            & ~(SS_AT_MAX | SS_BEYOND_MAX | SS_IN_GRAVITY)) | b64_thrust (s));
    d->thrust_inc = inc;
    d->max_thrust = maxt;

    /* napalm where the ship is */
    if ((g_battle.frame & (NAPALM_EVERY - 1)) == 0)
    {
        n = b64_spawn (side, 0, 0, 0, NAPALM_LIFE);
        if (n != NULL)
        {
            n->flags = EF_FINITE;
            n->damage = NAPALM_DAMAGE;
            n->hit_points = 1;
            n->shape = SH_BIG;
            n->color = C_ORANGE;
        }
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
    w->flags = EF_FINITE;
    w->color = C_LTRED;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* thraddash_intelligence, reduced: burn toward a far enemy when lined
 * up, or away from close enemy weapons */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_thr < 50 || (ai_ds > 200 && ai_err < 8 && s->energy >= 6))
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty20.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_thraddash =
{
    NULL, NULL, pre, fire, special, NULL, NULL, NULL, NULL, NULL, ai, ditty_20, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
