/*
 *  physics64.c - fixed-point battle math for MELEE64.
 *
 *  Integer port of UQM's trans.c (sinetab, ARCTAN) and velocity.c
 *  (VELOCITY_DESC), GPL - see ../uqm/COPYING.  Behaviour is kept
 *  bit-identical to UQM; only types are made explicit for cc65.
 *
 *  Strict C89.
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "physics64.h"

#include <string.h>

/* (C64FULLUQMPORT.md section 5.6: what a program never calls is left out
 * of it) */
#ifdef __CC65__
#if defined (PRG_LANDER) || defined (PRG_ORBIT) || defined (PRG_SOLARSYS)
#define PH_NO_ANGLE         /* ph_velocity_set_angle, _set_vector */
#endif
#if defined (PRG_LANDER) || defined (PRG_ORBIT)
#define PH_NO_SQUARED
#endif
#ifdef PRG_ORBIT
#define PH_NO_VELOCITY      /* the velocity's (ORBIT: none of them) */
#endif
#endif

/* 16x16 -> 32 bit signed multiply: cc65's fast runtime helper on the C64
 * (the generic long multiply is several times slower); plain C elsewhere.
 * Results are identical. */
#if defined(__CC65__)
#include <cc65.h>
#define MUL16(a, b) imul16x16r32 ((int) (a), (int) (b))
#else
#define MUL16(a, b) ((ph_i32) (a) * (ph_i32) (b))
#endif

/* UQM trans.c sinetab: -cos(2*pi*k/64) * 16384, truncated like UQM's
 * FLT_ADJUST().  Angle 0 points UP (-y), 16 points RIGHT (+x), matching
 * ARCTAN below. */
const ph_i16 ph_sinetab[FULL_CIRCLE] =
{
    -16384, -16305, -16069, -15678, -15136, -14449, -13622, -12664,
    -11585, -10393,  -9102,  -7723,  -6269,  -4756,  -3196,  -1605,
         0,   1605,   3196,   4756,   6269,   7723,   9102,  10393,
     11585,  12664,  13622,  14449,  15136,  15678,  16069,  16305,
     16384,  16305,  16069,  15678,  15136,  14449,  13622,  12664,
     11585,  10393,   9102,   7723,   6269,   4756,   3196,   1605,
         0,  -1605,  -3196,  -4756,  -6269,  -7723,  -9102, -10393,
    -11585, -12664, -13622, -14449, -15136, -15678, -16069, -16305
};

/* UQM ARCTAN lookup (trans.c): 33 entries, index 0..32. */

#if !defined(__CC65__) || (defined(PH_C) && !defined(PH_SINE_ASM))
/* (C64: math_c64.s; PH_SINE_ASM: sine_c64.s) */
ph_i16 ph_sine (ph_u8 angle, ph_i16 magnitude)
{
    return (ph_i16) (MUL16 (ph_sinetab[NORMALIZE_ANGLE (angle)], magnitude)
            >> SIN_SHIFT);
}
#endif

/* (a << 5 + b/2) / b without 32-bit division when it fits in 16 bits */
#ifndef __CC65__                    /* C64: phys_c64.s */
static const ph_u8 atantab[33] =
{
    0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 5,
    5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 8, 8, 8
};

static ph_u8 atan_index (ph_u16 a, ph_u16 b)
{
    if (a < 0x0600 && b < 0x4000)        /* no 16-bit overflow */
        return (ph_u8) ((ph_u16) ((a << (CIRCLE_SHIFT - 1)) + (b >> 1)) / b);
    return (ph_u8) ((((ph_u32) a << (CIRCLE_SHIFT - 1)) + (ph_u32) (b >> 1))
            / (ph_u32) b);
}

ph_u8 ph_arctan (ph_i16 delta_x, ph_i16 delta_y)
{
    ph_i16 v1, v2;

    v1 = delta_x;
    v2 = delta_y;
    if (v1 == 0 && v2 == 0)
        return FULL_CIRCLE;

    if (v1 < 0)
        v1 = (ph_i16) -v1;
    if (v2 < 0)
        v2 = (ph_i16) -v2;
    if (v1 > v2)
        v1 = (ph_i16) (QUADRANT - atantab[atan_index ((ph_u16) v2, (ph_u16) v1)]);
    else
        v1 = (ph_i16) atantab[atan_index ((ph_u16) v1, (ph_u16) v2)];

    if (delta_x < 0)
        v1 = (ph_i16) (FULL_CIRCLE - v1);
    if (delta_y > 0)
        v1 = (ph_i16) (HALF_CIRCLE - v1);

    return NORMALIZE_ANGLE (v1);
}
#endif

#ifndef __CC65__                    /* C64: sqrt_c64.s */
ph_u16 ph_square_root (ph_u32 value)
{
    ph_u32 root = 0, bit = 1UL << 30;
    while (bit > value)
        bit >>= 2;
    while (bit != 0)
    {
        if (value >= root + bit)
        {
            value -= root + bit;
            root = (root >> 1) + bit;
        }
        else
            root >>= 1;
        bit >>= 2;
    }
    return (ph_u16) root;
}
#endif

#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_SQUARED)  /* C64: math_c64.s */
ph_u32 ph_velocity_squared (ph_i16 dx, ph_i16 dy)
{
    return (ph_u32) MUL16 (dx, dx) + (ph_u32) MUL16 (dy, dy);
}
#endif

/* ---------------------------------------------------------------------- */
/*  VELOCITY_DESC (velocity.c)                                              */
/* ---------------------------------------------------------------------- */

#define HIBYTE(w) ((ph_i16) (((w) >> 8) & 0xFF))
#define LOBYTE_S(w) ((ph_i16) (ph_s8) ((w) & 0xFF))
#define MAKE_WORD(lo, hi) ((ph_u16) (((ph_u16) (hi) << 8) | (ph_u16) (lo)))
#define VELOCITY_REMAINDER(v) ((v) & (VELOCITY_SCALE - 1))

#ifndef PH_NO_VELOCITY
void ph_velocity_zero (ph_velocity *v)
{
    memset (v, 0, sizeof (*v));
}
#endif

#ifndef __CC65__                    /* C64: phys_c64.s */
void ph_velocity_get_current (const ph_velocity *v, ph_i16 *pdx, ph_i16 *pdy)
{
    *pdx = (ph_i16) (WORLD_TO_VELOCITY (v->vector_w)
            + (v->fract_w - HIBYTE (v->incr_w)));
    *pdy = (ph_i16) (WORLD_TO_VELOCITY (v->vector_h)
            + (v->fract_h - HIBYTE (v->incr_h)));
}
#endif

/* UQM GetNextVelocityComponents(.., 1).  With one frame, error + fract
 * is < 64, so (e >> VELOCITY_SHIFT) is 0 or 1 and the UQM multiply by the
 * signed incr low byte reduces to adding it or not. */
#ifndef __CC65__                    /* C64: phys_c64.s */
void ph_velocity_get_next (ph_velocity *v, ph_i16 *pdx, ph_i16 *pdy)
{
    ph_u8 e;

    e = (ph_u8) (v->error_w + (ph_u8) v->fract_w);
    *pdx = v->vector_w;
    if (e >= VELOCITY_SCALE)
    {
        *pdx = (ph_i16) (*pdx + LOBYTE_S (v->incr_w));
        e = (ph_u8) (e - VELOCITY_SCALE);
    }
    v->error_w = e;

    e = (ph_u8) (v->error_h + (ph_u8) v->fract_h);
    *pdy = v->vector_h;
    if (e >= VELOCITY_SCALE)
    {
        *pdy = (ph_i16) (*pdy + LOBYTE_S (v->incr_h));
        e = (ph_u8) (e - VELOCITY_SCALE);
    }
    v->error_h = e;
}
#endif

/* Store one already-velocity-scaled component (shared by Set*). */
#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_VELOCITY)  /* C64: math_c64.s */
static void set_component (ph_i16 d, ph_i16 *vector, ph_i16 *fract,
        ph_u16 *incr)
{
    if (d >= 0)
    {
        *vector = (ph_i16) VELOCITY_TO_WORLD (d);
        *incr = MAKE_WORD (1, 0);
    }
    else
    {
        d = (ph_i16) -d;
        *vector = (ph_i16) -VELOCITY_TO_WORLD (d);
        *incr = MAKE_WORD (0xFF, VELOCITY_REMAINDER (d) << 1);
    }
    *fract = (ph_i16) VELOCITY_REMAINDER (d);
}
#endif

#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_ANGLE)  /* C64: math_c64.s */
void ph_velocity_set_angle (ph_velocity *v, ph_i16 magnitude, ph_u8 angle)
{
    ph_i16 dx, dy;

    v->travel_angle = NORMALIZE_ANGLE (angle);
    magnitude = (ph_i16) WORLD_TO_VELOCITY (magnitude);
    dx = ph_cosine (v->travel_angle, magnitude);
    dy = ph_sine (v->travel_angle, magnitude);
    set_component (dx, &v->vector_w, &v->fract_w, &v->incr_w);
    set_component (dy, &v->vector_h, &v->fract_h, &v->incr_h);
    v->error_w = v->error_h = 0;
}
#endif

#ifndef PH_NO_ANGLE
void ph_velocity_set_vector (ph_velocity *v, ph_i16 magnitude, ph_u8 facing)
{
    ph_velocity_set_angle (v, magnitude,
            FACING_TO_ANGLE (NORMALIZE_FACING (facing)));
}
#endif

/* UQM SetVelocityComponents.  Its ARCTAN for the travel angle is
 * deferred (PH_ANGLE_STALE) until ph_velocity_travel_angle() needs it:
 * gravity changes the velocity of everything near the planet every frame,
 * but only collisions and ship thrust read the angle.  The result is the
 * same, since ph_velocity_get_current() returns exactly the dx, dy stored
 * here. */
#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_VELOCITY)  /* C64: math_c64.s */
void ph_velocity_set_components (ph_velocity *v, ph_i16 dx, ph_i16 dy)
{
    if (dx == 0 && dy == 0)
    {
        ph_velocity_zero (v);       /* ARCTAN (0, 0) == FULL_CIRCLE */
        return;
    }
    set_component (dx, &v->vector_w, &v->fract_w, &v->incr_w);
    set_component (dy, &v->vector_h, &v->fract_h, &v->incr_h);
    v->travel_angle = PH_ANGLE_STALE;
}
#endif

#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_VELOCITY)  /* C64: math_c64.s */
ph_u8 ph_velocity_travel_angle (ph_velocity *v)
{
    if (v->travel_angle == PH_ANGLE_STALE)
    {
        ph_i16 dx, dy;
        ph_velocity_get_current (v, &dx, &dy);
        v->travel_angle = ph_arctan (dx, dy);
    }
    return v->travel_angle;
}
#endif

#if (!defined(__CC65__) || defined(PH_C)) && !defined (PH_NO_VELOCITY)  /* C64: math_c64.s */
void ph_velocity_delta (ph_velocity *v, ph_i16 dx, ph_i16 dy)
{
    ph_i16 cx, cy;
    ph_velocity_get_current (v, &cx, &cy);
    ph_velocity_set_components (v, (ph_i16) (dx + cx), (ph_i16) (dy + cy));
}
#endif
