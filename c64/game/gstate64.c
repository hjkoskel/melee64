/*
 *  gstate64.c - the game state flags (UQM's globdata.c), the fleet part
 *  of ActivateStarShip (build.c) and square_root.  See gstate64.h; a new
 *  game is gnew64.c.
 *
 *  Strict C89.
 */

#include "gstate64.h"
#include "worlds64.h"

#ifndef __CC65__
#include <stdio.h>
#include <stdlib.h>

uqm_game g_uqm;
wl_state g_wl;                      /* (the C64's: at RES_WORLDS)      */
#else
/* the worlds' list fits below the resident block */
typedef char wl_chk_size[1 / !(sizeof (wl_state) - (RES_BASE - RES_WORLDS))];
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

#ifndef __CC65__
/* GET_GS1, GET_GS2 on the host: the field is within that many bytes */
ph_u8
gs_check (ph_u16 startBit, ph_u16 endBit, ph_u8 bytes)
{
    if ((endBit >> 3) - (startBit >> 3) >= bytes)
    {
        fprintf (stderr, "GET_GS%u: bits %u..%u\n", bytes, startBit, endBit);
        abort ();
    }
    return getGameState (startBit, endBit);
}
#endif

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

/* (C64FULLUQMPORT.md section 5.6: what a program never calls is left out
 * of it: GS_NO_* below) */
#ifdef __CC65__
#if defined (PRG_LANDER) || defined (PRG_ORBIT) || defined (PRG_HYPER)
#define GS_NO_STATE32
#endif
#if defined (PRG_LANDER) || defined (PRG_ORBIT)
#define GS_NO_TO_UNIVERSE
#endif
#if defined (PRG_LANDER) || (defined (PRG_ORBIT) && !defined (OR_RCHK))
#define GS_NO_ESC_SET
#endif
#ifdef PRG_LANDER
#define GS_NO_ACTIVATE                  /* ActivateStarShip */
#define GS_NO_TO_LOG
#endif
#endif

#ifndef GS_NO_STATE32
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
#endif

#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) && !defined (GS_NO_ESC_SET)
void
esc_set (ph_u8 i, ph_u8 race, ph_u8 crew, ph_u8 name)
{
    name = (ph_u8) (name - 5);          /* NAME_OFFSET */
    g_uqm.escort_race[i] = (ph_u8) (race | name << 5);
    g_uqm.escort_crew[i] = (ph_u8) (crew | (name & 8) << 4
            | (name & 16) << 2);
}
#endif

#ifndef GS_NO_ACTIVATE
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
        case FEASIBILITY_STUDY:
            return (ph_i16) (MAX_BUILT_SHIPS - g_uqm.n_escorts);
        case SET_ALLIED:
        case SET_NOT_ALLIED:
            if (f->allied_state != DEAD_GUY)
                f->allied_state = state == SET_ALLIED ? GOOD_GUY : BAD_GUY;
            break;
    }
    return 0;
}
#endif

/* UQM's square_root (libs/math/sqrt.c; the C64's: sqrt_c64.s) */
#ifndef __CC65__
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
#endif

/* --- units.h: logical and universe coordinates ---------------------- */

/* On the C64 in exact forms with cc65's 16 x 16 multiply and 32 / 16
 * divide (its quotient must fit 16 bits; the remainder comes in the
 * high word, cast off): the common factor 10 out of
 * the LOGX_TO_UNIVERSE fraction, the whole part split off the
 * UNIVERSE_TO_LOG ones (99840 = 15 * 6250 + 6090, 12000 = 19 * 625 +
 * 125).  Checked against the plain forms over the ranges they are used
 * in; outside them, the plain forms. */
#ifdef __CC65__
#include <cc65.h>
#endif

#if !defined (PRG_SOLARSYS) && !defined (GS_NO_TO_UNIVERSE)  /* (SOLARSYS: unused) */
#ifdef __CC65__
#ifndef PRG_HYPER                  /* (HYPER: cv_div in hy_c64.s) */
/* lx * 625, lx in 0 .. 0x3FFFF */
static ph_u32 mul625 (ph_i32 lx)
{
    return umul16x16r32 ((ph_u16) lx, 625)
            + ((ph_u32) ((ph_u16) (lx >> 16) * 625u) << 16);
}
#endif
#endif

#if defined(__CC65__) && defined(PRG_HYPER)
/* hy_c64.s: (l * 625 + cv_add) / cv_den, l < 2^18 */
extern ph_u16 cv_add, cv_den;     /* (zero page) */
#pragma zpsym ("cv_add")
#pragma zpsym ("cv_den")
ph_u16 __fastcall__ cv_div (ph_u32 l);
ph_u16 __fastcall__ cv_lx (ph_u32 l);   /* the same, X's and Y's, from */
ph_u16 __fastcall__ cv_ly (ph_u32 l);   /* the last when l is near it  */
#define CV_DIV(l, a, d) (cv_add = (a), cv_den = (d), cv_div (l))
#else
#define CV_DIV(l, a, d) ((ph_u16) udiv32by16r16 (mul625 (l) + (a), (d)))
#endif

ph_i16
LOGX_TO_UNIVERSE (ph_i32 lx)
{
#if defined(__CC65__) && defined(PRG_HYPER)
    if (lx >= 0 && lx < 0x40000L)
        return (ph_i16) cv_lx (lx);
#elif defined(__CC65__)
    /* the last one again (the flagship's, several times a frame) */
    static ph_i32 last = -1;
    static ph_i16 res;
    if (lx == last)
        return res;
    if (lx >= 0 && lx < 0x40000L)
    {
        last = lx;
        return res = (ph_i16) CV_DIV (lx, 4992, 9984);
    }
#endif
    return (ph_i16) ((lx * UNIVERSE_UNITS_X + (LOG_UNITS_X >> 1))
            / LOG_UNITS_X);
}

ph_i16
LOGY_TO_UNIVERSE (ph_i32 ly)
{
#if defined(__CC65__) && defined(PRG_HYPER)
    if (ly >= 0 && ly < 0x40000L)
        return (ph_i16) (MAX_Y_UNIVERSE - cv_ly (ly));
#elif defined(__CC65__)
    static ph_i32 last = -1;
    static ph_i16 res;
    if (ly == last)
        return res;
    if (ly >= 0 && ly < 0x40000L)
    {
        last = ly;
        return res = (ph_i16) (MAX_Y_UNIVERSE - CV_DIV (ly, 6000, 12000));
    }
#endif
    return (ph_i16) (MAX_Y_UNIVERSE - (ly * UNIVERSE_UNITS_Y
            + (LOG_UNITS_Y >> 1)) / LOG_UNITS_Y);
}
#endif /* !PRG_SOLARSYS && !GS_NO_TO_UNIVERSE */

#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) && !defined (GS_NO_TO_LOG)
ph_i32
UNIVERSE_TO_LOGX (ph_i16 ux)
{
#ifdef __CC65__
    if (ux >= 0)
        return (ph_i32) (umul16x16r32 (ux, 15) + (ph_u16) udiv32by16r16
                (umul16x16r32 (ux, 6090) + 3125, 6250));
#endif
    return ((ph_i32) ux * LOG_UNITS_X + (UNIVERSE_UNITS_X >> 1))
            / UNIVERSE_UNITS_X;
}
#endif

/* (SOLARSYS: the check's alone, for gnew64.c's new game, run once as
 * the program starts: prg.cfg ENTRY; no room there for the others) */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#define ENT_SOLARSYS
#endif

#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) && !defined (GS_NO_TO_LOG)
#ifdef ENT_SOLARSYS
#pragma code-name (push, "ENTCODE")
#endif
ph_i32
UNIVERSE_TO_LOGY (ph_i16 uy)
{
#ifdef __CC65__
    if (uy <= MAX_Y_UNIVERSE)
    {
        ph_u16 v = (ph_u16) (MAX_Y_UNIVERSE - uy);
        return (ph_i32) (umul16x16r32 (v, 19) + (ph_u16) udiv32by16r16
                (umul16x16r32 (v, 125) + 312, 625));
    }
#endif
    return ((ph_i32) (MAX_Y_UNIVERSE - uy) * LOG_UNITS_Y
            + (UNIVERSE_UNITS_Y >> 1)) / UNIVERSE_UNITS_Y;
}
#ifdef ENT_SOLARSYS
#pragma code-name (pop)
#endif
#endif

/* --- libs/math/random.c --------------------------------------------- */

#define RAND_A 16807u
#define RAND_M 2147483647uL
#define RAND_Q 127773uL
#define RAND_R 2836u

#ifdef __CC65__
/* rand_c64.s: the step below, in assembler */
ph_u32 __fastcall__ tfb_step (ph_u32 s);
#endif

/* (RAND_FAST, LANDER's: rand_c64.s's, without the C's 32-bit copies) */
#ifndef RAND_FAST
ph_u32
TFB_Random (void)
{
    ph_u32 s = g_uqm.seed;

#ifdef __CC65__
    s = tfb_step (s);               /* (all of it) */
#else
    s = RAND_A * (s % RAND_Q) - RAND_R * (s / RAND_Q);
    /* UQM's DWORD wraps at 32 bits (the C64's long does): the host's
     * unsigned long may be wider (LP64), the "negative" case then is
     * not UQM's */
    s &= 0xFFFFFFFFuL;
    if (s > RAND_M)
        s -= RAND_M;
    else if (!s)
        s = 1;
#endif
    g_uqm.seed = s;
#ifdef RNG_LOG
    {
        extern ph_u32 *rng_log;
        if (rng_log)
            *rng_log++ = s;
    }
#endif
    return s;
}
#endif
