/*
 *  umgah.c - Umgah Drone (race64.h), from UQM umgah/umgah.c (GPL).
 *
 *  Weapon (free, every frame): the antimatter cone in front of the ship,
 *  46 UQM px long and 34 wide, 1 damage per frame to the enemy ship
 *  inside it.
 *  Special (1 energy, while held): retro jump, 40 UQM px straight
 *  back in one frame, then dead stop (umgah_preprocess / postprocess).
 *  The battery refills all at once every 150 frames (table).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "rmath.h"

#define CONE_LEN    46                      /* UQM px */
#define CONE_HALF   17
#define JUMP_DIST   DISPLAY_TO_WORLD (40)
#define R_JUMPED    0                       /* xs.r: zero velocity in post */

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *me = B64_EL (&g_battle, s->elem), *t;
    ph_u8 angle = FACING_TO_ANGLE (s->facing);
    ph_i16 c = ph_cosine (angle, 64), sn = ph_sine (angle, 64);
    ph_i16 dx, dy, along, perp, ex, ey, v;

    /* the cone's two edges */
    v = (ph_i16) (c * CONE_LEN);
    ex = (ph_i16) (me->x + r_asr (v, 4));
    v = (ph_i16) (sn * CONE_LEN);
    ey = (ph_i16) (me->y + r_asr (v, 4));
    dx = (ph_i16) (sn * CONE_HALF);
    dx = r_asr (dx, 4);
    dy = (ph_i16) (c * CONE_HALF);
    dy = r_asr (dy, 4);
    b64_add_line (me, (ph_i16) (ex - dx), (ph_i16) (ey + dy),
            (g_battle.frame & 1) ? C_LTBLUE : C_CYAN);
    b64_add_line (me, (ph_i16) (ex + dx), (ph_i16) (ey - dy),
            (g_battle.frame & 1) ? C_CYAN : C_LTBLUE);

    t = b64_enemy (side);
    if (t == NULL)
        return 1;
    /* UQM px in 2 px steps: 16-bit math (laser.h) */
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
    if (along > 0 && along <= CONE_LEN + (t->radius << 2)
            && perp <= along * CONE_HALF / CONE_LEN + (t->radius << 2))
        b64_damage_ship (&g_battle, side ^ 1, s->d->w_damage);
    return 1;
}

/* umgah_preprocess: the retro jump */
static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 a;
    if (s->thrust_wait == 0 && (in & B64_SPECIAL)
            && s->energy >= s->d->special_cost)
    {
        s->energy = (ph_u8) (s->energy - s->d->special_cost);
        a = (ph_u8) (FACING_TO_ANGLE (s->facing) + HALF_CIRCLE);
        ph_velocity_delta (&B64_EL (&g_battle, s->elem)->vel,
                ph_cosine (a, WORLD_TO_VELOCITY (JUMP_DIST)),
                ph_sine (a, WORLD_TO_VELOCITY (JUMP_DIST)));
        s->status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
        g_battle.xs[side].r[R_JUMPED] = 1;
    }
    return in;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* umgah_postprocess: stop dead after the jump */
static void post (ph_u8 side)
{
    if (g_battle.xs[side].r[R_JUMPED])
    {
        g_battle.xs[side].r[R_JUMPED] = 0;
        B64_SHIP (&g_battle, side)->special_counter = 0;
        ph_velocity_zero (&B64_EL (&g_battle,
                B64_SHIP (&g_battle, side)->elem)->vel);
    }
}

/* umgah_intelligence, reduced: the cone is free and wide, so fire it
 * whenever the enemy is near and not behind (the general computer
 * player only fires a shot aimed within 2 angle steps); retro jump when
 * the enemy is behind (UQM's use: never to dodge, which carried the
 * Drone out of its own reach).  Host trials, CPU vs CPU: 0 -> 17 wins
 * in 120 against fleets of the first eight races, 0 -> 25 in 60 against Zoq-Fot-Pik */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    (void) side;
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_ds < 120 && ai_err < 12)
        in |= B64_WEAPON;
    if (ai_err > 24 && ai_ds < 100)
        in |= B64_SPECIAL;
    return in;
}

/* the antimatter cone's shimmer (UQM animates the cone image): sparks at
 * random places between its two edges (the lines fire drew this frame).
 * Drawing only: its own generator, not the battle's, seeded by the frame
 * (no state: an overlay's statics restart each time it is loaded) */
static const ph_u8 m_px[1] = { 0x80 };

static void draw (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_element *me;
    ph_i16 x1, y1, a, b;
    ph_u16 spark = (ph_u16) (g_battle.frame * 0x9E37u);
    ph_u8 k;
    if (!s->active || s->boom)
        return;
    me = B64_EL (&g_battle, s->elem);
    if (race_line_from (me, C_LTBLUE) == NULL)
        return;
    x1 = race_ldx;
    y1 = race_ldy;
    if (race_line_from (me, C_CYAN) == NULL)
        return;
    for (k = 0; k < 6; ++k)
    {
        spark = (ph_u16) (spark * 75u + 74u);
        a = (ph_i16) (((spark >> 8) & 15) + 1);   /* 1..16: along */
        b = (ph_i16) ((spark >> 4) & 15);         /* 0..15: across */
        race_plot ((ph_u8) (me->px + r_asr ((ph_i16) (a * ((x1 << 4)
                        + (race_ldx - x1) * b)), 8)),
                (ph_i16) (me->py + r_asr ((ph_i16) (a * ((y1 << 4)
                        + (race_ldy - y1) * b)), 8)),
                m_px, 1, (k & 1) ? C_WHITE : C_LTBLUE);
    }
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty21.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_umgah =
{
    NULL, NULL, pre, fire, special, post, NULL, NULL, NULL, NULL, ai, ditty_21, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
