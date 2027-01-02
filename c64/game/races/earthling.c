/*
 *  earthling.c - Earthling Cruiser (race64.h), from UQM human/human.c
 *  (GPL).
 *
 *  Weapon: a nuke (speed 40, growing 1 UQM px per frame to 80, life 60,
 *  damage 4) that turns one facing toward the enemy every 3 frames
 *  (EF_HOMING, EF_ACCEL: weapons64.c).
 *  Special: the point-defence laser: every enemy shot or fighter within
 *  100 UQM px is shot down.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"

#define HUMAN_LASER_RANGE   100             /* UQM display px */

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE | EF_HOMING | EF_ACCEL;
    w->track_reset = d->w_track;
    w->track_wait = d->w_track;
    w->shape = SH_BIG;
    w->color = C_WHITE;
    return 1;
}

/* point defence: 1 = something was shot down (pays the energy) */
static ph_u8 special (ph_u8 side)
{
    b64_battle *b = &g_battle;
    b64_element *ship = B64_EL (b, B64_SHIP (b, side)->elem);
    b64_element *e, *end = b->el + B64_MAX_ELEMENTS;
    ph_u8 hit = 0;
    for (e = b->el; e != end; ++e)
    {
        if ((e->type != EL_WEAPON && e->type != EL_FIGHTER)
                || e->side == side)
            continue;
#ifdef B64_CAMPAIGN
        /* the Sa-Matra's parts that last (its body, gate, generators:
         * no shots; UQM's laser does 1 point of damage, which the body
         * and gate ignore) */
        if (!(e->flags & EF_FINITE)
                && B64_SHIP (b, e->side)->type == B64_SAMATRA)
            continue;
#endif
        if (b64_dist (ship, e) <= HUMAN_LASER_RANGE)
        {
            b64_add_line (ship, e->x, e->y, C_WHITE);
            weapons64_spawn_blast (b, e->x, e->y);
            e->type = EL_FREE;
            hit = 1;
        }
    }
    return hit;
}

/* human_intelligence, simplified: the laser when a shot comes close */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    if (ai_thr < 90)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty00.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_earthling =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_00, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
