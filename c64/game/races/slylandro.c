/*
 *  slylandro.c - Slylandro Probe (race64.h), from UQM slylandr/slylandr.c
 *  (GPL).
 *
 *  Movement: always at full speed (60) in the facing direction, turning
 *  every frame (but for a collision's turn and thrust waits); a THRUST
 *  press turns it right around (slylandro_preprocess).
 *  Weapon (2 energy, every 17 frames): lightning.  For 17 frames a chain
 *  of segments 4..35 UQM px long crackles out of the Probe, bending
 *  toward the enemy; the chain is longest half-way (up to 8 segments).
 *  A hit (damage 1) cuts the lightning short (lightning_collision).
 *  Special: harvest every asteroid within 78 UQM px for a full battery
 *  (harvest_space_junk).  No other energy regeneration.
 *  The Probe is immune to the Syreen song (syreen.c).
 *  Reduced: at most 5 segments a frame (the line list holds 6).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"

#define WEAPON_WAIT   17
#define LIGHTNING_MAX 5
#define HARVEST_RANGE (208 * 3 / 8)
#define R_PREV        0                     /* xs.r: THRUST last frame */

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    if ((in & B64_THRUST) && !x->r[R_PREV])
        s->facing = (ph_u8) (s->facing + 8);
    x->r[R_PREV] = (ph_u8) (in & B64_THRUST);
    /* the turn and thrust waits as UQM's (b64_ship_pre counts them
     * down right after): a collision's thrust wait lets the Probe
     * bounce off instead of ramming on */
    if (s->turn_wait == 0)
    {
        s->turn_wait = (ph_u8) (s->d->turn_wait + 1);
        if (in & B64_LEFT)
            --s->facing;
        else if (in & B64_RIGHT)
            ++s->facing;
    }
    s->facing &= 15;
    if (s->thrust_wait == 0)
    {
        s->thrust_wait = (ph_u8) (s->d->thrust_wait + 1);
        ph_velocity_set_vector (&B64_EL (&g_battle, s->elem)->vel,
                s->d->max_thrust, s->facing);
        s->status = (ph_u8) ((s->status & ~SS_IN_GRAVITY) | SS_AT_MAX);
    }
    return (ph_u8) (in & ~(B64_LEFT | B64_RIGHT | B64_THRUST));
}

static ph_u8 fire (ph_u8 side)
{
    (void) side;
    return 1;                               /* the lightning is in post */
}

/* initialize_lightning / lightning_postprocess / lightning_collision */
static void post (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *t = b64_enemy (side), seg, *from;
    ph_u8 n, i, angle, d, len;
    ph_u16 r;
    ph_i16 x, y;
    if (s->weapon_counter == 0 || s->weapon_counter >= WEAPON_WAIT)
        return;
    n = s->weapon_counter;
    if (n > WEAPON_WAIT >> 1)
        n = (ph_u8) (WEAPON_WAIT - n);
    if (n > LIGHTNING_MAX)
        n = LIGHTNING_MAX;
    from = B64_EL (&g_battle, s->elem);
    x = from->x;
    y = from->y;
    angle = FACING_TO_ANGLE (s->facing);
    for (i = 0; i < n; ++i)
    {
        r = b64_rand (&g_battle);
        if (t == NULL)
            d = HALF_CIRCLE;
        else
            d = NORMALIZE_ANGLE (ph_arctan (b64_wrap_dx ((ph_i16) (t->x - x)),
                    b64_wrap_dy ((ph_i16) (t->y - y))) - angle);
        if (d == HALF_CIRCLE)
            angle = (ph_u8) (angle + r);
        else if (d < 2 || d > FULL_CIRCLE - 2)
            angle = (ph_u8) (angle + ((r & 1) ? -1 : 1));
        else if (d < HALF_CIRCLE)
            angle = (ph_u8) (angle + (r & (QUADRANT - 1)));
        else
            angle = (ph_u8) (angle - (r & (QUADRANT - 1)));
        angle = NORMALIZE_ANGLE (angle);
        len = (ph_u8) (((r >> 8) & 31) + 4);
        x = (ph_i16) (x + ph_cosine (angle, DISPLAY_TO_WORLD (len)));
        y = (ph_i16) (y + ph_sine (angle, DISPLAY_TO_WORLD (len)));
        b64_add_line (from, x, y, (r & 0x40) ? C_WHITE : C_LTBLUE);
        b64_place (&seg, x, y);
        from = &seg;
        if (t != NULL && b64_dist (&seg, t) <= (ph_u16) (t->radius << 2) + 2)
        {
            b64_damage_ship (&g_battle, side ^ 1, s->d->w_damage);
            if (s->weapon_counter > WEAPON_WAIT >> 1)
                s->weapon_counter = (ph_u8) (WEAPON_WAIT - s->weapon_counter);
            d = (ph_u8) (n - i);
            s->weapon_counter = s->weapon_counter > d
                    ? (ph_u8) (s->weapon_counter - d) : 0;
            return;
        }
    }
}

/* harvest_space_junk */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem), *a;
    ph_u8 i, got = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        a = B64_EL (&g_battle, i);
        if (a->type == EL_ASTEROID && b64_dist (me, a) <= HARVEST_RANGE)
        {
            weapons64_spawn_blast (&g_battle, a->x, a->y);
            a->type = EL_FREE;
            got = 1;
        }
    }
    if (got)
        s->energy = s->d->max_energy;
    return got;
}

/* slylandro_intelligence, reduced: harvest when low; fire whenever the
 * enemy is near, whatever the aim (the lightning bends toward it; the
 * general computer player waits for a 1-2 step aim, which a Probe at
 * full speed hardly ever has); reverse rather than fly into the enemy
 * (UQM: ENTICE when close); THRUST also turns it round when the enemy
 * is far behind.  Host trials: 20 -> 58 wins in 60 against Shofixti */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~(B64_SPECIAL | B64_THRUST);
    if (s->energy < s->d->max_energy / 2)
        in |= B64_SPECIAL;
    if (ai_ds < 160)
        in |= B64_WEAPON;
    if ((ai_err > 28 && ai_ds > 100) || (ai_err < 8 && ai_ds < 90))
        in |= B64_THRUST;                   /* turn round */
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty17.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_slylandro =
{
    NULL, NULL, pre, fire, special, post, NULL, NULL, NULL, NULL, ai, ditty_17, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
