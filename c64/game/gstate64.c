/*
 *  gstate64.c - the game state flags (UQM's globdata.c), the fleet part
 *  of ActivateStarShip (build.c) and square_root.  See gstate64.h; a new
 *  game is gnew64.c.
 *
 *  Strict C89.
 */

#include "gstate64.h"

#ifndef __CC65__
uqm_game g_uqm;
#else
/* the game state fits in the resident block, after res_state (a
 * division by zero if not) */
typedef char gs_chk_end[1 / !!((RES_END - RES_GAME) / sizeof (uqm_game))];
typedef char gs_chk_res[1 / !!((RES_GAME - RES_STATE) / sizeof (res_state))];
#endif

/* UQM's getGameState: a field of up to 8 bits, over at most two bytes */
ph_u8
getGameState (ph_u16 startBit, ph_u16 endBit)
{
    ph_u8 lo = (ph_u8) (startBit & 7);
    ph_u8 w = (ph_u8) (endBit - startBit + 1);
    ph_u16 v;

    v = (ph_u16) (g_uqm.state[startBit >> 3] >> lo);
    if ((startBit >> 3) != (endBit >> 3))
        v |= (ph_u16) g_uqm.state[endBit >> 3] << (ph_u8) (8 - lo);
    return (ph_u8) (v & ((1u << w) - 1u));
}

void
setGameState (ph_u16 startBit, ph_u16 endBit, ph_u8 val)
{
    ph_u8 lo = (ph_u8) (startBit & 7);
    ph_u8 w = (ph_u8) (endBit - startBit + 1);
    ph_u8 *p = &g_uqm.state[startBit >> 3];

    p[0] = (ph_u8) ((p[0] & (ph_u8) ~(((1u << w) - 1u) << lo))
            | (ph_u8) (val << lo));
    if ((startBit >> 3) < (endBit >> 3))
    {
        ph_u8 hi = (ph_u8) ((endBit & 7) + 1);

        p[1] = (ph_u8) ((p[1] & (ph_u8) ~((1u << hi) - 1u))
                | (ph_u8) (val >> (ph_u8) (8 - lo)));
    }
}

ph_u32
getGameState32 (ph_u16 startBit)
{
    ph_u32 v = 0;
    ph_u8 shift;

    for (shift = 0; shift < 32; shift += 8, startBit += 8)
        v |= (ph_u32) getGameState (startBit, startBit + 7) << shift;
    return v;
}

void
setGameState32 (ph_u16 startBit, ph_u32 val)
{
    ph_u8 i;

    for (i = 0; i < 4; ++i, val >>= 8, startBit += 8)
        setGameState (startBit, startBit + 7, (ph_u8) val);
}

ph_i16
ActivateStarShip (ph_u8 which_ship, ph_i16 state)
{
    fleet64 *f;

    if (which_ship >= NUM_AVAILABLE_RACES)
        return 0;
    f = &g_uqm.fleet[which_ship];
    switch (state)
    {
        case SPHERE_KNOWN:
            return (ph_i16) f->known_strength;
        case SPHERE_TRACKING:
            if (f->actual_strength == 0)
            {
                if (f->allied_state == DEAD_GUY)
                    return 0;
            }
            else if (f->known_strength == 0
                    && f->actual_strength != INFINITE_RADIUS)
            {
                f->known_strength = 1;
                f->known_x = f->loc_x;
                f->known_y = f->loc_y;
            }
            return which_ship;
        case CHECK_ALLIANCE:
            return f->allied_state;
        case SET_ALLIED:
        case SET_NOT_ALLIED:
            if (f->allied_state != DEAD_GUY)
                f->allied_state = state == SET_ALLIED ? GOOD_GUY : BAD_GUY;
            break;
    }
    return 0;
}

/* UQM's square_root (libs/math/sqrt.c) */
ph_u16
square_root (ph_u32 value)
{
    ph_u16 sig_word, mask, result, shift;

    if ((sig_word = (ph_u16) (value >> 16)) > 0)
    {
        ph_u32 mask_squared, result_shift, remainder;

        for (mask = 1u << 15, shift = 31; !(mask & sig_word);
                mask >>= 1, --shift)
            ;
        shift >>= 1;
        mask = (ph_u16) (1u << shift);
        result = mask;
        mask_squared = result_shift = (ph_u32) mask << shift;
        value -= mask_squared;
        while (mask >>= 1)
        {
            mask_squared >>= 2;
            if ((remainder = result_shift + mask_squared) > value)
                result_shift >>= 1;
            else
            {
                value -= remainder;
                result_shift = (result_shift >> 1) + mask_squared;
                result |= mask;
            }
        }
        return result;
    }
    else if ((sig_word = (ph_u16) value) > 0)
    {
        ph_u16 mask_squared, result_shift, remainder;

        for (mask = 1u << 15, shift = 15; !(mask & sig_word);
                mask >>= 1, --shift)
            ;
        shift >>= 1;
        mask = (ph_u16) (1u << shift);
        result = mask;
        mask_squared = result_shift = (ph_u16) (mask << shift);
        sig_word -= mask_squared;
        while (mask >>= 1)
        {
            mask_squared >>= 2;
            if ((remainder = (ph_u16) (result_shift + mask_squared))
                    > sig_word)
                result_shift >>= 1;
            else
            {
                sig_word -= remainder;
                result_shift = (ph_u16) ((result_shift >> 1) + mask_squared);
                result |= mask;
            }
        }
        return result;
    }
    return 0;
}
