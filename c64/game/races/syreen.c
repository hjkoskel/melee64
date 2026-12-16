/*
 *  syreen.c - Syreen Penetrator (race64.h), from UQM syreen/syreen.c and
 *  misc.c AbandonShip / crew_preprocess / crew_collision (GPL).
 *
 *  Weapon: a dagger straight ahead (speed 120, life 10, damage 2).
 *  Special (5 energy): the Syreen song.  An enemy ship within 208 UQM px
 *  loses 8 * (208 - distance) / 208 + 1 crew (keeping one), who float
 *  out behind it and drift toward the Syreen, 1 UQM px per frame, for
 *  300 frames.  A ship that touches one gets the crew member; the
 *  Syreen holds up to 42 (it starts with 12).  Syreen and Slylandro
 *  ships are immune (CREW_IMMUNE).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define SYREEN_MAX_CREW  42
#define ABANDONER_RANGE  208                /* UQM px */
#define MAX_ABANDONERS   8
#define CREW_LIFE        300
#define CREW_DELTA       4                  /* world units per frame */
#define TYPE_SLYLANDRO   17
#define TYPE_SYREEN      19

static void enter (ph_u8 side)
{
    g_battle.sd[side].max_crew = SYREEN_MAX_CREW;
}

static ph_u8 fire (ph_u8 side)
{
    const b64_ship_desc *d = B64_SHIP (&g_battle, side)->d;
    b64_element *w = b64_spawn (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            d->w_offset, d->w_speed, d->w_life);
    if (w == NULL)
        return 0;
    w->flags = EF_FINITE;
    w->color = C_PURPLE;
    return 1;
}

static ph_u8 special (ph_u8 side)
{
    b64_ship *o = B64_SHIP (&g_battle, side ^ 1);
    b64_element *me, *en, *c;
    ph_u16 d;
    ph_u8 loss, away;
    ph_i16 vx, vy, rx, ry;

    en = b64_enemy (side);
    if (en == NULL || o->type == TYPE_SYREEN || o->type == TYPE_SLYLANDRO
            || o->crew <= 1)
        return 1;                           /* sung, nobody listened */
    me = B64_EL (&g_battle, B64_SHIP (&g_battle, side)->elem);
    d = b64_dist (me, en);
    if (d > ABANDONER_RANGE)
        return 1;
    loss = (ph_u8) (MAX_ABANDONERS * (ABANDONER_RANGE - d) / ABANDONER_RANGE + 1);
    if (loss >= o->crew)
        loss = (ph_u8) (o->crew - 1);
    /* out behind the ship (its travel direction + 180) */
    ph_velocity_get_current (&en->vel, &vx, &vy);
    away = (vx | vy) ? (ph_u8) (ph_velocity_travel_angle (&en->vel)
            + HALF_CIRCLE) : (ph_u8) (b64_rand (&g_battle) & 63);
    while (loss--)
    {
        c = b64_alloc (&g_battle);
        if (c == NULL)
            break;
        --o->crew;
        c->type = EL_WEAPON;
        c->side = side;
        c->flags = EF_FINITE | EF_RACE;
        c->hit_points = 1;
        c->damage = 0;
        c->radius = 1;
        c->life = CREW_LIFE;
        c->shape = SH_SMALL;
        c->color = C_LTGREEN;
        /* one b64_rand per statement: the order of a call's arguments
         * is unspecified in C (gcc and cc65 differ) */
        rx = (ph_i16) (DISPLAY_TO_WORLD (8) + (b64_rand (&g_battle) & 63));
        ry = (ph_i16) (DISPLAY_TO_WORLD (8) + (b64_rand (&g_battle) & 63));
        b64_place (c, (ph_i16) (en->x + ph_cosine (away, rx)),
                (ph_i16) (en->y + ph_sine (away, ry)));
    }
    return 1;
}

static void add_crew (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (s->active && !s->boom && s->crew < s->d->max_crew)
        ++s->crew;
}

/* crew_preprocess: drift toward the Syreen; picked up on contact */
static void tick (b64_element *e)
{
    b64_ship *s = B64_SHIP (&g_battle, e->side);
    b64_element *me;
    ph_i16 dx, dy, x = e->x, y = e->y;
    if (e->damage)                          /* a dagger */
        return;
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    dx = b64_wrap_dx ((ph_i16) (me->x - x));
    dy = b64_wrap_dy ((ph_i16) (me->y - y));
    if (dx > 0) x += CREW_DELTA; else if (dx < 0) x -= CREW_DELTA;
    if (dy > 0) y += CREW_DELTA; else if (dy < 0) y -= CREW_DELTA;
    b64_place (e, x, y);
    if (b64_dist (e, me) <= (ph_u16) (me->radius << 2))
    {
        add_crew (e->side);
        e->type = EL_FREE;
    }
}

/* crew_collision: the enemy ship gets it back; anything else ends it */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    if (w->damage)
        return 0;                           /* a dagger: normal hit */
    if (t->type == EL_SHIP)
        add_crew (t->side);
    w->type = EL_FREE;
    return 1;
}

/* syreen_intelligence: sing when the enemy (with crew to lose) is near */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    const b64_ship *o = B64_SHIP (&g_battle, side ^ 1);
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds < ABANDONER_RANGE - 40 && o->crew > 1
            && o->type != TYPE_SYREEN && o->type != TYPE_SLYLANDRO)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty19.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_syreen =
{
    NULL, enter, NULL, fire, special, NULL, tick, hit, NULL, NULL, ai, ditty_19, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
