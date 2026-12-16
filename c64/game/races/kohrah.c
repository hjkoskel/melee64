/*
 *  kohrah.c - Kohr-Ah Marauder (race64.h), from UQM blackurq/blackurq.c
 *  (GPL).
 *
 *  Weapon (6 energy): the spinning blade (offset 28 + 9, speed 64,
 *  damage 4, 10 hits).  It flies straight while fire is held (and does
 *  not age meanwhile); on release its remaining life halves, it brakes
 *  to a stop and then creeps at 2 UQM px a frame toward the enemy if it
 *  is within 224 px, turning every 5 frames (buzzsaw_preprocess,
 *  decelerate_preprocess, buzztrack_preprocess).  At most 8 blades.
 *  Special (21 energy): F.R.I.E.D., a ring of gas clouds (offset 20,
 *  speed 16 plus the ship's velocity, life 23) that does 3 damage to a
 *  ship and burns any shot it meets (spawn_gas_cloud,
 *  gas_cloud_collision).
 *  Reduced: 8 clouds instead of 16 (the port has 32 elements).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define KOHR_AH_OFFSET (28 + 9)
#define MAX_SAWS       8
#define TRACK_WAIT     4
#define ACTIVATE_RANGE 224
#define SAW_CREEP      DISPLAY_TO_WORLD (2)
#define GAS_SPEED      16
#define GAS_LIFE       (8 * 3 - 1)
#define GAS_OFFSET     20
#define GAS_DAMAGE     3
#define GAS_HITS       100
#define NUM_GAS        8

#define SAW_FLY        0                    /* element aux: blade state */
#define SAW_BRAKE      1
#define SAW_TRACK      2
#define GAS            3

#define R_HELD         0                    /* xs.r: fire held now */

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    g_battle.xs[side].r[R_HELD] = (ph_u8) (in & B64_WEAPON);
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w;
    ph_u8 i, n = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        w = B64_EL (&g_battle, i);
        if (w->type == EL_WEAPON && w->side == side && w->aux != GAS)
            ++n;
    }
    if (n >= MAX_SAWS)
        return 0;
    w = b64_spawn (side, FACING_TO_ANGLE (s->facing), KOHR_AH_OFFSET,
            d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->shape = SH_PLASMA;
    w->color = C_LGREY;
    w->radius = 3;
    w->aux = SAW_FLY;
    return 1;
}

static void tick (b64_element *e)
{
    b64_element *t;
    ph_i16 dx, dy;
    switch (e->aux)
    {
    case SAW_FLY:
        if (g_battle.xs[e->side].r[R_HELD])
            ++e->life;                      /* lives while held */
        else
        {
            e->life >>= 1;
            e->aux = SAW_BRAKE;
        }
        break;
    case SAW_BRAKE:
        ph_velocity_get_current (&e->vel, &dx, &dy);
        /* UQM: dx /= 2, toward zero (not ">> 1" or cc65's "/": rmath.h) */
        dx = (ph_i16) (dx >= 0 ? dx >> 1 : -(-dx >> 1));
        dy = (ph_i16) (dy >= 0 ? dy >> 1 : -(-dy >> 1));
        ph_velocity_set_components (&e->vel, dx, dy);
        if (dx == 0 && dy == 0)
            e->aux = SAW_TRACK;
        break;
    case SAW_TRACK:
        if (e->track_wait)
        {
            --e->track_wait;
            break;
        }
        t = b64_enemy (e->side);
        if (t == NULL || b64_dist (e, t) >= ACTIVATE_RANGE)
            ph_velocity_zero (&e->vel);
        else
        {
            e->track_wait = TRACK_WAIT;
            ph_velocity_set_vector (&e->vel, SAW_CREEP,
                    ANGLE_TO_FACING (ph_arctan (
                        b64_wrap_dx ((ph_i16) (t->x - e->x)),
                        b64_wrap_dy ((ph_i16) (t->y - e->y)))));
        }
        break;
    case GAS:
        e->color = (e->life & 2) ? C_ORANGE : C_RED;
        break;
    }
}

static ph_u8 special (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem), *w;
    ph_i16 dx, dy;
    ph_u8 i;
    ph_velocity_get_current (&me->vel, &dx, &dy);
    for (i = 0; i < NUM_GAS; ++i)
    {
        w = b64_spawn (side, (ph_u8) (i * (FULL_CIRCLE / NUM_GAS)),
                GAS_OFFSET, GAS_SPEED, GAS_LIFE);
        if (w == NULL)
            break;
        w->hit_points = GAS_HITS;
        w->damage = 50;                     /* against shots */
        w->radius = 3;
        w->shape = SH_PLASMA;
        w->color = C_ORANGE;
        w->aux = GAS;
        ph_velocity_delta (&w->vel, dx, dy);
    }
    return 1;
}

/* gas_cloud_collision: 3 damage to a ship */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    if (w->aux != GAS || t->type != EL_SHIP)
        return 0;
    if (!B64_SHIP (&g_battle, t->side)->hyper)
        b64_damage_ship (&g_battle, t->side, GAS_DAMAGE);
    w->type = EL_FREE;
    return 1;
}

/* black_urquan_intelligence, reduced: hold fire while the enemy is
 * ahead and far; F.R.I.E.D. when it is close */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_SPECIAL;
    if (g_battle.xs[side].r[R_HELD] && ai_err < 8 && ai_ds > 80)
        in |= B64_WEAPON;
    if (ai_ds < 90 || ai_thr < 30)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty12.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_kohrah =
{
    NULL, NULL, pre, fire, special, NULL, tick, hit, NULL, NULL, ai, ditty_12, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
