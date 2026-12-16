/*
 *  arilou.c - Arilou Skiff (race64.h), from UQM arilou/arilou.c (GPL).
 *
 *  Weapon: an auto-aiming laser: it hits the enemy anywhere within 109
 *  UQM px (damage 1), else it fires straight ahead.
 *  Special: the hyperjump: gone for HYPER_LIFE frames (b64_ship.hyper:
 *  intangible), then back at a random free spot (battle64.c hyper_tick).
 *  Its inertialess flight is generic physics: DF_INERTIALESS in its
 *  ship table row (ships64.h, battle64.c b64_inertialess).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define HYPER_LIFE          5

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *ship = B64_EL (&g_battle, s->elem);
    b64_element *t = b64_enemy (side);
    ph_u8 angle = FACING_TO_ANGLE (s->facing);
    ph_i16 range = (ph_i16) DISPLAY_TO_WORLD (d->w_range);
    if (t != NULL && b64_dist (ship, t) <= d->w_range)
    {
        b64_add_line (ship, t->x, t->y, C_LTGREEN);
        b64_damage_ship (&g_battle, side ^ 1, d->w_damage);
    }
    else
        b64_add_line (ship,
                (ph_i16) (ship->x + ph_cosine (angle, range)),
                (ph_i16) (ship->y + ph_sine (angle, range)), C_LTGREEN);
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    B64_SHIP (&g_battle, side)->hyper = HYPER_LIFE;
    return 1;
}

/* arilou_intelligence, simplified: the laser whenever the enemy is in
 * range (it aims itself); jump away from close shots and the planet */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_WEAPON;
    if (ai_ds <= B64_SHIP (&g_battle, side)->d->w_range)
        in |= B64_WEAPON;
    if (ai_thr < 25 || ai_pd < 40)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty02.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_arilou =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_02, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
