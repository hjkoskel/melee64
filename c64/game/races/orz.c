/*
 *  orz.c - Orz Nemesis (race64.h), from UQM orz/orz.c (GPL).
 *
 *  Weapon: the howitzer, fired from the turret (offset 14, speed 120,
 *  life 12, damage 3, 2 hits).
 *  Special + LEFT / RIGHT: turn the turret instead of the ship, one
 *  facing every 4 frames (turret_postprocess).
 *  Special + FIRE: launch a space marine out of the back (1 crew, at
 *  most 8 out, every 12 frames).  Marines (3 hit points) steer for the
 *  enemy with thrust 8 up to 32; one that touches the enemy ship kills a
 *  crew member and boards it.  Every 12 frames each boarder dies with
 *  chance 1/16, or else kills another crew member with chance 1/2
 *  (intruder_preprocess).  With no enemy to chase, marines come home
 *  and rejoin the crew.
 *  Reduced: boarders are a count, not elements; UQM draws them on the
 *  enemy's silhouette.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "rdraw.h"

#define TURRET_OFFSET 14
#define TURRET_WAIT   3
#define MAX_MARINES   8
#define MARINE_WAIT   12
#define MARINE_HITS   3
#define MARINE_THRUST WORLD_TO_VELOCITY (8)
#define MARINE_MAX    WORLD_TO_VELOCITY (32)

#define R_TURRET  0                         /* xs.r: turret facing offset */
#define R_TWAIT   1                         /*       turret turn wait     */
#define R_BOARD   2                         /*       marines on board     */
#define R_BWAIT   3                         /*       boarders' timer      */

static ph_u8 count_marines (ph_u8 side)
{
    ph_u8 i, n = g_battle.xs[side].r[R_BOARD];
    b64_element *e;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        e = B64_EL (&g_battle, i);
        if (e->type == EL_WEAPON && e->side == side && e->aux)
            ++n;
    }
    return n;
}

static void launch_marine (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *w = b64_spawn (side,
            (ph_u8) (FACING_TO_ANGLE (s->facing) + HALF_CIRCLE),
            TURRET_OFFSET, 0, 1);
    if (w == NULL)
        return;
    w->flags = EF_RACE;                     /* lasts until it boards */
    w->hit_points = MARINE_HITS;
    w->damage = 0;
    w->radius = 1;
    w->shape = SH_SMALL;
    w->color = C_LGREY;
    w->aux = 1;                             /* a marine */
    w->track_wait = 0;
    --s->crew;
    s->special_counter = s->d->special_wait;
}

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    if (x->r[R_TWAIT])
        --x->r[R_TWAIT];
    if (!(in & B64_SPECIAL))
        return in;
    if (in & (B64_LEFT | B64_RIGHT))
    {
        if (x->r[R_TWAIT] == 0)
        {
            x->r[R_TURRET] = (ph_u8) ((x->r[R_TURRET]
                    + ((in & B64_RIGHT) ? 1 : 15)) & 15);
            x->r[R_TWAIT] = TURRET_WAIT;
        }
        in &= (ph_u8) ~(B64_LEFT | B64_RIGHT);  /* the ship holds still */
    }
    if (in & B64_WEAPON)
    {
        in &= (ph_u8) ~B64_WEAPON;          /* no howitzer meanwhile */
        if (s->special_counter == 0 && s->crew > 1
                && b64_enemy (side) != NULL
                && count_marines (side) < MAX_MARINES)
            launch_marine (side);
    }
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *w = b64_spawn (side, FACING_TO_ANGLE ((s->facing
            + g_battle.xs[side].r[R_TURRET]) & 15),
            TURRET_OFFSET, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->shape = SH_BIG;
    w->color = C_PURPLE;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* the turret, and the boarders at work */
static void post (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    b64_element *me = B64_EL (&g_battle, s->elem);
    ph_u8 a = FACING_TO_ANGLE ((s->facing + x->r[R_TURRET]) & 15), n, r;
    b64_add_line (me, (ph_i16) (me->x + ph_cosine (a,
                DISPLAY_TO_WORLD (TURRET_OFFSET - 4))),
            (ph_i16) (me->y + ph_sine (a, DISPLAY_TO_WORLD (TURRET_OFFSET - 4))),
            C_PURPLE);
    if (!x->r[R_BOARD])
        return;
    if (b64_enemy (side) == NULL)
    {
        x->r[R_BOARD] = 0;                  /* the ship blew up */
        return;
    }
    if (x->r[R_BWAIT])
    {
        --x->r[R_BWAIT];
        return;
    }
    x->r[R_BWAIT] = MARINE_WAIT;
    for (n = x->r[R_BOARD]; n; --n)
    {
        r = (ph_u8) b64_rand (&g_battle);
        if (r < 0x100 / 16)
            --x->r[R_BOARD];                /* killed */
        else if (r < 0x100 / 2 + 0x100 / 16
                && b64_damage_ship (&g_battle, side ^ 1, 1))
        {
            x->r[R_BOARD] = 0;
            return;
        }
    }
}

/* marine_preprocess, reduced */
static void tick (b64_element *e)
{
    b64_ship *s = B64_SHIP (&g_battle, e->side);
    b64_element *t, *me;
    ph_i16 dx, dy;
    ph_u8 want, delta;
    if (!e->aux)
        return;                             /* a howitzer shell */
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    t = b64_enemy (e->side);
    if (t != NULL && B64_SHIP (&g_battle, e->side ^ 1)->cloaked)
        t = NULL;
    if (t == NULL)
    {
        t = me;                             /* home */
        if (b64_dist (e, me) <= (ph_u16) (me->radius << 2))
        {
            if (s->crew < s->d->max_crew)
                ++s->crew;
            e->type = EL_FREE;
            return;
        }
    }
    if (e->track_wait)
    {
        --e->track_wait;
        return;
    }
    dx = b64_wrap_dx ((ph_i16) (t->x - e->x));
    dy = b64_wrap_dy ((ph_i16) (t->y - e->y));
    want = ph_arctan (dx, dy);
    delta = NORMALIZE_ANGLE (want - e->angle);
    if (delta >= 4 && delta <= FULL_CIRCLE - 4)
        e->angle = NORMALIZE_ANGLE (e->angle + (delta < HALF_CIRCLE ? 4 : -4));
    ph_velocity_delta (&e->vel, ph_cosine (e->angle, MARINE_THRUST),
            ph_sine (e->angle, MARINE_THRUST));
    ph_velocity_get_current (&e->vel, &dx, &dy);
    if (ph_velocity_squared (dx, dy)
            > (ph_u32) MARINE_MAX * MARINE_MAX)
        ph_velocity_set_angle (&e->vel, 32, e->angle);
}

/* marine_collision: board the enemy ship */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    b64_xship *x;
    ph_u8 side = w->side;       /* before the damage: its hit spark may
                                 * take w's slot (side 2; test_fuzz with
                                 * the sanitizers found it) */
    if (!w->aux || t->type != EL_SHIP)
        return 0;
    w->type = EL_FREE;
    if (b64_damage_ship (&g_battle, t->side, 1))
        return 1;                           /* that was the last crew */
    x = &g_battle.xs[side];
    if (x->r[R_BOARD] == 0)
        x->r[R_BWAIT] = MARINE_WAIT;
    ++x->r[R_BOARD];
    return 1;
}

/* orz_intelligence, reduced: marines when close and crew to spare */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds < 220 && s->crew > 6 && s->special_counter == 0
            && ai_thr > 40)
        in |= B64_SPECIAL | B64_WEAPON;
    return in;
}

/* the marines on board, as UQM draws them on the enemy: dots walking
 * round its hull, every other one the other way (drawing only) */
static const ph_u8 m_dot[2] = { 0xC0, 0xC0 };

static void draw (ph_u8 side)
{
    ph_u8 n = g_battle.xs[side].r[R_BOARD], k, f, a;
    const b64_element *t;
    if (!n || B64_SHIP (&g_battle, side ^ 1)->cloaked
            || (t = b64_enemy (side)) == NULL)
        return;
    f = (ph_u8) (g_battle.frame >> 2);
    for (k = 0; k < n; ++k)
    {
        a = (ph_u8) (k * 5 + ((k & 1) ? f : (ph_u8) -f));
        rd_ring (t, a, (ph_u8) (t->radius + 1), m_dot, 2, C_YELLOW);
    }
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty15.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_orz =
{
    NULL, NULL, pre, fire, special, post, tick, hit, NULL, NULL, ai, ditty_15, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
