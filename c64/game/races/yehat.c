/*
 *  yehat.c - Yehat Terminator (race64.h), from UQM yehat/yehat.c (GPL).
 *
 *  Weapon: twin guns: two shots (speed 80, life 10, damage 1), 8 UQM px
 *  left and right of the nose.
 *  Special: the force shield: no damage for SHIELD_LIFE frames
 *  (b64_ship.shield, battle64.c b64_damage_ship).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define SHIELD_LIFE         10

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    ph_u8 angle = FACING_TO_ANGLE (s->facing), n = 0;
    ph_i16 sx = ph_cosine ((ph_u8) (angle + QUADRANT), DISPLAY_TO_WORLD (8));
    ph_i16 sy = ph_sine ((ph_u8) (angle + QUADRANT), DISPLAY_TO_WORLD (8));
    b64_element *w;
    w = b64_spawn (side, angle, d->w_offset, d->w_speed, d->w_life);
    if (w != NULL)
    {
        b64_place (w, (ph_i16) (w->x + sx), (ph_i16) (w->y + sy));
        w->flags = EF_FINITE;
        w->color = C_CYAN;
        ++n;
    }
    w = b64_spawn (side, angle, d->w_offset, d->w_speed, d->w_life);
    if (w != NULL)
    {
        b64_place (w, (ph_i16) (w->x - sx), (ph_i16) (w->y - sy));
        w->flags = EF_FINITE;
        w->color = C_CYAN;
        ++n;
    }
    return n;
}

static ph_u8 special (ph_u8 side)
{
    B64_SHIP (&g_battle, side)->shield = SHIELD_LIFE;
    return 1;
}

/* yehat_intelligence, simplified: the shield when a shot comes close */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    if (ai_thr < 30)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty03.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_yehat =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_03, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
