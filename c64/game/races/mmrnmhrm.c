/*
 *  mmrnmhrm.c - Mmrnmhrm X-Form (race64.h), from UQM mmrnmhrm/mmrnmhrm.c
 *  (GPL).
 *
 *  X-Form weapon (1 energy, every frame): twin lasers from the wings
 *  (10 UQM px either side), 125 + 16 px long, 1 damage each.
 *  Special (10 energy: a full battery): transform.  The Y-Wing fires two
 *  homing missiles (facing -1 / +1, speed 20 px, life 40, damage 1,
 *  turning every 6 frames) every 21 frames and flies fast (thrust 10 up
 *  to 50) but turns slowly (every 15 frames); its battery regenerates
 *  1 instead of 2.  Each form keeps its own handling: a VUX limpet that
 *  sticks to one form does not slow the other (UQM swaps the two
 *  CHARACTERISTIC_STUFF).  The Y-Wing sprites are the second form
 *  (race64.h, alt_frames in RALT).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#ifdef __CC65__
#pragma rodata-name (push, "RALT")
#endif
#include "../../data/ships/alt14.h"
#ifdef __CC65__
#pragma rodata-name (pop)
#endif

#define MMRNMHRM_OFFSET 16
#define LASER_RANGE     (125 + MMRNMHRM_OFFSET)
#define WING_OFFS       10
#define MISSILE_SPEED   DISPLAY_TO_WORLD (20)
#define MISSILE_LIFE    40
#define TRACK_WAIT      5

/* the other form's handling, xs.r[0..6] (Y-Wing at first): energy
 * regeneration, energy wait, max thrust, thrust increment, turn wait,
 * thrust wait, weapon wait */
static const ph_u8 ywing[7] = { 1, 6, 50, 10, 14, 0, 20 };

/* swap the form's handling: energy_regen .. weapon_wait, seven bytes in
 * a row of b64_ship_desc, with the other form's in xs.r[0..6] */
static void swap (ph_u8 side)
{
    ph_u8 *p = (ph_u8 *) &g_battle.sd[side].energy_regen;
    ph_u8 *r = g_battle.xs[side].r, i, t;
    for (i = 0; i < 7; ++i)
    {
        t = p[i];
        p[i] = r[i];
        r[i] = t;
    }
}
typedef char mm_chk_ww[1 / !(offsetof (b64_ship_desc, weapon_wait)
        - offsetof (b64_ship_desc, energy_regen) - 6)];

static void enter (ph_u8 side)
{
    ph_u8 i;
    for (i = 0; i < 7; ++i)
        g_battle.xs[side].r[i] = ywing[i];
}

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *w;
    ph_u8 angle = FACING_TO_ANGLE (s->facing), i, n = 0;
    signed char off;
    if (!g_battle.xs[side].form)
    {
        for (off = -WING_OFFS; off <= WING_OFFS; off += 2 * WING_OFFS)
            if (b64_laser (side, angle, off, LASER_RANGE,
                    C_LTRED) != NULL)
                b64_damage_ship (&g_battle, side ^ 1, 1);
        return 1;
    }
    for (i = 0; i < 2; ++i)
    {
        w = b64_spawn (side, FACING_TO_ANGLE ((s->facing + (i ? 1 : 15)) & 15),
                4, MISSILE_SPEED, MISSILE_LIFE);
        if (w == NULL)
            break;
        w->damage = 1;
        w->hit_points = 1;
        w->shape = SH_SMALL;
        w->color = C_YELLOW;
        w->track_wait = TRACK_WAIT;
        ++n;
    }
    return n != 0;
}

/* missile_preprocess */
static void tick (b64_element *e)
{
    b64_element *t;
    if (e->track_wait)
    {
        --e->track_wait;
        return;
    }
    e->track_wait = TRACK_WAIT;
    t = b64_enemy (e->side);
    if (t == NULL)
        return;
    b64_track (e, t);
    ph_velocity_set_angle (&e->vel, MISSILE_SPEED, e->angle);
}

/* mmrnmhrm_preprocess / postprocess: transform */
static ph_u8 special (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_xship *x = &g_battle.xs[side];
    x->form ^= 1;
    swap (side);
    s->weapon_counter = 0;
    if (x->form)
        s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
    else if (s->status & (SS_AT_MAX | SS_BEYOND_MAX))
        s->status |= SS_AT_MAX | SS_BEYOND_MAX;
    return 1;
}

/* mmrnmhrm_intelligence, reduced: host trials (CPU vs CPU, 120 battles
 * against fleets of the first eight races) won 104 staying in the X-Form and at most 87
 * with any use of the Y-Wing (it turns only every 15 frames, which the
 * general computer player steers badly; the transform also empties the
 * battery): stay an X-Form, and turn back from a Y-Wing on a full
 * battery */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_SPECIAL;
    if (g_battle.xs[side].form
            && B64_SHIP (&g_battle, side)->energy
               >= g_battle.sd[side].special_cost)
        in |= B64_SPECIAL;
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty14.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_mmrnmhrm =
{
    alt_frames, enter, NULL, fire, special, NULL, tick, NULL, NULL, NULL, ai, ditty_14, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
