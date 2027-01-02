/*
 *  ilwrath.c - Ilwrath Avenger (race64.h), from UQM ilwrath/ilwrath.c
 *  (GPL).
 *
 *  Weapon: hellfire: a short flame (speed 25 plus the ship's velocity,
 *  life 8, damage 1).
 *  Special: the cloak (b64_ship.cloaked): the ship is not drawn until
 *  it fires (weapons64.c weapons64_postprocess).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#ifdef UQM_CAMP
#include "../res64.h"
#endif

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *ship = B64_EL (&g_battle, s->elem);
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    ph_i16 dx, dy;
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->color = C_ORANGE;
    ph_velocity_get_current (&ship->vel, &dx, &dy);
    ph_velocity_delta (&w->vel, dx, dy);
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (s->cloaked)
        return 0;
    s->cloaked = 1;
    return 1;
}

/* ilwrath_intelligence, simplified: always closing in (the flame is
 * short); cloak when far, except in UQM64's battles with the Ilwrath
 * the probe called (IN_ENCOUNTER and PROBE_ILWRATH_ENCOUNTER: COMM's
 * RBF_NO_CLOAK; their cloak broken, as they say) */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    if (ai_pd >= AI_PLANET_DANGER && ai_err < OCTANT)
        in |= B64_THRUST;
    if (ai_ds > 120 && !B64_SHIP (&g_battle, side)->cloaked
#ifdef UQM_CAMP
            && !(g_res.u.camp.flags & RBF_NO_CLOAK)
#endif
            )
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty05.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_ilwrath =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_05, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
