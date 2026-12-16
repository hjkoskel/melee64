/*
 *  utwig.c - Utwig Jugger (race64.h), from UQM utwig/utwig.c (GPL).
 *
 *  Weapon: six lances in a fan of three pairs around the nose (speed
 *  120, life 10, damage 1).
 *  Special (held): the shield.  It costs 1 energy every 6 frames; a hit
 *  while it is up does no damage and charges the battery by the damage
 *  instead (the Jugger has no other energy regeneration).  No firing
 *  while the shield is up.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"

/* launch points (UQM px) of one side; the other side is mirrored */
static const signed char lx[3] = { 5, 13, 17 };
static const signed char ly[3] = { -18, -9, -4 };

static ph_u8 fire (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    const b64_ship_desc *d = s->d;
    b64_element *me = B64_EL (&g_battle, s->elem), *w;
    ph_u8 angle = FACING_TO_ANGLE (s->facing), a1 = angle + QUADRANT, i, n = 0;
    ph_i16 c0, s0, c1c0, s1s0, s1c0, c1s0;
    for (i = 0; i < 6; ++i)
    {
        c0 = (ph_i16) (lx[i >> 1] * 4);     /* DISPLAY_TO_WORLD */
        s0 = (ph_i16) (ly[i >> 1] * 4);
        c1c0 = ph_cosine (a1, c0);
        s1s0 = ph_sine (a1, s0);
        s1c0 = ph_sine (a1, c0);
        c1s0 = ph_cosine (a1, s0);
        w = b64_spawn (side, angle, 0, d->w_speed, d->w_life);
        if (w == NULL)
            break;
        w->color = C_YELLOW;
        if (i & 1)
            b64_place (w, (ph_i16) (me->x - c1c0 - s1s0),
                    (ph_i16) (me->y - s1c0 + c1s0));
        else
            b64_place (w, (ph_i16) (me->x + c1c0 - s1s0),
                    (ph_i16) (me->y + s1c0 + c1s0));
        ++n;
    }
    return n != 0;
}

/* utwig_preprocess: the shield while SPECIAL is held */
static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    if (!(in & B64_SPECIAL))
        s->special_counter = 0;
    else if (s->special_counter % (s->d->special_wait >> 1) == 0)
    {
        if (s->energy)
        {
            --s->energy;
            if (s->special_counter == 0)
                s->special_counter = s->d->special_wait;
        }
    }
    if (s->special_counter)
    {
        s->shield = 2;                      /* flashes; HUD "SHIELD" */
        if (s->weapon_counter == 0)
            ++s->weapon_counter;
    }
    return in;
}

static ph_u8 special (ph_u8 side)
{
    (void) side;
    return 0;                               /* all in pre */
}

/* utwig_collision: a hit on the shield is energy */
static ph_u8 damage (ph_u8 side, ph_u8 dmg)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 e;
    if (!s->special_counter)
        return dmg;
    e = (ph_u8) (s->energy + dmg);
    s->energy = e > s->d->max_energy ? s->d->max_energy : e;
    return 0;
}

/* utwig_intelligence, reduced: shield up against close weapons */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    in &= (ph_u8) ~B64_SPECIAL;
    if (ai_thr < 40 && B64_SHIP (&g_battle, side)->energy)
        in = (ph_u8) ((in & ~B64_WEAPON) | B64_SPECIAL);
    return in;
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty22.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_utwig =
{
    NULL, NULL, pre, fire, special, NULL, NULL, NULL, damage, NULL, ai, ditty_22, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
