/*
 *  chmmr.c - Chmmr Avatar (race64.h), from UQM chmmr/chmmr.c (GPL).
 *
 *  Weapon (2 energy, every frame): the megawatt laser, 150 UQM px from
 *  the nose (18 px), damage 2.
 *  Special (1 energy per frame, held): tractor beam, pulling the enemy
 *  toward a point 50 px ahead of the nose by 12 / its mass.
 *  ZapSats: three satellites (10 hit points) orbit 64 px out, turning
 *  one angle step per frame, and fire a 1-damage point-defence laser
 *  at the weakest enemy object within 64 px every 3rd frame.  They
 *  block shots and die with the Avatar.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define CHMMR_OFFSET     18
#define LASER_RANGE      150
#define SATELLITE_OFFSET 64                 /* UQM px */
#define NUM_SATELLITES   3
#define DEFENSE_RANGE    64
#define DEFENSE_WAIT     2

#if DISPLAY_TO_WORLD (SATELLITE_OFFSET) != 256
#error "SAT_TRIG assumes a 256 world unit orbit"
#endif
#define SAT_TRIG(a) ((ph_i16) ((ph_u16) ((ph_u16) ph_sinetab[(a) & 63] + 16384u) >> 6) \
        - 256)

/* spawn_satellites */
static void enter (ph_u8 side)
{
    b64_element *w;
    ph_u8 i;
    for (i = 0; i < NUM_SATELLITES; ++i)
    {
        w = b64_spawn (side, (ph_u8) ((i * FULL_CIRCLE + 1) / NUM_SATELLITES),
                SATELLITE_OFFSET, 0, 1);
        if (w == NULL)
            return;
        w->flags = EF_RACE;                 /* no EF_FINITE: lasts */
        w->hit_points = 10;
        w->damage = 10;                     /* UQM mass_points */
        w->radius = 2;
        w->shape = SH_PLASMA;
        w->color = C_LTBLUE;
        w->aux = (ph_u8) (i + 1);           /* firing countdown */
    }
}

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (b64_laser (side, FACING_TO_ANGLE (s->facing), 0,
            CHMMR_OFFSET + LASER_RANGE,
            (g_battle.frame & 1) ? C_ORANGE : C_LTRED) != NULL)
        b64_damage_ship (&g_battle, side ^ 1, s->d->w_damage);
    return 1;
}

/* the tractor beam */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem), *t = b64_enemy (side);
    b64_ship *o;
    ph_u8 angle = FACING_TO_ANGLE (s->facing);
    ph_i16 dx, dy, mag;
    ph_u32 v2, max2;
    if (t == NULL)
        return 1;
    o = B64_SHIP (&g_battle, side ^ 1);
    dx = b64_wrap_dx ((ph_i16) (me->x + ph_cosine (angle,
            DISPLAY_TO_WORLD (LASER_RANGE / 3 + CHMMR_OFFSET)) - t->x));
    dy = b64_wrap_dy ((ph_i16) (me->y + ph_sine (angle,
            DISPLAY_TO_WORLD (LASER_RANGE / 3 + CHMMR_OFFSET)) - t->y));
    angle = ph_arctan (dx, dy);
    mag = (ph_i16) (WORLD_TO_VELOCITY (12) / o->d->mass);
    ph_velocity_delta (&t->vel, ph_cosine (angle, mag), ph_sine (angle, mag));
    ph_velocity_get_current (&t->vel, &dx, &dy);
    v2 = ph_velocity_squared (dx, dy);
    max2 = ph_velocity_squared (WORLD_TO_VELOCITY (o->d->max_thrust), 0);
    o->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
    if (v2 > max2)
        o->status |= SS_AT_MAX | SS_BEYOND_MAX;
    else if (v2 == max2)
        o->status |= SS_AT_MAX;
    b64_add_line (me, t->x, t->y, C_BLUE);
    return 1;
}

/* spawn_point_defense's target: the weakest enemy ship, shot or
 * fighter within DEFENSE_RANGE (as weak: the nearest), or NULL.
 * UQM scans every frame until it fires: walk the collision candidate
 * list (battle64.c c_*, built by the last move, so its positions are
 * current; a shot fired since joins next frame) and reject on the
 * display grid (1 px = 4 UQM px: DEFENSE_RANGE is 16 px, 17 with the
 * rounding) before the exact distance.  C64: chmmr_c64.s */
#ifdef __CC65__
b64_element * __fastcall__ chmmr_defense (b64_element *e);
#define defense chmmr_defense
#else
static b64_element *defense (b64_element *e)
{
    b64_element *o, *best = NULL;
    ph_u8 k, os = (ph_u8) (e->side ^ 1), weakest = 255;
    ph_u16 d, best_d = DEFENSE_RANGE + 1;
    for (k = 0; k < c_n; ++k)
    {
        ph_u8 t = c_t[k], ax, ay;
        if (c_s[k] != os || (t != EL_SHIP && t < EL_WEAPON))
            continue;
        ax = (ph_u8) (c_x[k] - e->px);
        if (ax & 0x80)
            ax = (ph_u8) -ax;
        ay = c_y[k] > e->py ? (ph_u8) (c_y[k] - e->py)
                : (ph_u8) (e->py - c_y[k]);
        if (ay > B64_ARENA_H / 2)
            ay = (ph_u8) (B64_ARENA_H - ay);
        if (ax > DEFENSE_RANGE / 4 + 1 || ay > DEFENSE_RANGE / 4 + 1)
            continue;
        o = B64_EL (&g_battle, c_el[k]);
        if (o->type != t)
            continue;                       /* gone since */
        if (t == EL_SHIP && B64_SHIP (&g_battle, o->side)->cloaked)
            continue;                       /* (boom, hyper: not listed) */
        d = b64_dist (e, o);
        if (d <= DEFENSE_RANGE && (o->hit_points < weakest
                || (o->hit_points == weakest && d < best_d)))
        {
            best = o;
            best_d = d;
            weakest = o->hit_points;
        }
    }
    return best;
}
#endif

/* satellite_preprocess / satellite_postprocess / spawn_point_defense */
static void tick (b64_element *e)
{
    b64_ship *s = B64_SHIP (&g_battle, e->side);
    b64_element *me, *best;
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    e->angle = NORMALIZE_ANGLE (e->angle + 1);
    /* ph_sine (a, 256) = (sinetab[a] * 256) >> 14 = sinetab[a] >> 6,
     * rounding down: offset to non-negative for the shift */
    b64_place (e, (ph_i16) (me->x + SAT_TRIG (e->angle + QUADRANT)),
            (ph_i16) (me->y + SAT_TRIG (e->angle)));
    if (--e->aux)
        return;
    e->aux = 1;
    best = defense (e);
    if (best == NULL)
        return;
    b64_add_line (e, best->x, best->y, C_LTBLUE);
    if (best->type == EL_SHIP)
        b64_damage_ship (&g_battle, best->side, 1);
    else if (best->hit_points > 1)
        --best->hit_points;
    else
        best->type = EL_FREE;
    e->aux = DEFENSE_WAIT + 1;
}

/* satellite_collision: ships pass through; shots hit them as usual */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    (void) w;
    return (ph_u8) (t->type == EL_SHIP);
}

/* chmmr_intelligence, reduced: tractor a far, fleeing enemy in front */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds > LASER_RANGE && ai_ds < 300 && ai_err < 4)
        in |= B64_SPECIAL;
    return in;
}

/* the tractor beam as UQM draws it: rings running along it toward the
 * Chmmr (drawing only) */
static const ph_u8 m_ring[3] = { 0xE0, 0xA0, 0xE0 };
/* d * f / 16 rounding down, for |d| <= 128, f <= 16 (no signed shift) */
#define SIXTEENTHS(d, f) \
    ((ph_i16) ((ph_u16) ((ph_u16) ((d) * (f)) + 2048u) >> 4) - 128)

static void draw (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_element *me;
    ph_u8 f;
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    if (race_line_from (me, C_BLUE) == NULL)
        return;
    /* at 1/16 .. 16/16 of the way, every 3rd sixteenth, moving in */
    for (f = (ph_u8) (3 - (g_battle.frame >> 1) % 3); f <= 16; f += 3)
        race_plot ((ph_u8) (me->px + SIXTEENTHS (race_ldx, f)),
                (ph_i16) (me->py + SIXTEENTHS (race_ldy, f)),
                m_ring, 3, (f & 1) ? C_LTBLUE : C_BLUE);
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty10.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_chmmr =
{
    NULL, enter, NULL, fire, special, NULL, tick, hit, NULL, NULL, ai, ditty_10, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
