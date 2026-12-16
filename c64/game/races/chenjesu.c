/*
 *  chenjesu.c - Chenjesu Broodhome (race64.h), from UQM chenjesu/chenjesu.c
 *  (GPL).
 *
 *  Weapon (5 energy): the photon crystal (offset 16, speed 64, damage 6,
 *  10 hits).  It flies as long as fire is held (no second crystal
 *  meanwhile); on release it shatters into 8 fragments (speed 64,
 *  life 10, damage 2) (crystal_preprocess / crystal_postprocess).
 *  Special (30 energy: a full battery): a DOGI out of the back, at most
 *  4.  DOGIs (3 hit points) chase the enemy at 8 UQM px a frame,
 *  stepping aside when they would fly into its nose; one that bumps the
 *  enemy ship drains 10 of its energy and bounces off
 *  (doggy_preprocess, doggy_collision).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define CHENJESU_OFFSET 16
#define FRAGMENT_LIFE   10
#define FRAGMENT_DAMAGE 2
#define NUM_FRAGMENTS   8
#define MAX_DOGGIES     4
#define DOGGY_OFFSET    18
#define DOGGY_SPEED     R_SPEED8
#define ENERGY_DRAIN    10
#define DOGGY_BUMP      6                   /* frames off course */

#define FRAGMENT        0                   /* element aux */
#define CRYSTAL         1
#define DOGGY           2

#define R_HELD          0                   /* xs.r: fire held now */

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    if ((in & B64_WEAPON) && x->r[R_HELD])
        ++s->weapon_counter;                /* the crystal is still out */
    x->r[R_HELD] = (ph_u8) (in & B64_WEAPON);
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE (s->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->shape = SH_BIG;
    w->color = C_WHITE;
    w->radius = 3;
    w->aux = CRYSTAL;
    return 1;
}

static void shatter (b64_element *c)
{
    b64_element *f;
    ph_u8 i;
    ph_i16 x = c->x, y = c->y;
    ph_u8 side = c->side;       /* (a fragment takes c's slot) */
    c->type = EL_FREE;
    for (i = 0; i < NUM_FRAGMENTS; ++i)
    {
        f = b64_spawn (side, (ph_u8) (i * (FULL_CIRCLE / NUM_FRAGMENTS)),
                0, B64_SHIP (&g_battle, side)->d->w_speed, FRAGMENT_LIFE);
        if (f == NULL)
            return;
        f->damage = FRAGMENT_DAMAGE;
        f->hit_points = 1;
        f->shape = SH_SMALL;
        f->color = C_LGREY;
        f->aux = FRAGMENT;
        b64_place (f, x, y);
    }
}

static void tick (b64_element *e)
{
    b64_element *t;
    ph_u8 want, mine, delta;
    if (e->aux == CRYSTAL)
    {
        if (g_battle.xs[e->side].r[R_HELD])
            ++e->life;
        else
            shatter (e);
        return;
    }
    if (e->aux != DOGGY)
        return;
    if (e->track_wait)
    {
        --e->track_wait;
        return;
    }
    t = b64_enemy (e->side);
    mine = ANGLE_TO_FACING (ph_velocity_travel_angle (&e->vel));
    if (t == NULL)
        want = (ph_u8) (b64_rand (&g_battle) & 15);
    else
    {
        want = ANGLE_TO_FACING (ph_arctan (
                b64_wrap_dx ((ph_i16) (t->x - e->x)),
                b64_wrap_dy ((ph_i16) (t->y - e->y))));
        /* about to fly into its nose: step aside */
        delta = (ph_u8) ((want - B64_SHIP (&g_battle, e->side ^ 1)->facing)
                & 15);
        if (delta > 8 - 2 && delta < 8 + 2)
            want = (ph_u8) (want + (delta >= 8 ? -4 : 4));
        want &= 15;
    }
    if (want != mine)
        r_set_vel8 (&e->vel, want);
}

static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *w;
    ph_u8 i, n = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        w = B64_EL (&g_battle, i);
        if (w->type == EL_WEAPON && w->side == side && w->aux == DOGGY)
            ++n;
    }
    if (n >= MAX_DOGGIES)
        return 0;
    w = b64_spawn (side, (ph_u8) (FACING_TO_ANGLE (s->facing) + HALF_CIRCLE),
            CHENJESU_OFFSET + DOGGY_OFFSET, DOGGY_SPEED, 1);
    if (w == NULL)
        return 0;
    w->flags = EF_RACE;                     /* lasts */
    w->hit_points = 3;
    w->damage = 0;
    w->radius = 3;
    w->shape = SH_PLASMA;
    w->color = C_LTBLUE;
    w->aux = DOGGY;
    return 1;
}

/* doggy_collision: drain the enemy's battery, bounce off */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    b64_ship *o;
    ph_i16 dx, dy;
    if (w->aux != DOGGY || t->type != EL_SHIP)
        return 0;
    if (w->track_wait == 0)
    {
        o = B64_SHIP (&g_battle, t->side);
        o->energy = o->energy < ENERGY_DRAIN ? 0
                : (ph_u8) (o->energy - ENERGY_DRAIN);
        ph_velocity_get_current (&w->vel, &dx, &dy);
        ph_velocity_set_components (&w->vel, (ph_i16) -dx, (ph_i16) -dy);
        w->track_wait = DOGGY_BUMP;
    }
    return 1;
}

/* chenjesu_intelligence, reduced: shatter the crystal next to the
 * enemy; DOGIs with a full battery */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *t = b64_enemy (side), *c;
    ph_u8 i;
    in &= (ph_u8) ~B64_SPECIAL;
    if (g_battle.xs[side].r[R_HELD] && t != NULL)
    {
        in &= (ph_u8) ~B64_WEAPON;
        for (i = 0; i < B64_MAX_ELEMENTS; ++i)
        {
            c = B64_EL (&g_battle, i);
            if (c->type == EL_WEAPON && c->side == side && c->aux == CRYSTAL
                    && b64_dist (c, t) > 40 && c->life > 20)
                in |= B64_WEAPON;           /* not there yet */
        }
    }
    if (s->energy == s->d->max_energy && ai_ds < 400)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty09.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_chenjesu =
{
    NULL, NULL, pre, fire, special, NULL, tick, hit, NULL, NULL, ai, ditty_09, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
