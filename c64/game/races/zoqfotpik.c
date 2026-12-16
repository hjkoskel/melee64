/*
 *  zoqfotpik.c - Zoq-Fot-Pik Stinger (race64.h), from UQM
 *  zoqfot/zoqfot.c (GPL).
 *
 *  Weapon: spit (damage 1, life 10) that starts fast (13 frames * 8 =
 *  104 world units per frame) and slows by 8 every 3 frames, wobbling
 *  by one angle step once (spit_preprocess).
 *  Special (7 energy): the tongue licks out for 6 frames; the first
 *  thing it touches in that time takes 12 damage (tongue_collision).
 *  Reduced: the tongue is a beam to its tip, 18 UQM px ahead of the
 *  ship (the size of UQM's proboscis image), hitting the enemy ship.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

#define SPIT_FRAMES   13
#define SPIT_WAIT     2
#define TONGUE_DAMAGE 12
#define TONGUE_REACH  18                    /* UQM px ahead of the ship */
#define R_TONGUE      0                     /* xs.r: tongue frames left  */
#define R_LICKED      1                     /*       1: it hit already   */

static ph_u8 fire (ph_u8 side)
{
    const b64_ship_desc *d = B64_SHIP (&g_battle, side)->d;
    b64_element *w = b64_spawn (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            d->w_offset, DISPLAY_TO_WORLD (SPIT_FRAMES) << 1, d->w_life);
    if (w == NULL)
        return 0;
    w->shape = SH_SMALL;
    w->color = C_LTGREEN;
    w->aux = 0;                             /* frame index */
    w->track_wait = SPIT_WAIT;
    return 1;
}

/* spit_preprocess */
static void tick (b64_element *e)
{
    ph_u8 angle;
    if (e->track_wait)
    {
        --e->track_wait;
        return;
    }
    ++e->aux;
    angle = ph_velocity_travel_angle (&e->vel);
    if (e->aux == 1)
        angle = (ph_u8) (angle + (b64_rand (&g_battle) % 3) - 1);
    ph_velocity_set_angle (&e->vel,
            (ph_i16) (DISPLAY_TO_WORLD (SPIT_FRAMES - e->aux) << 1),
            NORMALIZE_ANGLE (angle));
    e->track_wait = SPIT_WAIT;
}

static ph_u8 special (ph_u8 side)
{
    b64_xship *x = &g_battle.xs[side];
    x->r[R_TONGUE] = B64_SHIP (&g_battle, side)->d->special_wait;
    x->r[R_LICKED] = 0;
    return 1;
}

/* the tongue, while it is out */
static void post (ph_u8 side)
{
    b64_xship *x = &g_battle.xs[side];
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem), *en, tip;
    ph_u8 angle = FACING_TO_ANGLE (s->facing);
    if (x->r[R_TONGUE] == 0)
        return;
    --x->r[R_TONGUE];
    tip.x = (ph_i16) (me->x + ph_cosine (angle, DISPLAY_TO_WORLD (TONGUE_REACH)));
    tip.y = (ph_i16) (me->y + ph_sine (angle, DISPLAY_TO_WORLD (TONGUE_REACH)));
    b64_add_line (me, tip.x, tip.y, C_LTRED);
    en = b64_enemy (side);
    if (en != NULL && !x->r[R_LICKED]
            && b64_dist (&tip, en) <= (ph_u16) (en->radius << 2) + 2)
    {
        x->r[R_LICKED] = 1;
        b64_damage_ship (&g_battle, side ^ 1, TONGUE_DAMAGE);
    }
}

/* zoqfotpik_intelligence, reduced: lick when the enemy is at the nose */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds < 60 && ai_err < 6)
        in |= B64_SPECIAL | B64_THRUST;
    AI_LOOSE_FIRE (in, side, 4);        /* the spray: host trials 17 -> 27 */
    return in;
}

/* the tongue, nearer UQM's image than one line: two pixels thick, with
 * a tip (drawing only) */
static const ph_u8 m_tip[3] = { 0x40, 0xE0, 0x40 };
static b64_line g_tl;

static void draw (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_element *me;
    const b64_line *l;
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    if ((l = race_line_from (me, C_LTRED)) == NULL)
        return;
    g_tl = *l;
    if ((race_ldx < 0 ? -race_ldx : race_ldx)
            >= (race_ldy < 0 ? -race_ldy : race_ldy))
    {
        if (++g_tl.y0 >= B64_ARENA_H)       /* mostly across: one lower */
            g_tl.y0 = 0;
        if (++g_tl.y1 >= B64_ARENA_H)
            g_tl.y1 = 0;
    }
    else
    {
        ++g_tl.x0;                          /* mostly up/down: one right */
        ++g_tl.x1;
    }
    rk_line (&g_tl);
    race_plot (l->x1, l->y1, m_tip, 3, C_RED);
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty24.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_zoqfotpik =
{
    NULL, NULL, NULL, fire, special, post, tick, NULL, NULL, NULL, ai, ditty_24, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
