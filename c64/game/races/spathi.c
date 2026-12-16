/*
 *  spathi.c - Spathi Eluder (race64.h), from UQM spathi/spathi.c (GPL).
 *
 *  Weapon: a gun shot straight ahead (speed 120, life 10, damage 1).
 *  Special: the B.U.T.T. (Backwards Utilizing Tracking Torpedo): fired
 *  backwards, speed 32, life 30, damage 2, turning toward the enemy
 *  every frame (EF_HOMING).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define BUTT_SPEED          DISPLAY_TO_WORLD (8)
#define BUTT_LIFE           30
#define BUTT_DAMAGE         2
#define BUTT_OFFSET         (20 + 4)        /* UQM display px */

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->color = C_YELLOW;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *w = b64_spawn (side,
            (ph_u8) (FACING_TO_ANGLE (s->facing) + HALF_CIRCLE),
            BUTT_OFFSET, BUTT_SPEED, BUTT_LIFE);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE | EF_HOMING;
    w->track_reset = 1;
    w->damage = BUTT_DAMAGE;
    w->hit_points = 1;
    w->shape = SH_BIG;
    w->color = C_YELLOW;
    return 1;
}

/* spathi_intelligence, simplified: the torpedo when the enemy is near
 * and not ahead */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    if (ai_err > QUADRANT + OCTANT && ai_ds < 160)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty01.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_spathi =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_01, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
