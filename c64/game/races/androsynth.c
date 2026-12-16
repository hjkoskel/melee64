/*
 *  androsynth.c - Androsynth Guardian (race64.h), from UQM
 *  androsyn/androsyn.c (GPL).
 *
 *  Weapon (3 energy): acid bubbles (offset 14 + 3, speed 32, life 200,
 *  damage 2, 3 hits) that wander toward the enemy: every 3rd frame a
 *  bubble turns one facing toward it plus up to 7 facings at random
 *  (bubble_preprocess).
 *  Special (needs 2 energy): the Blazer.  The ship becomes a comet that
 *  flies at 60 in the facing direction, turns every other frame, can't
 *  fire, does 3 damage to a ship it rams and burns 1 energy every 8
 *  frames; at 0 energy it stops dead and turns back into the Guardian
 *  (androsynth_preprocess / postprocess, blazer_collision).  The Blazer
 *  sprites are the second form (race64.h, alt_frames in RALT).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#ifdef __CC65__
#pragma rodata-name (push, "RALT")
#endif
#include "../../data/ships/alt08.h"
#ifdef __CC65__
#pragma rodata-name (pop)
#endif

#define BUBBLE_SPEED     R_SPEED8
#define TRACK_WAIT       2
#define BLAZER_TURN_WAIT 1
#define BLAZER_THRUST    60
#define BLAZER_DAMAGE    3
#define BLAZER_MASS      1
#define ENERGY_WAIT      8
#define RAM_WAIT         8

#define R_TURN  0                           /* xs.r: Guardian turn_wait */
#define R_MASS  1                           /*       Guardian mass      */
#define R_REGEN 2                           /*       Guardian regen     */
#define R_DRAIN 3                           /*       energy drain timer */
#define R_RAM   4                           /*       ram cooldown       */

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_ship_desc *d = &g_battle.sd[side];
    b64_xship *x = &g_battle.xs[side];
    b64_element *me = B64_EL (&g_battle, s->elem);
    if (!x->form)
    {
        if ((in & B64_SPECIAL) && s->energy >= d->special_cost)
        {
            /* into the Blazer */
            in &= (ph_u8) ~B64_WEAPON;
            x->form = 1;
            x->r[R_TURN] = d->turn_wait;
            x->r[R_MASS] = d->mass;
            x->r[R_REGEN] = (ph_u8) d->energy_regen;
            x->r[R_DRAIN] = ENERGY_WAIT;
            d->turn_wait = BLAZER_TURN_WAIT;
            d->mass = BLAZER_MASS;
            d->energy_regen = 0;
            s->turn_wait = 0;
            s->thrust_wait = 0;
        }
        return in;
    }
    in &= (ph_u8) ~(B64_THRUST | B64_WEAPON | B64_SPECIAL);
    if (s->energy == 0)
    {
        /* back into the Guardian */
        ph_velocity_zero (&me->vel);
        in &= (ph_u8) ~(B64_LEFT | B64_RIGHT);
        s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
        d->turn_wait = x->r[R_TURN];
        d->mass = x->r[R_MASS];
        d->energy_regen = (signed char) x->r[R_REGEN];
        x->form = 0;
        return in;
    }
    /* UQM: a collision's thrust wait holds the Blazer's course (counted
     * down here and again by b64_ship_pre); else it flies at the facing
     * it is about to turn to */
    if (s->thrust_wait)
        --s->thrust_wait;
    else
    {
        ph_u8 f = s->facing;
        if (s->turn_wait == 0)
        {
            if (in & B64_LEFT)
                --f;
            else if (in & B64_RIGHT)
                ++f;
        }
        ph_velocity_set_vector (&me->vel, BLAZER_THRUST, (ph_u8) (f & 15));
        s->status |= SS_AT_MAX | SS_BEYOND_MAX;
    }
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship_desc *d = B64_SHIP (&g_battle, side)->d;
    b64_element *w = b64_spawn (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            d->w_offset, BUBBLE_SPEED, d->w_life);
    if (w == NULL)
        return 0;
    w->shape = SH_PLASMA;
    w->color = C_GREEN;
    w->track_wait = TRACK_WAIT;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* the Blazer: energy drain and ramming */
static void post (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    b64_element *me, *t;
    if (!x->form)
        return;
    if (--x->r[R_DRAIN] == 0)
    {
        x->r[R_DRAIN] = ENERGY_WAIT;
        if (s->energy)
            --s->energy;
    }
    if (x->r[R_RAM])
    {
        --x->r[R_RAM];
        return;
    }
    t = b64_enemy (side);
    me = B64_EL (&g_battle, s->elem);
    if (t != NULL && b64_dist (me, t)
            <= (ph_u16) ((me->radius + t->radius) << 2) + 2)
    {
        b64_damage_ship (&g_battle, side ^ 1, BLAZER_DAMAGE);
        x->r[R_RAM] = RAM_WAIT;
    }
}

/* bubble_preprocess.  C64: androsynth_c64.s (the same, in assembler) */
#ifdef __CC65__
void __fastcall__ bubble_tick (b64_element *e);
#define tick bubble_tick
#else
static void tick (b64_element *e)
{
    b64_element *t;
    ph_u8 f, delta;
    ph_u16 r;
    if (e->track_wait)
    {
        --e->track_wait;
        return;
    }
    e->track_wait = TRACK_WAIT;
    r = b64_rand (&g_battle);
    t = b64_enemy (e->side);
    f = ANGLE_TO_FACING (ph_velocity_travel_angle (&e->vel));
    if (t == NULL)
        f = (ph_u8) r;
    else
    {
        delta = (ph_u8) ((ANGLE_TO_FACING (ph_arctan (
                b64_wrap_dx ((ph_i16) (t->x - e->x)),
                b64_wrap_dy ((ph_i16) (t->y - e->y)))) - f) & 15);
        if (delta && delta < 8)
            ++f;                            /* TrackShip: one facing */
        else if (delta > 8)
            --f;
        if (delta <= 8)
            f = (ph_u8) (f + (r & 7));
        else
            f = (ph_u8) (f - (r & 7));
    }
    r_set_vel8 (&e->vel, (ph_u8) (f & 15));
}
#endif

/* androsynth_intelligence, reduced: ram with the Blazer when its 3
 * damage finishes the enemy (UQM's other uses - dodging shots, ramming
 * long-range ships - lost more than they won in host trials against
 * fleets of the first eight races) */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~B64_SPECIAL;
    if (!g_battle.xs[side].form && s->energy >= s->d->max_energy / 3
            && ai_err < 4 && ai_ds < 160
            && B64_SHIP (&g_battle, side ^ 1)->crew <= BLAZER_DAMAGE)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty08.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_androsynth =
{
    alt_frames, NULL, pre, fire, special, post, tick, NULL, NULL, NULL, ai, ditty_08, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
