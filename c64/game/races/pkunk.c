/*
 *  pkunk.c - Pkunk Fury (race64.h), from UQM pkunk/pkunk.c (GPL).
 *
 *  Weapon: three shots, ahead and to both sides (speed 96, life 5,
 *  damage 1), carrying the ship's own velocity.
 *  Special: insults.  While held, +2 energy every 16 frames up to full
 *  (the table cost is 0: UQM's SPECIAL_ENERGY_COST 2 is the gain).
 *  Reincarnation: each time the Fury enters (or is reborn) it has a
 *  50% chance of being reborn when killed, with full crew and battery,
 *  at a random place away from the planet and facing anywhere, with
 *  its rebirth sound (pkunk_preprocess / intercept_pkunk_death /
 *  new_pkunk).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"

#define INSULT_GAIN 2
#define R_PHOENIX   0                       /* xs.r: 1 = will be reborn */
#define R_REBORN    1                       /*       rebirth flash frames */

static void enter (ph_u8 side)
{
    g_battle.xs[side].r[R_PHOENIX] = (ph_u8) (b64_rand (&g_battle) & 1);
}

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *me = B64_EL (&g_battle, s->elem), *w;
    ph_u8 a = FACING_TO_ANGLE (s->facing), i, n = 0;
    ph_i16 dx, dy;
    ph_velocity_get_current (&me->vel, &dx, &dy);
    for (i = 0; i < 3; ++i)
    {
        w = b64_spawn (side, a, d->w_offset, d->w_speed, d->w_life);
        a = (ph_u8) (a + (i ? HALF_CIRCLE : QUADRANT));
        if (w == NULL)
            continue;
        w->color = C_YELLOW;
        ph_velocity_delta (&w->vel, dx, dy);
        ++n;
    }
    return n != 0;
}

static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 e;
    if (s->energy >= s->d->max_energy)
        return 0;
    e = (ph_u8) (s->energy + INSULT_GAIN);
    s->energy = e > s->d->max_energy ? s->d->max_energy : e;
    return 1;
}

/* intercept_pkunk_death: the phoenix */
static ph_u8 dying (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    b64_element *me;
    if (!x->r[R_PHOENIX])
        return 0;
    me = B64_EL (&g_battle, s->elem);
    s->crew = s->d->max_crew;
    s->energy = s->d->max_energy;
    ph_velocity_zero (&me->vel);
    weapons64_spawn_blast (&g_battle, me->x, me->y);
    /* new_pkunk: reborn at a random place, facing anywhere */
    {
        ph_i16 nx, ny;
        b64_random_free_spot (&g_battle, &nx, &ny);
        b64_place (me, nx, ny);
    }
    s->facing = (ph_u8) (b64_rand (&g_battle) & 15);
    x->r[R_PHOENIX] = (ph_u8) (b64_rand (&g_battle) & 1);
    x->r[R_REBORN] = 12;                    /* PHOENIX_LIFE */
    dig_extra (side);                       /* the rebirth sound */
    return 1;
}

/* the rebirth: a ring of flame for 12 frames */
static void post (ph_u8 side)
{
    b64_xship *x = &g_battle.xs[side];
    b64_element *me;
    ph_u8 a, r;
    if (x->r[R_REBORN] == 0)
        return;
    r = (ph_u8) (--x->r[R_REBORN] * 2 + 8);
    me = B64_EL (&g_battle, B64_SHIP (&g_battle, side)->elem);
    for (a = OCTANT; a < FULL_CIRCLE; a = (ph_u8) (a + QUADRANT))
        b64_add_line (me, (ph_i16) (me->x + ph_cosine (a, DISPLAY_TO_WORLD (r))),
                (ph_i16) (me->y + ph_sine (a, DISPLAY_TO_WORLD (r))),
                (x->r[R_REBORN] & 2) ? C_YELLOW : C_ORANGE);
}

/* pkunk_intelligence, reduced: insult when out of danger and low */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~B64_SPECIAL;
    if (s->energy < s->d->max_energy && ai_ds > 160 && ai_thr > 80)
        in |= B64_SPECIAL;
    /* three shots, ahead and to the sides: host trials 20 -> 34 wins
     * in 120 against fleets of the first eight races */
    AI_LOOSE_FIRE (in, side, 8);
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty16.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_pkunk =
{
    NULL, enter, NULL, fire, special, post, NULL, NULL, NULL, dying, ai, ditty_16, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
