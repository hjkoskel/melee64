/*
 *  vux.c - VUX Intruder (race64.h), from UQM vux/vux.c (GPL).
 *
 *  Weapon: a laser, range 150 + 12 UQM px, damage 1, every frame.
 *  Special (2 energy): a limpet out of the back (speed 25, life 80) that
 *  homes on the enemy.  One that sticks makes the ship turn and thrust
 *  one frame slower and lowers its thrust (limpet_collision).
 *  The Intruder warps in at a random spot near the enemy, facing it
 *  (vux_preprocess).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define LASER_RANGE    (150 + 12)
#define WARP_DIST      ((150 + 12 + 46) << 1)   /* UQM px, a square side */
#define LIMPET_SPEED   25
#define LIMPET_LIFE    80
#define LIMPET_OFFSET  8
#define MIN_THRUST_INC DISPLAY_TO_WORLD (1)

/* vux_preprocess (APPEARING): warp in close to the enemy */
static void enter (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem);
    b64_element *t = b64_enemy (side);
    ph_i16 dx, dy;
    if (t == NULL)
        return;
    dx = (ph_i16) (DISPLAY_TO_WORLD (b64_rand (&g_battle) % WARP_DIST)
            - DISPLAY_TO_WORLD (WARP_DIST >> 1));
    dy = (ph_i16) (DISPLAY_TO_WORLD (b64_rand (&g_battle) % WARP_DIST)
            - DISPLAY_TO_WORLD (WARP_DIST >> 1));
    if (dx > -DISPLAY_TO_WORLD (24) && dx < DISPLAY_TO_WORLD (24)
            && dy > -DISPLAY_TO_WORLD (24) && dy < DISPLAY_TO_WORLD (24))
        dx = DISPLAY_TO_WORLD (48);         /* not on top of it */
    b64_place (me, (ph_i16) (t->x + dx), (ph_i16) (t->y + dy));
    s->facing = ANGLE_TO_FACING (ph_arctan ((ph_i16) -dx, (ph_i16) -dy));
}

static ph_u8 fire (ph_u8 side)
{
    b64_element *t = b64_laser (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            0, LASER_RANGE, C_LTGREEN);
    if (t != NULL)
        b64_damage_ship (&g_battle, side ^ 1,
                B64_SHIP (&g_battle, side)->d->w_damage);
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    b64_element *w = b64_spawn (side, (ph_u8) (FACING_TO_ANGLE (
            B64_SHIP (&g_battle, side)->facing) + HALF_CIRCLE),
            LIMPET_OFFSET, LIMPET_SPEED, LIMPET_LIFE);
    if (w == NULL)
        return 0;
    w->damage = 0;
    w->hit_points = 1;
    w->shape = SH_SMALL;
    w->color = C_GREEN;
    return 1;
}

/* limpet_preprocess: home every frame */
static void tick (b64_element *e)
{
    b64_element *t = b64_enemy (e->side);
    if (t == NULL || e->damage)
        return;
    b64_track (e, t);
    ph_velocity_set_angle (&e->vel, LIMPET_SPEED, e->angle);
}

/* limpet_collision: slow the ship down, then gone */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    b64_ship_desc *d;
    ph_u8 n;
    if (t->type == EL_SHIP)
    {
        d = &g_battle.sd[t->side];
        if (++d->turn_wait == 0)
            --d->turn_wait;
        if (++d->thrust_wait == 0)
            --d->thrust_wait;
        if (d->thrust_inc <= MIN_THRUST_INC)
            d->max_thrust = (ph_u8) (d->thrust_inc << 1);
        else
        {
            n = (ph_u8) (d->max_thrust / d->thrust_inc);
            --d->thrust_inc;
            d->max_thrust = (ph_u8) (d->thrust_inc * n);
        }
    }
    w->type = EL_FREE;
    return 1;
}

/* vux_intelligence, reduced: limpets when the enemy is in front of the
 * tail and not far */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds < 120 && ai_err > 24)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty23.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_vux =
{
    NULL, enter, NULL, fire, special, NULL, tick, hit, NULL, NULL, ai, ditty_23, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
