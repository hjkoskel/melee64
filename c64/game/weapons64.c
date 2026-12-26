/*
 *  weapons64.c - MELEE64 weapons and specials (see weapons64.h).
 *
 *  The engine's side of weapons: the firing rule (UQM ship_postprocess,
 *  calling the race's fire / special hooks, race64.h), spawning, and the
 *  element behaviours any race may use (weapons64.h): homing (UQM
 *  TrackShip), speed growing with age (human.c nuke), damage fading
 *  with age (mycon.c plasmoid), fighters (urquan.c), blasts, lasers.
 *  What each race fires is its race code (game/races/).
 *
 *  Strict C89.
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "weapons64.h"
#include "race64.h"

#include <string.h>
#include <stddef.h>

/* collision radius per ship, display px (~3/4 of the sprite's extent,
 * standing in for UQM's pixel-exact masks; tools/mkgfx.py prints the
 * sprite extents) */
static const ph_u8 g_ship_radius[B64_NUM_TYPES] =
{
    9, 7, 4, 6, 4, 9, 6, 9,                 /* hand-tuned */
    4, 8, 8, 9, 9, 8, 5, 7, 6, 9, 6, 8, 5, 3, 7, 5, 5,  /* data/gfx64.h */
    10,                                     /* the flagship */
    14                                      /* the Sa-Matra's middle */
};

/* EF_ACCEL (UQM human.c nuke): +1 UQM px per frame up to 20 */
#define HUMAN_MAX_MISSILE_SPEED DISPLAY_TO_WORLD (20)
#define HUMAN_THRUST_SCALE      DISPLAY_TO_WORLD (1)

ph_u8 weapons64_ship_radius (ph_u8 ship_type)
{
    return ship_type < B64_NUM_TYPES ? g_ship_radius[ship_type] : 6;
}

/* ---------------------------------------------------------------------- */
/*  helpers                                                                 */
/* ---------------------------------------------------------------------- */

void b64_add_line (const b64_element *from, ph_i16 tx, ph_i16 ty,
        ph_u8 color)
{
    b64_battle *b = &g_battle;
    b64_line *l;
    if (b->num_lines >= B64_MAX_LINES)
        return;
    l = &b->line[b->num_lines++];
    l->x0 = from->px;
    l->y0 = from->py;
    tx = (ph_i16) (tx & 0x0FFF);
    while (ty < 0) ty = (ph_i16) (ty + B64_WORLD_H);
    while (ty >= B64_WORLD_H) ty = (ph_i16) (ty - B64_WORLD_H);
    l->x1 = (ph_u8) (tx >> B64_WORLD_SHIFT);
    l->y1 = (ph_u8) (ty >> B64_WORLD_SHIFT);
    l->color = color;
}

void weapons64_spawn_blast (b64_battle *b, ph_i16 x, ph_i16 y)
{
    b64_element *e = b64_alloc (b);
    if (e == NULL)
        return;
    e->type = EL_BLAST;
    e->side = 2;
    e->flags = EF_FINITE;
    e->life = 4;
    e->shape = SH_BLAST;
    e->color = 7;
    b64_place (e, x, y);
}

static b64_element *spawn_weapon (b64_battle *b, int side, ph_u8 angle,
        ph_u8 offset, ph_i16 speed, ph_u16 life)
{
    b64_ship *s = B64_SHIP (b, side);
    const b64_ship_desc *d = s->d;
    b64_element *ship = B64_EL (b, s->elem);
    b64_element *w = b64_alloc (b);
    ph_i16 off;
    if (w == NULL)
        return NULL;
    off = (ph_i16) DISPLAY_TO_WORLD (offset);
    w->type = EL_WEAPON;
    w->side = (ph_u8) side;
    w->flags = EF_FINITE;
    w->life = w->life0 = life;
    w->hit_points = d->w_hits;
    w->damage = d->w_damage;
    w->radius = 2;
    /* 0..63: callers may pass facing * 4 + an offset (the C64's fighter
     * velocity table has 64 rows; test_fuzz checks) */
    w->angle = angle = NORMALIZE_ANGLE (angle);
    w->speed = speed;
    w->flags = EF_FINITE | EF_RACE;
    w->shape = SH_DOT;
    w->color = 7;
    b64_place (w, (ph_i16) (ship->x + ph_cosine (angle, off)),
            (ph_i16) (ship->y + ph_sine (angle, off)));
    ph_velocity_set_angle (&w->vel, speed, angle);
    return w;
}

b64_element *b64_spawn (ph_u8 side, ph_u8 angle, ph_u8 offset,
        ph_i16 speed, ph_u16 life)
{
    return spawn_weapon (&g_battle, side, angle, offset, speed, life);
}

/* turn `e` one facing (4 angle units) toward `t` - UQM TrackShip */
/* C64: b64_track in math_c64.s */
#ifndef __CC65__
void b64_track (b64_element *e, const b64_element *t)
{
    ph_i16 dx, dy;
    ph_u8 want, delta;
    dx = b64_wrap_dx ((ph_i16) (t->x - e->x));
    dy = b64_wrap_dy ((ph_i16) (t->y - e->y));
    want = ph_arctan (dx, dy);
    if (want == FULL_CIRCLE)
        return;
    delta = NORMALIZE_ANGLE (want - e->angle);
    if (delta == 0)
        return;
    if (delta < 4 || delta > FULL_CIRCLE - 4)
        e->angle = want;
    else if (delta < HALF_CIRCLE)
        e->angle = NORMALIZE_ANGLE (e->angle + 4);
    else
        e->angle = NORMALIZE_ANGLE (e->angle - 4);
}
#endif

#ifndef __CC65__                    /* C64: math_c64.s */
b64_element *b64_enemy (ph_u8 side)
{
    b64_battle *b = &g_battle;
    b64_ship *o = B64_SHIP (b, side ^ 1);
    if (!o->active || o->boom || o->hyper)
        return NULL;
    return B64_EL (b, o->elem);
}
#endif

/* ---------------------------------------------------------------------- */
/*  per-frame weapon behaviour                                              */
/* ---------------------------------------------------------------------- */

#ifndef __CC65__                    /* C64: move_c64.s */
ph_u8 b64_wp_idx[B64_MAX_ELEMENTS], b64_wp_n;

void b64_wp_list (void)
{
    ph_u8 i;
    b64_wp_n = 0;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        const b64_element *e = &g_battle.el[i];
        if (e->type == EL_FIGHTER || (e->type == EL_WEAPON
                && (e->flags & (EF_HOMING | EF_FADE | EF_ACCEL | EF_RACE))))
            b64_wp_idx[b64_wp_n++] = i;
    }
}
#endif

/* (on g_battle, like b64_move_all: b == &g_battle) */
/* weapon / fighter behaviour, one element (wp_e) at a time: the loop
 * and the fighters' steering per frame are in asm on the C64
 * (math_c64.s); these parts stay in C */
b64_element *wp_e, *wp_t;

void wp_weapon (void)                   /* nuke speed, plasma fade, homing */
{
    b64_element *e = wp_e;
    ph_u8 changed = 0;
    if (e->flags & EF_ACCEL)
    {
        /* human nuke: speed = 40 + age * 4, max 80 */
        ph_i16 sp = (ph_i16) (e->speed + HUMAN_THRUST_SCALE);
        if (sp > HUMAN_MAX_MISSILE_SPEED)
            sp = HUMAN_MAX_MISSILE_SPEED;
        if (sp != e->speed)
        {
            e->speed = sp;
            changed = 1;
        }
    }
    if (e->flags & EF_FADE)
    {
        /* mycon plasma: 10 damage fading to 1 over its 143-frame
         * life (UQM: 11 plasma stages of 13 frames) */
        ph_u8 dmg = (ph_u8) (e->life / 13);
        if (dmg > 10) dmg = 10;
        if (dmg == 0) dmg = 1;
        e->damage = dmg;
        e->hit_points = dmg;
    }
    if ((e->flags & EF_HOMING) && e->track_reset)
    {
        if (e->track_wait)
            --e->track_wait;
        else
        {
            b64_element *t = b64_enemy (e->side);
            if (t != NULL)
            {
                b64_track (e, t);
                changed = 1;
            }
            e->track_wait = e->track_reset;
        }
    }
    if (changed)
        ph_velocity_set_angle (&e->vel, e->speed, e->angle);
}

#ifndef __CC65__                        /* C64: math_c64.s */
void wp_race (void)                     /* race code element wp_e */
{
    race_tick (wp_e);
}
#endif

void wp_dock (void)                     /* fighter wp_e home: crew + 1 */
{
    b64_ship *mom = B64_SHIP (&g_battle, wp_e->side);
    if (mom->crew < mom->d->max_crew)
        ++mom->crew;
    wp_e->type = EL_FREE;
}

void wp_fire (void)                     /* fighter wp_e lasers wp_t */
{
    b64_add_line (wp_e, wp_t->x, wp_t->y, 13);
    b64_damage_ship (&g_battle, wp_t->side, 1);
    wp_e->aux = FIGHTER_WEAPON_WAIT;
}

#ifdef __CC65__
/* the fighters' velocity per angle (vector_w .. incr_h of ph_velocity):
 * math_c64.s copies it in place of ph_velocity_set_angle */
extern ph_u8 wp_fvel[64][16];
typedef char w64_chk_vw[1 / !(offsetof (ph_velocity, vector_w) - 1)];
typedef char w64_chk_vsz[1 / !(sizeof (ph_velocity) - 17)];
typedef char w64_chk_ev[1 / !(offsetof (b64_element, vel) - 25)];

void wp_fvel_init (void)
{
    ph_velocity v;
    ph_u8 a;
    for (a = 0; a < 64; ++a)
    {
        ph_velocity_set_angle (&v, FIGHTER_SPEED, a);
        memcpy (wp_fvel[a], &v.vector_w, 16);
    }
}
#endif

#ifndef __CC65__                        /* C64: math_c64.s */
void weapons64_preprocess (b64_battle *b)
{
    b64_element *e;
    ph_u8 k, n;
    b64_wp_list ();
    n = b64_wp_n;
    for (k = 0; k < n; ++k)
    {
        e = wp_e = B64_EL (b, b64_wp_idx[k]);
        if (e->type == EL_WEAPON)
        {
            if (e->flags & EF_RACE)
                wp_race ();
            if (e->type == EL_WEAPON
                    && (e->flags & (EF_ACCEL | EF_FADE | EF_HOMING)))
                wp_weapon ();
        }
        else if (e->type == EL_FIGHTER)
        {
            b64_ship *mom = B64_SHIP (b, e->side);
            b64_element *t;
            if (e->life < ONE_WAY_FLIGHT)
                e->flags |= EF_RETURN;
            if (e->flags & EF_RETURN)
                t = (mom->active && !mom->boom) ? B64_EL (b, mom->elem) : NULL;
            else
                t = b64_enemy (e->side);
            if (t == NULL)
                continue;
            wp_t = t;
            b64_track (e, t);
            ph_velocity_set_angle (&e->vel, FIGHTER_SPEED, e->angle);
            if (e->aux)
                --e->aux;
            if (e->flags & EF_RETURN)
            {
                if (b64_dist (e, t) < 24)
                    wp_dock ();
            }
            else if (e->aux == 0
                    && b64_dist (e, t) < FIGHTER_LASER_RANGE)
                wp_fire ();
        }
    }
}
#else
typedef char w64_chk_fspeed[1 / !(FIGHTER_SPEED - 32)];
typedef char w64_chk_oneway[1 / !(ONE_WAY_FLIGHT - 125)];
typedef char w64_chk_range[1 / !(FIGHTER_LASER_RANGE - 44)];
#endif

/* ---------------------------------------------------------------------- */
/*  firing                                                                  */
/* ---------------------------------------------------------------------- */

/* firing for weapons64_postprocess (the asm one on the C64 calls these):
 * ship wp_side, special button newly pressed: wp_pressed */
ph_u8 wp_side, wp_pressed;

ph_u8 wp_fire_primary (void)
{
    return (ph_u8) (race_fire (wp_side) != 0);
}

ph_u8 wp_fire_special (void)
{
    return (ph_u8) (race_special (wp_side) != 0);
}

#ifdef __CC65__                         /* C64: math_c64.s */
typedef char w64_chk_ww[1 / !(offsetof (b64_ship_desc, weapon_wait) - 11)];
typedef char w64_chk_sw[1 / !(offsetof (b64_ship_desc, special_wait) - 12)];
typedef char w64_chk_wc[1 / !(offsetof (b64_ship_desc, weapon_cost) - 13)];
typedef char w64_chk_sc[1 / !(offsetof (b64_ship_desc, special_cost) - 14)];
typedef char w64_chk_wct[1 / !(offsetof (b64_ship, weapon_counter) - 11)];
typedef char w64_chk_sct[1 / !(offsetof (b64_ship, special_counter) - 12)];
typedef char w64_chk_pi[1 / !(offsetof (b64_ship, prev_input) - 9)];
typedef char w64_chk_sfx[1 / !(offsetof (b64_battle, sfx) - 1427)];
#else
void weapons64_postprocess (b64_battle *b, int side)
{
    b64_ship *s = B64_SHIP (b, side);
    const b64_ship_desc *d = s->d;
    ph_u8 pressed = (ph_u8) ((s->status & SS_SPECIAL)
            && !(s->prev_input & SS_SPECIAL));

    if (s->shield)
        --s->shield;

    /* primary weapon (UQM ship_postprocess) */
    if (s->weapon_counter)
        --s->weapon_counter;
    else if ((s->status & SS_WEAPON) && s->energy >= d->weapon_cost)
    {
        wp_side = (ph_u8) side;
        if (wp_fire_primary ())
        {
            s->energy = (ph_u8) (s->energy - d->weapon_cost);
            s->cloaked = 0;                  /* firing reveals Ilwrath */
            b->sfx |= (ph_u8) (side ? SFX_FIRE1 : SFX_FIRE0);
        }
        s->weapon_counter = d->weapon_wait;
    }

    /* special (race postprocess, same counter / energy rule) */
    if (s->special_counter)
        --s->special_counter;
    else if ((s->status & SS_SPECIAL) && s->energy >= d->special_cost)
    {
        wp_side = (ph_u8) side;
        wp_pressed = pressed;
        if (wp_fire_special ())
        {
            if (s->active && !s->boom)
            {
                s->energy = (ph_u8) (s->energy - d->special_cost);
                b->sfx |= (ph_u8) (SFX_SPECIAL | (side ? SFX_SPEC1 : 0));
            }
            s->special_counter = d->special_wait;
        }
    }
}
#endif

void weapons64_ship_died (b64_battle *b, int side)
{
    ph_u8 i;
    B64_SHIP (b, side)->shield = 0;
    B64_SHIP (b, side)->cloaked = 0;
    /* fighters lose their carrier */
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        b64_element *e = B64_EL (b, i);
        if (e->type == EL_FIGHTER && e->side == (ph_u8) side)
            e->flags |= EF_RETURN;
    }
}

/* race code's straight laser (race64.h).  C64: math_c64.s, the same
 * 16-bit math (cc65's 32-bit runtime would cost the race slots) */
#ifndef __CC65__
#include "races/rmath.h"

b64_element *b64_laser (ph_u8 side, ph_u8 angle, signed char perp_off,
        ph_u8 range, ph_u8 color)
{
    b64_element *me = B64_EL (&g_battle, B64_SHIP (&g_battle, side)->elem);
    b64_element *t = b64_enemy (side), org;
    ph_i16 c = ph_cosine (angle, 64), sn = ph_sine (angle, 64);
    ph_i16 along = range, perp, dx, dy, v;
    if (perp_off)
    {
        dx = (ph_i16) (sn * perp_off);
        dy = (ph_i16) (c * perp_off);
        b64_place (&org, (ph_i16) (me->x - r_asr (dx, 4)),
                (ph_i16) (me->y + r_asr (dy, 4)));
        me = &org;
    }
    if (t != NULL)
    {
        /* enemy relative to the beam, UQM px (in 2 px steps: 16-bit
         * math, |d| <= 256 * 64 * 1.42 < 32768) */
        dx = b64_wrap_dx ((ph_i16) (t->x - me->x));
        dx = r_asr (dx, ONE_SHIFT + 1);
        dy = b64_wrap_dy ((ph_i16) (t->y - me->y));
        dy = r_asr (dy, ONE_SHIFT + 1);
        v = (ph_i16) (dx * c + dy * sn);
        along = r_asr (v, 5);
        v = (ph_i16) (dx * sn - dy * c);
        perp = r_asr (v, 5);
        if (perp < 0)
            perp = (ph_i16) -perp;
        if (along >= 0 && along <= range
                && perp <= (ph_i16) (t->radius << 2) + 2)
            range = (ph_u8) along;
        else
            t = NULL;
    }
    dx = (ph_i16) (c * range);
    dy = (ph_i16) (sn * range);
    b64_add_line (me, (ph_i16) (me->x + r_asr (dx, 4)),
            (ph_i16) (me->y + r_asr (dy, 4)), color);
    return t;
}
#endif
