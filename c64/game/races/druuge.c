/*
 *  druuge.c - Druuge Mauler (race64.h), from UQM druuge/druuge.c (GPL).
 *
 *  Weapon: a heavy cannon shot (speed 120, life 20, damage 6, 4 hits).
 *  Firing kicks the Mauler backwards, a hit kicks the target along the
 *  shot's path (RECOIL_VELOCITY 6 px, at most 24 px per frame).
 *  Special: burn one crew member for 16 energy (not the last one, not
 *  with a full battery).  The table's special cost is 0: UQM's
 *  SPECIAL_ENERGY_COST 16 is what it gains.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define RECOIL_VELOCITY     WORLD_TO_VELOCITY (DISPLAY_TO_WORLD (6))
#define MAX_RECOIL_VELOCITY (RECOIL_VELOCITY * 4)
#define ENERGY_GAIN         16

/* add RECOIL_VELOCITY at angle to e's velocity, at most MAX_RECOIL */
static void recoil (b64_element *e, ph_u8 angle)
{
    ph_i16 dx, dy;
    ph_velocity_delta (&e->vel, ph_cosine (angle, RECOIL_VELOCITY),
            ph_sine (angle, RECOIL_VELOCITY));
    ph_velocity_get_current (&e->vel, &dx, &dy);
    if (ph_velocity_squared (dx, dy)
            > (ph_u32) MAX_RECOIL_VELOCITY * MAX_RECOIL_VELOCITY)
    {
        angle = ph_arctan (dx, dy);
        ph_velocity_set_components (&e->vel,
                ph_cosine (angle, MAX_RECOIL_VELOCITY),
                ph_sine (angle, MAX_RECOIL_VELOCITY));
    }
}

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    ph_u8 angle = FACING_TO_ANGLE (s->facing);
    b64_element *w = b64_spawn (side, angle, d->w_offset, d->w_speed,
            d->w_life);
    if (w == NULL)
        return 0;
    w->shape = SH_BIG;
    w->color = C_LTRED;
    /* druuge_postprocess: the recoil */
    s->status &= (ph_u8) ~SS_AT_MAX;
    recoil (B64_EL (&g_battle, s->elem), (ph_u8) (angle + HALF_CIRCLE));
    return 1;
}

/* cannon_collision: the target ship is kicked along the shot's path */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    if (t->type == EL_SHIP && B64_SHIP (&g_battle, t->side)->crew)
    {
        B64_SHIP (&g_battle, t->side)->status &=
                (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
        recoil (t, w->angle);
    }
    return 0;                               /* and the normal hit */
}

/* druuge_preprocess: crew into energy */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 e;
    if (s->crew <= 1 || s->energy >= s->d->max_energy)
        return 0;
    --s->crew;
    e = (ph_u8) (s->energy + ENERGY_GAIN);
    s->energy = e > s->d->max_energy ? s->d->max_energy : e;
    return 1;
}

/* druuge_intelligence, reduced: burn crew when the battery can't fire
 * and the enemy is near */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~B64_SPECIAL;
    if (s->energy < s->d->weapon_cost && s->crew > 4 && ai_ds < 300)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty11.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_druuge =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, hit, NULL, NULL, ai, ditty_11, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
