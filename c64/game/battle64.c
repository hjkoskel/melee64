/*
 *  battle64.c - MELEE64 battle simulation (see battle64.h).
 *
 *  Rules follow UQM ship.c / gravity.c / collide.c (GPL, ../uqm/COPYING).
 *
 *  Strict C89.  Integer only.  Written with cc65 in mind: 8-bit types for
 *  everything that fits, display-pixel (8-bit) collision tests.
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "battle64.h"
#include "weapons64.h"
#include "race64.h"
#include "ai64.h"

#include <string.h>

#ifndef __CC65__
b64_battle g_battle;            /* C64: over the packed sprite data, see
                                 * math_c64.s */
#endif

#if B64_MAX_ELEMENTS != 32
#error "b64_el_off has 32 entries"
#endif
#define EO(i) (ph_u16) ((i) * sizeof (b64_element))
const ph_u16 b64_el_off[B64_MAX_ELEMENTS] =
{
    EO (0), EO (1), EO (2), EO (3), EO (4), EO (5), EO (6), EO (7),
    EO (8), EO (9), EO (10), EO (11), EO (12), EO (13), EO (14), EO (15),
    EO (16), EO (17), EO (18), EO (19), EO (20), EO (21), EO (22), EO (23),
    EO (24), EO (25), EO (26), EO (27), EO (28), EO (29), EO (30), EO (31)
};
#undef EO

/* UQM element.h / collide.h */
#define GRAVITY_THRESHOLD   255      /* UQM display px */
#define COLLISION_TURN_WAIT   1
#define COLLISION_THRUST_WAIT 3
/* UQM ship.c inertial_thrust: MAX_ALLOWED_SPEED = 18 display px */
#define MAX_ALLOWED_SPEED   WORLD_TO_VELOCITY (DISPLAY_TO_WORLD (18))

#define NUM_ASTEROIDS       5        /* UQM init.c */
#define PLANET_MASS         200      /* > MAX_SHIP_MASS * 10 = gravity well */
#define PLANET_RADIUS       8
#define BOOM_FRAMES         18       /* 9 boom images x 2 frames */
#define RESPAWN_FRAMES      40

/* ---------------------------------------------------------------------- */
/*  Utilities                                                               */
/* ---------------------------------------------------------------------- */

#ifndef __CC65__                    /* C64: math_c64.s */
ph_u16 b64_rand (b64_battle *b)
{
    /* 16-bit xorshift: cheap on the 6502, deterministic everywhere. */
    ph_u16 s = b->seed;
    s ^= (ph_u16) (s << 7);
    s ^= (ph_u16) (s >> 9);
    s ^= (ph_u16) (s << 8);
    b->seed = s;
    return s;
}
#endif

#ifndef __CC65__                    /* C64: math_c64.s */
ph_i16 b64_wrap_dx (ph_i16 dx)
{
    /* world width is 4096 = 2^12: wrap into -2048..2047 */
    dx = (ph_i16) (dx & 0x0FFF);
    if (dx >= 0x0800)
        dx = (ph_i16) (dx - 0x1000);
    return dx;
}

ph_i16 b64_wrap_dy (ph_i16 dy)
{
    if (dy > (B64_WORLD_H >> 1))
        dy = (ph_i16) (dy - B64_WORLD_H);
    else if (dy < -(B64_WORLD_H >> 1))
        dy = (ph_i16) (dy + B64_WORLD_H);
    return dy;
}

ph_u8 b64_thr_x, b64_thr_y;

ph_u8 b64_threat (ph_u8 side)
{
    ph_u8 k, best = 0xFF;
    for (k = 0; k < c_n; ++k)
    {
        ph_u8 t = c_t[k], ax, ay, dd;
        if (t < EL_WEAPON || t > EL_FIGHTER || c_s[k] == side)
            continue;
        ax = (ph_u8) (c_x[k] - b64_thr_x);
        if (ax & 0x80) ax = (ph_u8) -ax;
        ay = c_y[k] > b64_thr_y ? (ph_u8) (c_y[k] - b64_thr_y)
                : (ph_u8) (b64_thr_y - c_y[k]);
        if (ay > B64_ARENA_H / 2) ay = (ph_u8) (B64_ARENA_H - ay);
        dd = ax > ay ? (ph_u8) (ax + (ay >> 1)) : (ph_u8) (ay + (ax >> 1));
        if (dd < best)
            best = dd;
    }
    return best;
}

ph_i16 b64_ddx, b64_ddy;

ph_u16 b64_dist (const b64_element *a, const b64_element *t)
{
    ph_u16 ax, ay;
    b64_ddx = b64_wrap_dx ((ph_i16) (t->x - a->x));
    b64_ddy = b64_wrap_dy ((ph_i16) (t->y - a->y));
    ax = (ph_u16) ((b64_ddx < 0 ? -b64_ddx : b64_ddx) >> ONE_SHIFT);
    ay = (ph_u16) ((b64_ddy < 0 ? -b64_ddy : b64_ddy) >> ONE_SHIFT);
    return ax > ay ? (ph_u16) (ax + (ay >> 1)) : (ph_u16) (ay + (ax >> 1));
}
#endif

#ifndef __CC65__                    /* C64: math_c64.s */
void b64_place (b64_element *e, ph_i16 x, ph_i16 y)
{
    x = (ph_i16) (x & 0x0FFF);
    if (y < 0)
        y = (ph_i16) (y + B64_WORLD_H);
    else if (y >= B64_WORLD_H)
        y = (ph_i16) (y - B64_WORLD_H);
    e->x = x;
    e->y = y;
    e->px = (ph_u8) (x >> B64_WORLD_SHIFT);
    e->py = (ph_u8) (y >> B64_WORLD_SHIFT);
}

void b64_push_apart (b64_element *e)
{
    ph_i16 nx, ny;
    ph_velocity_get_next (&e->vel, &nx, &ny);
    b64_place (e, (ph_i16) (e->x + nx), (ph_i16) (e->y + ny));
}
#endif

/* Elements in play all lie below b64_el_top: b64_alloc raises it,
 * b64_move_all lowers it (the 6502 scans stop there).  C64: move_c64.s */
#ifndef __CC65__
ph_u8 b64_el_top = B64_MAX_ELEMENTS;

void b64_el_top_set (ph_u8 top)
{
    b64_el_top = top;
}

b64_element *b64_alloc (b64_battle *b)
{
    ph_u8 i;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        b64_element *e = B64_EL (b, i);
        if (e->type == EL_FREE)
        {
            memset (e, 0, sizeof (*e));
            if (i >= b64_el_top)
                b64_el_top_set ((ph_u8) (i + 1));
            return e;
        }
    }
    return NULL;
}
#endif

#if !(defined (__CC65__) && defined (UQM_CAMP))  /* (UQM64's BATTLE: unused, C64FULLUQMPORT.md section 5.6) */
b64_element *b64_ship_element (b64_battle *b, int side)
{
    b64_ship *s = B64_SHIP (b, side);
    if (!s->active)
        return NULL;
    return B64_EL (b, s->elem);
}
#endif

int b64_ships_remaining (const b64_battle *b, int side)
{
    const b64_ship *s = B64_SHIP (b, side);
    return (int) (s->fleet_count - s->fleet_next) + (s->active ? 1 : 0);
}

/* ---------------------------------------------------------------------- */
/*  Ships                                                                   */
/* ---------------------------------------------------------------------- */

/* a random place away from the planet (UQM: outside its gravity) */
void b64_random_free_spot (b64_battle *b, ph_i16 *px, ph_i16 *py)
{
    int tries;
    for (tries = 0; tries < 20; ++tries)
    {
        ph_i16 x = (ph_i16) (b64_rand (b) & 0x0FFF);
        ph_i16 y = (ph_i16) (b64_rand (b) % B64_WORLD_H);
        b64_element *p = B64_EL (b, b->planet);
        ph_i16 dx = b64_wrap_dx ((ph_i16) (x - p->x));
        ph_i16 dy = b64_wrap_dy ((ph_i16) (y - p->y));
        if (dx < 0) dx = (ph_i16) -dx;
        if (dy < 0) dy = (ph_i16) -dy;
        if (dx > 700 || dy > 700)
        {
            *px = x;
            *py = y;
            return;
        }
    }
    *px = 200;
    *py = 200;
}

/* (UQM64's BATTLE: in the RAM its HIBSS, LOWBSS leave free, zeroed by
 * irq_install before any use: C64FULLUQMPORT.md section 5.6) */
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (push, "LOWBSS")
#endif
ph_u8 b64_fleet_type[2][B64_MAX_FLEET];
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (pop)
#endif
#ifdef B64_CAMPAIGN
void (*b64_pick) (ph_u8 side);
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (push, "LOWBSS")
#endif
ph_u8 b64_fleet_crew[2][B64_MAX_FLEET];
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (pop)
#endif
#endif

#ifdef B64_WARP
/* the ships' warp (UQM ship_transition): the ship itself moves
 * WARP_STEP (TRANSITION_SPEED: its shadows' spacing, one a frame) along
 * its facing a frame, intangible, unmoved by the step, drawn as its
 * shadow (the render).  b64_warp_in: the start, WARP_LIFE - 1 steps
 * behind the spot; b64_warp_out: after the flee's colour cycle (flee
 * held at 1 until gone, so b64_flee starts none); b64_warp: a frame of
 * it, 0 if the ship is not warping (hyper: Arilou's), 1, at its end
 * hyper 0 and 0x40 set if it was going out (gone).  C64: math_c64.s */
void b64_warp_in (ph_u8 side);
void b64_warp_out (ph_u8 side);
ph_u8 b64_warp (ph_u8 side);
#ifndef __CC65__
static void warp_move (const b64_ship *s, ph_i16 d)
{
    b64_element *e = B64_EL (&g_battle, s->elem);
    ph_u8 a = FACING_TO_ANGLE (s->facing);

    b64_place (e, (ph_i16) (e->x + ph_cosine (a, d)),
            (ph_i16) (e->y + ph_sine (a, d)));
}

void b64_warp_in (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (s->type == B64_SAMATRA)
        return;             /* (ship.c ship_preprocess: there already) */
    s->hyper = HYPER_WARP | WARP_LIFE;
    warp_move (s, -(WARP_LIFE - 1) * WARP_STEP);
}

void b64_warp_out (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (!(s->hyper & HYPER_WARP))
        s->hyper = HYPER_WARP | HYPER_OUT | (WARP_LIFE + 1);
    s->flee = 1;
}

ph_u8 b64_warp (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 h = s->hyper;
    if (!(h & HYPER_WARP))
        return 0;
    if (--h & ~(HYPER_WARP | HYPER_OUT))
    {
        s->hyper = h;
        warp_move (s, WARP_STEP);
        return 1;
    }
    s->hyper = 0;
    return (ph_u8) ((h & HYPER_OUT) | 1);
}
#endif
#endif


static void enter_ship (b64_battle *b, int side)
{
    b64_ship *s = B64_SHIP (b, side);
    b64_ship_desc *d = side ? &g_battle.sd[1] : &g_battle.sd[0];
    b64_element *e;
    ph_i16 x, y;
    ph_u8 type, cur;

    if (s->fleet_next >= s->fleet_count)
        return;
#ifdef B64_CAMPAIGN
    if (b64_pick != NULL)
        b64_pick ((ph_u8) side);
#endif
    e = b64_alloc (b);
    if (e == NULL)
        return;
    s->cur = cur = s->fleet_next;
#ifdef B64_CAMPAIGN
    if (!s->infinite)
#endif
        ++s->fleet_next;
    s->type = type = (side ? b64_fleet_type[1] : b64_fleet_type[0])[cur];
    /* the ship's own copy of its table row (race code may change it) */
    memcpy (d, b64_ship_get (type), sizeof (b64_ship_desc));
    s->d = d;
    memset (side ? &g_battle.xs[1] : &g_battle.xs[0], 0, sizeof (b64_xship));
    g_reach_d[side] = NULL;         /* AI: weapon reach again */
    race_bind ((ph_u8) side, type);
    s->elem = (ph_u8) (e - b->el);
    s->active = 1;
#ifdef B64_CAMPAIGN
    if ((s->crew = (side ? b64_fleet_crew[1] : b64_fleet_crew[0])[cur]) == 0)
#endif
        s->crew = d->max_crew;
    s->energy = d->max_energy;
    s->facing = (ph_u8) (side ? 12 : 4);
    /* status .. respawn */
    memset (&s->status, 0,
            offsetof (b64_ship, fleet_count) - offsetof (b64_ship, status));

    e->type = EL_SHIP;
    e->side = (ph_u8) side;
    e->mass = d->mass;
    e->hit_points = s->crew;
    e->radius = weapons64_ship_radius (type);
    if (b->frame == 0)
    {
        /* first ships: opposite corners like UQM's start positions */
        x = (ph_i16) (side ? B64_WORLD_W - 600 : 600);
        y = (ph_i16) (side ? B64_WORLD_H - 500 : 500);
    }
    else
        b64_random_free_spot (b, &x, &y);
    b64_place (e, x, y);
#ifdef B64_WARP
    b64_warp_in ((ph_u8) side);     /* the warp in */
#endif
    if (g_race_ops[side] != NULL)
        race_enter ((ph_u8) side);
}

/* UQM DeltaCrew / do_damage on a ship.  Returns 1 if the ship died. */
int b64_damage_ship (b64_battle *b, int side, ph_u8 damage)
{
    b64_ship *s = B64_SHIP (b, side);
    if (!s->active || s->boom)
        return 0;
    if (g_race_ops[side] != NULL)
    {
        race_side = (ph_u8) side;
        damage = race_damage (damage);
        if (damage == 0)
            return 0;
    }
    if (s->shield)
        return 0;                  /* Yehat / Utwig shield */
    b->sfx |= SFX_HIT;
    if (damage >= s->crew)
    {
        if (g_race_ops[side] != NULL && race_dying ())
            return 0;
        s->crew = 0;
#ifdef B64_CAMPAIGN
        s->flee = 0;                /* (destroyed while running away) */
#endif
        s->boom = BOOM_FRAMES;
        b->sfx |= (ph_u8) (SFX_BOOM | (SFX_DIE0 << side));
        weapons64_ship_died (b, side);
        return 1;
    }
    s->crew = (ph_u8) (s->crew - damage);
    return 0;
}

/* UQM ship.c inertial_thrust (returns new SS_AT_MAX / SS_BEYOND_MAX). */
/* C64: b64_thrust in math_c64.s */
ph_u8 b64_thrust (b64_ship *s);
#ifdef __CC65__
typedef char b64_chk_d_maxt[1 / !(offsetof (b64_ship_desc, max_thrust) - 7)];
typedef char b64_chk_d_inc[1 / !(offsetof (b64_ship_desc, thrust_inc) - 8)];
typedef char b64_chk_s_status[1 / !(offsetof (b64_ship, status) - 8)];
typedef char b64_chk_s_elem[1 / !(offsetof (b64_ship, elem) - 3)];
#else
ph_u8 b64_thrust (b64_ship *s)
{
    ph_velocity *v = &B64_EL (&g_battle, s->elem)->vel;
    ph_u8 cur = FACING_TO_ANGLE (s->facing);
    ph_u8 travel = ph_velocity_travel_angle (v);
    ph_i16 inc = s->d->thrust_inc;
    ph_i16 maxt = s->d->max_thrust;

    if (inc == maxt)
    {
        /* inertialess (Arilou Skiff) */
        ph_velocity_set_vector (v, maxt, s->facing);
        return SS_AT_MAX;
    }
    if (travel == cur && (s->status & (SS_AT_MAX | SS_BEYOND_MAX))
            && !(s->status & SS_IN_GRAVITY))
        return (ph_u8) (s->status & (SS_AT_MAX | SS_BEYOND_MAX));
    {
        ph_i16 cdx, cdy, dx, dy;
        ph_u32 desired, maxs, current;

        inc = (ph_i16) WORLD_TO_VELOCITY (inc);
        ph_velocity_get_current (v, &cdx, &cdy);
        current = ph_velocity_squared (cdx, cdy);
        dx = (ph_i16) (cdx + ph_cosine (cur, inc));
        dy = (ph_i16) (cdy + ph_sine (cur, inc));
        desired = ph_velocity_squared (dx, dy);
        maxs = ph_velocity_squared ((ph_i16) WORLD_TO_VELOCITY (maxt), 0);

        if (desired <= maxs)
        {
            ph_velocity_set_components (v, dx, dy);
            return 0;
        }
        if (((s->status & SS_IN_GRAVITY)
                && desired <= (ph_u32) MAX_ALLOWED_SPEED * MAX_ALLOWED_SPEED)
                || desired < current)
        {
            ph_velocity_set_components (v, dx, dy);
            return SS_AT_MAX | SS_BEYOND_MAX;
        }
        if (travel == cur)
        {
            if (current <= maxs)
                ph_velocity_set_vector (v, maxt, s->facing);
            return SS_AT_MAX;
        }
        {
            /* at max speed, thrusting at an angle: only bend the vector */
            ph_velocity nv;
            nv = *v;
            ph_velocity_delta (&nv,
                    (ph_i16) (ph_cosine (cur, (ph_i16) (inc >> 1))
                        - ph_cosine (travel, inc)),
                    (ph_i16) (ph_sine (cur, (ph_i16) (inc >> 1))
                        - ph_sine (travel, inc)));
            ph_velocity_get_current (&nv, &cdx, &cdy);
            desired = ph_velocity_squared (cdx, cdy);
            if (desired > maxs)
            {
                if (desired < current)
                    *v = nv;
                return SS_AT_MAX | SS_BEYOND_MAX;
            }
            *v = nv;
        }
        return 0;
    }
}
#endif

/* C64: b64_ship_pre in math_c64.s */
#ifdef __CC65__
extern ph_u8 b64_sp_side;
#else
ph_u8 b64_sp_side;              /* the ship for b64_ship_pre */
#endif
void b64_ship_pre (ph_u8 input);
#ifndef __CC65__
/* UQM ship_preprocess (minus the status-window drawing). */
void b64_ship_pre (ph_u8 input)
{
    b64_battle *b = &g_battle;
    b64_ship *s = B64_SHIP (b, b64_sp_side);
    b64_element *e = B64_EL (b, s->elem);
    const b64_ship_desc *d = s->d;

    s->status = (ph_u8) ((s->status & (SS_AT_MAX | SS_BEYOND_MAX | SS_IN_GRAVITY))
            | (input & (SS_LEFT | SS_RIGHT | SS_THRUST | SS_WEAPON | SS_SPECIAL)));

    if (s->energy_counter)
        --s->energy_counter;
    else if (s->energy < d->max_energy)
    {
        ph_i16 en = (ph_i16) (s->energy + d->energy_regen);
        if (en > d->max_energy)
            en = d->max_energy;
        if (en < 0)
            en = 0;
        s->energy = (ph_u8) en;
        s->energy_counter = d->energy_wait;
    }

    if (s->turn_wait)
        --s->turn_wait;
    else if (s->status & (SS_LEFT | SS_RIGHT))
    {
        if (s->status & SS_LEFT)
            s->facing = NORMALIZE_FACING (s->facing - 1);
        else
            s->facing = NORMALIZE_FACING (s->facing + 1);
        s->turn_wait = d->turn_wait;
    }

    if (s->thrust_wait)
        --s->thrust_wait;
    else if (s->status & SS_THRUST)
    {
        ph_u8 st = b64_thrust (s);
        s->status = (ph_u8) ((s->status & ~(SS_AT_MAX | SS_BEYOND_MAX | SS_IN_GRAVITY))
                | st);
        s->thrust_wait = d->thrust_wait;
    }
    e->angle = FACING_TO_ANGLE (s->facing);
}
#endif

/* ---------------------------------------------------------------------- */
/*  Gravity (UQM gravity.c CalculateGravity, planet only)                   */
/* ---------------------------------------------------------------------- */

ph_u8 grav_px, grav_py;         /* planet, display px            */
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (push, "HIBSS")
#endif
ph_u8 grav_list[B64_MAX_ELEMENTS];   /* (UQM64's BATTLE: HIBSS, above) */
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (pop)
#endif
ph_u8 grav_n;
void b64_grav_list (void);

#ifndef __CC65__
/* C reference of move_c64.s b64_grav_list (host build): ships, asteroids
 * and fighters within 65 display px of the planet on both axes (UQM
 * GRAVITY_THRESHOLD is 255 UQM px = 64 display px) */
void b64_grav_list (void)
{
    ph_u8 i;
    grav_n = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        const b64_element *e = &g_battle.el[i];
        ph_u8 qx, qy;
        if (e->type != EL_SHIP && e->type != EL_ASTEROID
                && e->type != EL_FIGHTER)
            continue;
        qx = (ph_u8) (grav_px - e->px);
        if (qx & 0x80) qx = (ph_u8) -qx;
        qy = grav_py >= e->py ? (ph_u8) (grav_py - e->py)
                              : (ph_u8) (e->py - grav_py);
        if (qx > 65 || (qy > 65 && qy < B64_ARENA_H - 65))
            continue;
        grav_list[grav_n++] = i;
    }
}
#endif

/* UQM gravity.c CalculateGravity (on g_battle) */
/* C64: b64_gravity in math_c64.s */
#ifndef __CC65__
void b64_gravity (void)
{
    b64_battle *b = &g_battle;
    b64_element *p = B64_EL (b, b->planet);
    register b64_element *e;
    ph_u8 k;
    grav_px = p->px;
    grav_py = p->py;
    b64_grav_list ();
    for (k = 0; k < grav_n; ++k)
    {
        ph_i16 dx, dy;
        ph_u16 adx, ady;
        e = B64_EL (b, grav_list[k]);
        dx = b64_wrap_dx ((ph_i16) (p->x - e->x));
        dy = b64_wrap_dy ((ph_i16) (p->y - e->y));
        adx = (ph_u16) ((dx < 0 ? -dx : dx) >> ONE_SHIFT);
        ady = (ph_u16) ((dy < 0 ? -dy : dy) >> ONE_SHIFT);
        /* adx^2 + ady^2 <= 255^2 (= 65025, fits in 16 bits) */
        if (adx <= GRAVITY_THRESHOLD && ady <= GRAVITY_THRESHOLD)
        {
            ph_u16 ax2 = PH_SQ8 (adx), ay2 = PH_SQ8 (ady);
            ph_u8 angle;
            if (ax2 > (ph_u16) GRAVITY_THRESHOLD * GRAVITY_THRESHOLD - ay2)
                continue;
            angle = NORMALIZE_ANGLE (ph_arctan (dx, dy));
            /* ph_cosine/ph_sine (angle, WORLD_TO_VELOCITY (1) = 32):
             * (t * 32) >> 14 == t >> 9 */
            ph_velocity_delta (&e->vel,
                    (ph_i16) (ph_sinetab[NORMALIZE_ANGLE (angle + QUADRANT)] >> 9),
                    (ph_i16) (ph_sinetab[angle] >> 9));
            if (e->type == EL_SHIP)
            {
                b64_ship *s = B64_SHIP (b, e->side);
                s->status = (ph_u8) ((s->status & ~SS_AT_MAX) | SS_IN_GRAVITY);
            }
        }
    }
}
#endif

/* ---------------------------------------------------------------------- */
/*  Collisions                                                              */
/* ---------------------------------------------------------------------- */

#define IS_GRAVITY(e) ((e)->mass > 100)

/* UQM collide.c collide(): impulse exchange.  Planets are immovable
 * (also for race code: race64.h b64_collide) */
void b64_collide (b64_element *e0, b64_element *e1)
{
    b64_battle *b = &g_battle;
    ph_i16 dx0, dy0, dx1, dy1, rx, ry, speed;
    ph_u8 impact0, impact1, travel0, travel1, rel, directness;
    ph_i32 scalar;
    ph_i16 m0 = e0->mass, m1 = e1->mass;

    rx = b64_wrap_dx ((ph_i16) (e0->x - e1->x));
    ry = b64_wrap_dy ((ph_i16) (e0->y - e1->y));
    impact0 = ph_arctan (rx, ry);
    impact1 = NORMALIZE_ANGLE (impact0 + HALF_CIRCLE);
    ph_velocity_get_current (&e0->vel, &dx0, &dy0);
    travel0 = ph_velocity_travel_angle (&e0->vel);
    ph_velocity_get_current (&e1->vel, &dx1, &dy1);
    travel1 = ph_velocity_travel_angle (&e1->vel);
    rx = (ph_i16) (dx0 - dx1);
    ry = (ph_i16) (dy0 - dy1);
    rel = ph_arctan (rx, ry);
    speed = (ph_i16) ph_square_root (ph_velocity_squared (rx, ry));
    directness = NORMALIZE_ANGLE (rel - impact0);
    if (directness <= QUADRANT || directness >= HALF_CIRCLE + QUADRANT)
    {
        directness = HALF_CIRCLE;
        impact0 = (ph_u8) (travel0 + HALF_CIRCLE);
        impact1 = (ph_u8) (travel1 + HALF_CIRCLE);
    }
    if (m0 == 0) m0 = 1;
    if (m1 == 0) m1 = 1;
    scalar = PH_MUL16 (ph_sine (directness, (ph_i16) (speed << 1)),
            (ph_i16) (m0 * m1));

    if (!IS_GRAVITY (e0))
    {
        /* (m0 <= 100: not a gravity well; m0 + m1 <= 355: fits) */
        ph_i16 sp = PH_SDIV16 (scalar, (ph_u16) m0 * (ph_u16) (m0 + m1));
        ph_velocity_delta (&e0->vel, ph_cosine (impact0, sp), ph_sine (impact0, sp));
        ph_velocity_get_current (&e0->vel, &dx0, &dy0);
        if (dx0 < 0) dx0 = (ph_i16) -dx0;
        if (dy0 < 0) dy0 = (ph_i16) -dy0;
        if (VELOCITY_TO_WORLD (dx0 + dy0) < (1 << ONE_SHIFT))
            ph_velocity_set_components (&e0->vel,
                    ph_cosine (impact0, WORLD_TO_VELOCITY (1 << ONE_SHIFT) - 1),
                    ph_sine (impact0, WORLD_TO_VELOCITY (1 << ONE_SHIFT) - 1));
        if (e0->type == EL_SHIP)
        {
            b64_ship *s = B64_SHIP (b, e0->side);
            s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
            if (s->turn_wait < COLLISION_TURN_WAIT)
                s->turn_wait += COLLISION_TURN_WAIT;
            if (s->thrust_wait < COLLISION_THRUST_WAIT)
                s->thrust_wait += COLLISION_THRUST_WAIT;
        }
    }
    if (!IS_GRAVITY (e1))
    {
        /* (m1 <= 100: not a gravity well; m0 + m1 <= 355: fits) */
        ph_i16 sp = PH_SDIV16 (scalar, (ph_u16) m1 * (ph_u16) (m0 + m1));
        ph_velocity_delta (&e1->vel, ph_cosine (impact1, sp), ph_sine (impact1, sp));
        ph_velocity_get_current (&e1->vel, &dx1, &dy1);
        if (dx1 < 0) dx1 = (ph_i16) -dx1;
        if (dy1 < 0) dy1 = (ph_i16) -dy1;
        if (VELOCITY_TO_WORLD (dx1 + dy1) < (1 << ONE_SHIFT))
            ph_velocity_set_components (&e1->vel,
                    ph_cosine (impact1, WORLD_TO_VELOCITY (1 << ONE_SHIFT) - 1),
                    ph_sine (impact1, WORLD_TO_VELOCITY (1 << ONE_SHIFT) - 1));
        if (e1->type == EL_SHIP)
        {
            b64_ship *s = B64_SHIP (b, e1->side);
            s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
            if (s->turn_wait < COLLISION_TURN_WAIT)
                s->turn_wait += COLLISION_TURN_WAIT;
            if (s->thrust_wait < COLLISION_THRUST_WAIT)
                s->thrust_wait += COLLISION_THRUST_WAIT;
        }
    }
    /* push apart one step so they don't stick */
    if (!IS_GRAVITY (e0))
        b64_push_apart (e0);
    if (!IS_GRAVITY (e1))
        b64_push_apart (e1);
}

static void kill_element (b64_battle *b, b64_element *e)
{
    if (e->type == EL_ASTEROID || e->type == EL_FIGHTER)
        weapons64_spawn_blast (b, e->x, e->y);
    e->type = EL_FREE;
}

/* weapon/fighter `w` hits element `t` */
static void weapon_hit (b64_battle *b, b64_element *w, b64_element *t)
{
    ph_u8 dmg;
    /* race code elements first (race64.h) */
    if (((w->flags | t->flags) & EF_RACE) && race_hit (w, t))
        return;
    dmg = w->damage;
    switch (t->type)
    {
    case EL_SHIP:
        if (B64_SHIP (b, t->side)->hyper)
            return;                       /* Arilou in hyperspace */
        if (dmg)
            b64_damage_ship (b, t->side, dmg);
        weapons64_spawn_blast (b, w->x, w->y);
        w->type = EL_FREE;
        break;
    case EL_PLANET:
        weapons64_spawn_blast (b, w->x, w->y);
        w->type = EL_FREE;
        break;
    case EL_ASTEROID:
        kill_element (b, t);
        b->sfx |= SFX_HIT;
        if (w->hit_points > 1)
            --w->hit_points;
        else
            w->type = EL_FREE;
        break;
    case EL_WEAPON:
    case EL_FIGHTER:
        /* UQM weapon_collision: each loses the other's damage in hits */
        {
            ph_u8 d0 = w->damage ? w->damage : 1;
            ph_u8 d1 = t->damage ? t->damage : 1;
            if (t->hit_points > d0) t->hit_points = (ph_u8) (t->hit_points - d0);
            else kill_element (b, t);
            if (w->hit_points > d1) w->hit_points = (ph_u8) (w->hit_points - d1);
            else kill_element (b, w);
        }
        break;
    }
}

/* Collision candidates, rebuilt every step by the movement loop.  Byte
 * arrays + byte indices: the fastest data layout for cc65 (absolute,Y
 * addressing) and for the 6502 movement loop (move_c64.s), which fills
 * them on the C64. */
ph_u8 c_n;
/* (UQM64's BATTLE: in the RAM its HIBSS, LOWBSS leave free, zeroed by
 * irq_install before any use: C64FULLUQMPORT.md section 5.6) */
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (push, "HIBSS")
#endif
ph_u8 c_el[B64_MAX_ELEMENTS];
ph_u8 c_t[B64_MAX_ELEMENTS];
ph_u8 c_s[B64_MAX_ELEMENTS];
ph_u8 c_x[B64_MAX_ELEMENTS + 1];        /* (+ coll_c64.s's end mark) */
ph_u8 c_y[B64_MAX_ELEMENTS];
ph_u8 c_r[B64_MAX_ELEMENTS];
#if defined (__CC65__) && defined (UQM_CAMP)
#pragma bss-name (pop)
#endif
ph_u8 mv_skip[2];               /* ship side exploding / in hyperspace */
ph_u8 mv_asteroids;             /* asteroids in play (out)             */
void b64_move_all (void);

#ifdef __CC65__
/* move_c64.s hard-codes these b64_element offsets (compile-time check:
 * a mismatch is a division by zero) */
#include <stddef.h>
typedef char b64_chk_el_size[1 / !(sizeof (b64_element) - 42)];
typedef char b64_chk_el_life[1 / !(offsetof (b64_element, life) - 15)];
typedef char b64_chk_el_x[1 / !(offsetof (b64_element, x) - 19)];
typedef char b64_chk_el_vel[1 / !(offsetof (b64_element, vel) - 25)];
typedef char b64_chk_el_incr[1 / !(offsetof (b64_element, vel.incr_h) - 40)];
typedef char b64_chk_el_px[1 / !(offsetof (b64_element, px) - 13)];
typedef char b64_chk_el_rad[1 / !(offsetof (b64_element, radius) - 6)];
typedef char b64_chk_el_aux[1 / !(offsetof (b64_element, aux) - 12)];
typedef char b64_chk_el_first[1 / !(offsetof (b64_battle, el) - 0)];
#else
/* C reference of move_c64.s (host build) */
void b64_move_all (void)
{
    b64_battle *b = &g_battle;
    b64_element *e, *end = b->el + B64_MAX_ELEMENTS;
    ph_u8 idx, n = 0;
    mv_asteroids = 0;
    for (e = b->el, idx = 0; e != end; ++e, ++idx)
    {
        ph_u8 t = e->type;
        ph_i16 dx, dy;
        if (t == EL_FREE)
            continue;
        if (e->flags & EF_FINITE)
        {
            if (e->life <= 1)
            {
                e->type = EL_FREE;
                continue;
            }
            --e->life;
        }
        if (t != EL_PLANET)
        {
            ph_velocity_get_next (&e->vel, &dx, &dy);
            if (dx | dy)
                b64_place (e, (ph_i16) (e->x + dx), (ph_i16) (e->y + dy));
        }
        if (t == EL_BLAST)
            continue;
        if (t == EL_ASTEROID)
        {
            ++mv_asteroids;
            /* rotation frame counter: 2 steps per frame, wraps at the
             * frame count (render64 reads it without a division) */
            if (++e->aux >= 2 * B64_ASTEROID_FRAMES)
                e->aux = 0;
        }
        else if (t == EL_SHIP && mv_skip[e->side])
            continue;
        c_el[n] = idx;
        c_t[n] = t;
        c_s[n] = e->side;
        c_x[n] = e->px;
        c_y[n] = e->py;
        c_r[n] = e->radius;
        ++n;
    }
    c_n = n;
}
#endif

ph_u8 coll_i, coll_j;           /* pair found by b64_coll_next */
void b64_c_refresh (void);      /* candidates coll_i, coll_j again */
ph_u8 b64_coll_next (void);

#ifndef __CC65__
/* n*n for n < 32 (collision radius sums stay below 32 px) */
static const ph_u16 g_sq[32] =
{
    0, 1, 4, 9, 16, 25, 36, 49, 64, 81, 100, 121, 144, 169, 196, 225,
    256, 289, 324, 361, 400, 441, 484, 529, 576, 625, 676, 729, 784, 841,
    900, 961
};
#endif

#ifndef __CC65__                    /* C64: coll_c64.s */
static void c_refresh (ph_u8 k)
{
    const b64_element *e = &g_battle.el[c_el[k]];
    c_t[k] = e->type;
    c_x[k] = e->px;
    c_y[k] = e->py;
}

void b64_c_refresh (void)
{
    c_refresh (coll_i);
    c_refresh (coll_j);
}
#endif

#ifndef __CC65__
/* C reference of coll_c64.s (host build) */
ph_u8 b64_coll_next (void)
{
    while (coll_i < c_n)
    {
        ph_u8 ti = c_t[coll_i];
        if (ti != EL_FREE)
        {
            while (++coll_j < c_n)
            {
                ph_u8 tj = c_t[coll_j], r, adx, ady;
                if (tj == EL_FREE)
                    continue;
                /* distance on the 8-bit display grid */
                r = (ph_u8) (c_r[coll_i] + c_r[coll_j]);
                adx = (ph_u8) (c_x[coll_i] - c_x[coll_j]);   /* 256 wide */
                if (adx & 0x80)
                    adx = (ph_u8) -adx;
                if (adx >= r)
                    continue;
                ady = c_y[coll_i] >= c_y[coll_j]
                        ? (ph_u8) (c_y[coll_i] - c_y[coll_j])
                        : (ph_u8) (c_y[coll_j] - c_y[coll_i]);
                if (ady > B64_ARENA_H / 2)
                    ady = (ph_u8) (B64_ARENA_H - ady);
                if (ady >= r)
                    continue;
                /* type rules */
                if (ti == EL_ASTEROID && tj == EL_ASTEROID)
                    continue;
                if ((ti >= EL_WEAPON || tj >= EL_WEAPON)
                        && c_s[coll_i] == c_s[coll_j])
                    continue;           /* own weapons / own fighters */
                if ((ph_u16) (g_sq[adx] + g_sq[ady]) >= g_sq[r])
                    continue;
                return 1;
            }
        }
        ++coll_i;
        coll_j = coll_i;
    }
    return 0;
}
#endif

static void do_collisions (b64_battle *b)
{
    coll_i = coll_j = 0;
    while (b64_coll_next ())
    {
        ph_u8 ti = c_t[coll_i], tj = c_t[coll_j];
        b64_element *a = B64_EL (b, c_el[coll_i]);
        b64_element *c = B64_EL (b, c_el[coll_j]);
        if (ti >= EL_WEAPON)
            weapon_hit (b, a, c);
        else if (tj >= EL_WEAPON)
            weapon_hit (b, c, a);
        else
        {
            /* ship / asteroid / planet physical contact */
            if (ti == EL_PLANET)
            {
                b64_element *t = a; a = c; c = t;
                tj = ti;
            }
            b64_collide (a, c);
            if (tj == EL_PLANET && a->type == EL_SHIP)
            {
                ph_u8 dmg = (ph_u8) (B64_SHIP (b, a->side)->crew >> 2);
                b64_damage_ship (b, a->side, dmg ? dmg : 1);
            }
            else if (tj == EL_PLANET && a->type == EL_ASTEROID)
                kill_element (b, a);
        }
        b64_c_refresh ();
    }
}

/* ---------------------------------------------------------------------- */
/*  Arena                                                                   */
/* ---------------------------------------------------------------------- */

static void spawn_asteroid (b64_battle *b)
{
    b64_element *e = b64_alloc (b);
    ph_u16 r;
    if (e == NULL)
        return;
    e->type = EL_ASTEROID;
    e->side = 2;
    e->mass = 3;
    e->hit_points = 1;
    e->radius = 3;
    e->shape = SH_ASTEROID;
    e->color = 12;
    r = b64_rand (b);
    e->aux = (ph_u8) (r & 0x0F);
    /* enter from the left/top edge, drifting at 1..2 UQM px / frame */
    if (r & 0x100)
        b64_place (e, 0, (ph_i16) (b64_rand (b) % B64_WORLD_H));
    else
        b64_place (e, (ph_i16) (b64_rand (b) & 0x0FFF), 0);
    ph_velocity_set_angle (&e->vel,
            (ph_i16) (DISPLAY_TO_WORLD (1) + (r & 3)), (ph_u8) (r >> 10));
}

void b64_init (b64_battle *b, ph_u16 seed,
        const ph_u8 *fleet0, ph_u8 n0, const ph_u8 *fleet1, ph_u8 n1)
{
    b64_setup (b, seed);
    b64_fleet (b, 0, fleet0, n0);
    b64_fleet (b, 1, fleet1, n1);
    b64_begin (b);
}

void b64_setup (b64_battle *b, ph_u16 seed)
{
    b64_element *p;
    ph_u8 i;

    memset (b, 0, sizeof (*b));
    b64_el_top_set (0);
    c_n = 0;                        /* no candidates left from the last
                                     * battle (the AI's threat scan reads
                                     * them; test_fuzz found it) */
    race_reset ();
#ifdef __CC65__
    wp_fvel_init ();                /* fighter velocity table */
#endif
    b->seed = seed ? seed : 0xACE1;
    b->winner = 0xFF;

    p = b64_alloc (b);
    p->type = EL_PLANET;
    p->side = 2;
    p->mass = PLANET_MASS;
    p->radius = PLANET_RADIUS;
    b64_place (p, B64_WORLD_W / 2, B64_WORLD_H / 2);
    b->planet = 0;

    for (i = 0; i < NUM_ASTEROIDS; ++i)
        spawn_asteroid (b);
}

void b64_fleet (b64_battle *b, ph_u8 side, const ph_u8 *fleet, ph_u8 n)
{
    b64_ship *s = B64_SHIP (b, side);

    if (n > B64_MAX_FLEET)
        n = B64_MAX_FLEET;
    memcpy (b64_fleet_type[side], fleet, n);
#ifdef B64_CAMPAIGN
    memset (b64_fleet_crew[side], 0, B64_MAX_FLEET);
#endif
    s->fleet_count = n;
}

void b64_begin (b64_battle *b)
{
    enter_ship (b, 0);
    enter_ship (b, 1);
}

#ifdef B64_CAMPAIGN
/* (the step stops the ship as it starts: flee_tick) */
void b64_flee (ph_u8 side)
{
    b64_ship *s = side ? &g_battle.ship[1] : &g_battle.ship[0];

    if (s->active && !s->boom && !s->flee)
        s->flee = FLEE_FRAMES + 1;
}
#endif

/* the ship leaves the arena: destroyed (its explosion over) or warped
 * out (its crew kept) */
static void ship_gone (ph_u8 side)
{
    b64_ship *s = side ? &g_battle.ship[1] : &g_battle.ship[0];

    B64_EL (&g_battle, s->elem)->type = EL_FREE;
    s->active = 0;
#ifdef B64_CAMPAIGN
    s->flee = 0;
    (side ? b64_fleet_crew[1] : b64_fleet_crew[0])[s->cur] = s->crew;
#endif
    s->respawn = RESPAWN_FRAMES;
    if (g_race_ops[side] != NULL)
        race_gone (side);
}

#ifdef B64_CAMPAIGN
/* running away (UQM DoRunAway, flee_preprocess): stopped as it starts,
 * no orders, then out */
static void flee_tick (ph_u8 side)
{
    b64_ship *s = side ? &g_battle.ship[1] : &g_battle.ship[0];

    if (s->flee == FLEE_FRAMES + 1)
    {
        ph_velocity_zero (&B64_EL (&g_battle, s->elem)->vel);
        s->status = (ph_u8) (s->status & ~(SS_AT_MAX | SS_BEYOND_MAX));
    }
    if (--s->flee == 0)
#ifdef B64_WARP
        b64_warp_out (side);        /* (flee held at 1: b64_warp) */
#else
        ship_gone (side);
#endif
}
#endif /* B64_CAMPAIGN */

/* ---------------------------------------------------------------------- */
/*  Step                                                                    */
/* ---------------------------------------------------------------------- */

/* Arilou hyperspace: intangible until it re-appears; the warp (B64_WARP) */
static void hyper_tick (ph_u8 side)
{
    b64_ship *s;
#ifdef B64_WARP
    ph_u8 w = b64_warp (side);
    if (w)
    {
        if (w & HYPER_OUT)
            ship_gone (side);       /* warped out */
        return;
    }
#endif
    s = B64_SHIP (&g_battle, side);
    if (--s->hyper == 0)
    {
        ph_i16 x, y;
        b64_random_free_spot (&g_battle, &x, &y);
        b64_place (B64_EL (&g_battle, s->elem), x, y);
    }
}

/* the end of a ship's explosion, or the next ship of the fleet */
static void death_tick (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (s->active && s->boom)
    {
        if (--s->boom == 0)
            ship_gone (side);
    }
    else if (!s->active && s->respawn)
    {
        if (--s->respawn == 0)
            enter_ship (&g_battle, side);
    }
}

/* UQM arilou_preprocess zeroes the Skiff's velocity every frame before
 * the thrust (THRUST_WAIT 0) sets it again: it stops when the thrust
 * stops, and the planet's pull (UQM: the planet's postprocess, after the
 * move) never moves it.  Here gravity comes before the move, so the
 * velocity is set after it: full speed ahead while thrusting, else 0.
 * For the ships whose table row says DF_INERTIALESS (the Arilou; not the
 * Slylandro Probe, which has the same thrust numbers but keeps its
 * speed by its own preprocess, races/slylandro.c).
 * C64: b64_inertialess in math_c64.s */
void b64_inertialess (ph_u8 side);
#ifdef __CC65__
typedef char b64_chk_d_flags[1 / !(offsetof (b64_ship_desc, flags) - 23)];
typedef char b64_chk_df_in[1 / !(DF_INERTIALESS - 1)];
typedef char b64_chk_s_active[1 / !(offsetof (b64_ship, active) - 4)];
typedef char b64_chk_s_hyper[1 / !(offsetof (b64_ship, hyper) - 18)];
typedef char b64_chk_s_boom[1 / !(offsetof (b64_ship, boom) - 19)];
typedef char b64_chk_e_vel[1 / !(offsetof (b64_element, vel) - 25)];
typedef char b64_chk_vsize[1 / !(sizeof (ph_velocity) - 17)];
#else
void b64_inertialess (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_velocity *v;
    if (!(s->d->flags & DF_INERTIALESS) || !s->active || s->boom
            || s->hyper)
        return;
    v = &B64_EL (&g_battle, s->elem)->vel;
    if (s->status & SS_THRUST)
        ph_velocity_set_vector (v, s->d->max_thrust, s->facing);
    else
    {
        ph_velocity_zero (v);
        s->status = (ph_u8) (s->status & ~SS_AT_MAX);
    }
}
#endif

/* One step on g_battle (b must be &g_battle).  The two ships are
 * written out with constant indices: absolute addressing for cc65. */
#define SH0 g_battle.ship[0]
#define SH1 g_battle.ship[1]
static ph_u8 st_in0, st_in1;


void b64_step (b64_battle *b, const ph_u8 input[2])
{
    ph_u8 asteroids;

    (void) b;
    st_in0 = input[0];
    st_in1 = input[1];
    ++g_battle.frame;
    g_battle.num_lines = 0;
    g_battle.sfx = 0;

#ifdef B64_CAMPAIGN
    /* 0. running away (flee_tick) */
    if (SH0.flee)
    {
        st_in0 = 0;
        flee_tick (0);
    }
    if (SH1.flee)
    {
        st_in1 = 0;
        flee_tick (1);
    }
#endif

    /* 1. ship preprocess (UQM ship_preprocess + race preprocess) */
    if (SH0.active && !SH0.boom)
    {
        if (SH0.hyper)
            hyper_tick (0);
        else
        {
            if (g_race_ops[0] != NULL || g_battle.xs[0].confuse)
            {
                race_side = 0;
                st_in0 = race_pre (st_in0);
            }
            b64_sp_side = 0;
            b64_ship_pre (st_in0);
        }
    }
    if (SH1.active && !SH1.boom)
    {
        if (SH1.hyper)
            hyper_tick (1);
        else
        {
            if (g_race_ops[1] != NULL || g_battle.xs[1].confuse)
            {
                race_side = 1;
                st_in1 = race_pre (st_in1);
            }
            b64_sp_side = 1;
            b64_ship_pre (st_in1);
        }
    }
    B64_PERF (1);

    /* 2. weapon/fighter behaviour (homing, fade, fighters) */
    weapons64_preprocess (&g_battle);
    B64_PERF (2);

    /* 3. gravity */
    if (!(g_battle.flags & B64_F_NO_ARENA))
        b64_gravity ();
    b64_inertialess (0);
    b64_inertialess (1);
    B64_PERF (3);

    /* 4. lives, movement, collision candidate list */
    mv_skip[0] = (ph_u8) (SH0.boom | SH0.hyper);
    mv_skip[1] = (ph_u8) (SH1.boom | SH1.hyper);
    b64_move_all ();
    asteroids = mv_asteroids;
    B64_PERF (4);

    /* 5. collisions */
    do_collisions (&g_battle);
    B64_PERF (5);

    /* 6. ship postprocess: weapons and specials */
    if (SH0.active && !SH0.boom && !SH0.hyper)
    {
        weapons64_postprocess (&g_battle, 0);
        if (g_race_ops[0] != NULL)
            race_post (0);
        SH0.prev_input = st_in0;
    }
    if (SH1.active && !SH1.boom && !SH1.hyper)
    {
        weapons64_postprocess (&g_battle, 1);
        if (g_race_ops[1] != NULL)
            race_post (1);
        SH1.prev_input = st_in1;
    }
    B64_PERF (6);

    /* 7. asteroid respawn (UQM keeps NUM_ASTEROIDS in play) */
    if (asteroids < NUM_ASTEROIDS && (g_battle.frame & 31) == 0
            && !(g_battle.flags & B64_F_NO_ARENA))
        spawn_asteroid (&g_battle);

    /* 8. death, explosion, next ship, battle end */
    if (SH0.boom || SH0.respawn)
        death_tick (0);
    if (SH1.boom || SH1.respawn)
        death_tick (1);
    /* (with both ships in play neither side can be out of ships) */
    if (g_battle.winner == 0xFF && !(SH0.active && SH1.active))
    {
        int left0 = b64_ships_remaining (&g_battle, 0);
        int left1 = b64_ships_remaining (&g_battle, 1);
        int busy = SH0.respawn || SH1.respawn || SH0.boom || SH1.boom;
        if (!busy && (left0 == 0 || left1 == 0))
            g_battle.winner = (ph_u8) (left0 ? 0 : left1 ? 1 : 2);
    }
}
#undef SH0
#undef SH1

/* (C64: the benchmark builds only, game/perf_c64.s: the same) */
#ifndef __CC65__
static ph_u16 ck_add (ph_u16 h, ph_u16 v)
{
    h = (ph_u16) ((h << 5) | (h >> 11));
    return (ph_u16) (h ^ v);
}

ph_u16 b64_checksum (const b64_battle *b)
{
    ph_u16 h = 0x1234;
    ph_u8 i;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        const b64_element *e = B64_EL (b, i);
        h = ck_add (h, e->type);
        if (e->type == EL_FREE)
            continue;
        h = ck_add (h, (ph_u16) e->x);
        h = ck_add (h, (ph_u16) e->y);
        h = ck_add (h, (ph_u16) e->vel.vector_w);
        h = ck_add (h, (ph_u16) e->vel.vector_h);
        h = ck_add (h, (ph_u16) (e->vel.error_w ^ (e->vel.error_h << 8)));
        h = ck_add (h, e->life);
        h = ck_add (h, (ph_u16) (e->hit_points | (e->aux << 8)));
    }
    for (i = 0; i < 2; ++i)
    {
        const b64_ship *s = B64_SHIP (b, i);
        h = ck_add (h, (ph_u16) (s->crew | (s->energy << 8)));
        h = ck_add (h, (ph_u16) (s->facing | (s->type << 8)));
        h = ck_add (h, s->fleet_next);
    }
    return h;
}
#endif
