/*
 *  shofixti.c - Shofixti Scout (race64.h), from UQM shofixti/shofixti.c
 *  (GPL).
 *
 *  Weapon: a dart straight ahead (speed 96, life 10, damage 1).
 *  Special: the Glory device, armed by three presses (b64_ship.glory,
 *  shown on the status panel): the Scout blows up, damaging every ship
 *  within DESTRUCT_RANGE (up to 18 crew, less with distance) and
 *  destroying every shot, fighter and asteroid there.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"

#define DESTRUCT_RANGE      180             /* UQM display px */
#define MAX_DESTRUCTION     (DESTRUCT_RANGE / 10)

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->shape = SH_SMALL;
    w->color = C_YELLOW;
    return 1;
}

static void glory_device (ph_u8 side)
{
    b64_battle *b = &g_battle;
    b64_ship *s = B64_SHIP (b, side);
    b64_element *me = B64_EL (b, s->elem);
    ph_u8 i;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        b64_element *e = B64_EL (b, i);
        ph_u16 dist;
        if (e == me || e->type == EL_FREE || e->type == EL_PLANET
                || e->type == EL_BLAST)
            continue;
        dist = b64_dist (me, e);
        if (dist > DESTRUCT_RANGE)
            continue;
        if (e->type == EL_SHIP)
            b64_damage_ship (b, e->side, (ph_u8) ((MAX_DESTRUCTION
                    * (DESTRUCT_RANGE - dist)) / DESTRUCT_RANGE + 1));
        else
        {
            if (e->type == EL_ASTEROID || e->type == EL_FIGHTER)
                weapons64_spawn_blast (b, e->x, e->y);
            e->type = EL_FREE;
        }
    }
    s->shield = 0;
    b64_damage_ship (b, side, s->crew);
}

/* one press per new push of the button; the third one blows up */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (!wp_pressed)
        return 0;
    if (++s->glory >= 3)
        glory_device (side);
    return 1;
}

/* shofixti_intelligence, simplified: always closing in; the Glory
 * device (pressed on every other frame) when the enemy is close */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    if (ai_pd >= AI_PLANET_DANGER && ai_err < OCTANT)
        in |= B64_THRUST;
    if (ai_ds < 70 && (g_battle.frame & 1))
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty04.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_shofixti =
{
    NULL, NULL, NULL, fire, special, NULL, NULL, NULL, NULL, NULL, ai,
    ditty_04, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
