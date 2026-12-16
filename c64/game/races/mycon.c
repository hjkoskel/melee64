/*
 *  mycon.c - Mycon Podship (race64.h), from UQM mycon/mycon.c (GPL).
 *
 *  Weapon: a plasmoid (speed 32, life 143) that turns toward the enemy
 *  every other frame (EF_HOMING) and whose damage fades from 10 to 1
 *  with age (EF_FADE: weapons64.c).
 *  Special: regeneration: a full battery (40) for 4 crew.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define REGENERATION_AMOUNT 4

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE | EF_HOMING | EF_FADE;
    w->track_reset = d->w_track;
    w->track_wait = d->w_track;
    w->radius = 3;
    w->shape = SH_PLASMA;
    w->color = C_LTRED;
    return 1;
}

/* the special costs the whole battery: it is used only when full, and
 * the cost (special_cost) equals the battery (max_energy) */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    if (s->energy < d->max_energy || s->crew >= d->max_crew)
        return 0;
    s->crew = (ph_u8) (s->crew + REGENERATION_AMOUNT);
    if (s->crew > d->max_crew)
        s->crew = d->max_crew;
    return 1;
}

/* mycon_intelligence, simplified: regenerate with a full battery when
 * all 4 crew fit */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    if (s->crew + REGENERATION_AMOUNT <= s->d->max_crew
            && s->energy == s->d->max_energy)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty06.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_mycon =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_06, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
