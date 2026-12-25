/*
 *  physics64.h - fixed-point battle math for MELEE64.
 *
 *  Integer port of UQM's battle math (GPL, see ../uqm/COPYING):
 *    trans.c     sinetab / ARCTAN
 *    velocity.c  VELOCITY_DESC: Set/Delta/GetCurrent/GetNext components,
 *                SetVelocityVector  (VELOCITY_SHIFT = 5, exactly as UQM)
 *    mathlib     square_root
 *
 *  No floats.  All types have explicit widths so the host (gcc, 32-bit
 *  int) and the C64 (cc65, 16-bit int) compute identical results.
 *
 *  Strict C89.
 */

#ifndef PHYSICS64_H
#define PHYSICS64_H

typedef unsigned char  ph_u8;
typedef signed char    ph_s8;
typedef unsigned short ph_u16;
typedef signed short   ph_i16;
typedef unsigned long  ph_u32;
typedef signed long    ph_i32;

/* A word kept as two byte arrays, lo[i] and hi[i] (cc65 indexes a byte
 * array with one instruction, a word array through a runtime call), and
 * a static word to work on: PH_WGET loads it, PH_WPUT stores it, PH_W
 * reads one (slower: where speed does not matter). */
typedef union { ph_i16 w; ph_u8 b[2]; } ph_wu;
#ifdef __CC65__
#define PH_WGET(u, lo, hi, i) ((u).b[0] = (lo)[i], (u).b[1] = (hi)[i])
#define PH_WPUT(lo, hi, i, u) ((lo)[i] = (u).b[0], (hi)[i] = (u).b[1])
#else
#define PH_WGET(u, lo, hi, i) ((u).w = PH_W (lo, hi, i))
#define PH_WPUT(lo, hi, i, u) ((lo)[i] = (ph_u8) (u).w, \
        (hi)[i] = (ph_u8) ((ph_u16) (u).w >> 8))
#endif
#define PH_W(lo, hi, i) ((ph_i16) ((ph_u16) (lo)[i] | (ph_u16) (hi)[i] << 8))
/* lo[i], hi[i] equal to u */
#ifdef __CC65__
#define PH_WEQ(lo, hi, i, u) ((lo)[i] == (u).b[0] && (hi)[i] == (u).b[1])
#else
#define PH_WEQ(lo, hi, i, u) (PH_W (lo, hi, i) == (u).w)
#endif

/* --- UQM units.h ------------------------------------------------------ */
#define CIRCLE_SHIFT   6
#define FULL_CIRCLE    (1 << CIRCLE_SHIFT)       /* 64 */
#define HALF_CIRCLE    (FULL_CIRCLE >> 1)        /* 32 */
#define QUADRANT       (FULL_CIRCLE >> 2)        /* 16 */
#define OCTANT         (FULL_CIRCLE >> 3)        /*  8 */
#define FACING_SHIFT   4                         /* 16 ship facings */
#define NUM_FACINGS    (1 << FACING_SHIFT)
#define FACING_TO_ANGLE(f) ((ph_u8) ((f) << (CIRCLE_SHIFT - FACING_SHIFT)))
#define ANGLE_TO_FACING(a) ((ph_u8) ((((a) + (1 << (CIRCLE_SHIFT - FACING_SHIFT - 1))) \
                            >> (CIRCLE_SHIFT - FACING_SHIFT)) & (NUM_FACINGS - 1)))
#define NORMALIZE_ANGLE(a)  ((ph_u8) ((a) & (FULL_CIRCLE - 1)))
#define NORMALIZE_FACING(f) ((ph_u8) ((f) & (NUM_FACINGS - 1)))

#define SIN_SHIFT      14
#define ONE_SHIFT      2                          /* 1 display px = 4 world */
#define DISPLAY_TO_WORLD(x) ((x) << ONE_SHIFT)

/* --- UQM velocity.h --------------------------------------------------- */
#define VELOCITY_SHIFT 5
#define VELOCITY_SCALE (1 << VELOCITY_SHIFT)
#define VELOCITY_TO_WORLD(v) ((v) >> VELOCITY_SHIFT)
#define WORLD_TO_VELOCITY(l) ((l) << VELOCITY_SHIFT)

extern const ph_i16 ph_sinetab[FULL_CIRCLE];

/* PH_C: a program without math_c64.s (which brings MELEE's battle with
 * it) builds the C versions on the C64 as well */

/* UQM SINE(a,m) / COSINE(a,m) */
ph_i16 ph_sine (ph_u8 angle, ph_i16 magnitude);

/* signed 16 x 16 -> 32 multiply, and (ph_i16) (n / d) for 0 < d < 65536
 * with C truncation (C64: math_c64.s; cc65's long multiply and divide
 * are several times slower) */
#if defined(__CC65__) && !defined(PH_C)
ph_i32 ph_mul16s (ph_i16 a, ph_i16 b);
ph_i16 b64_sdiv32 (ph_i32 n, ph_u16 d);
#define PH_MUL16(a, b) ph_mul16s ((ph_i16) (a), (ph_i16) (b))
#define PH_SDIV16(n, d) b64_sdiv32 ((n), (ph_u16) (d))
#else
#define PH_MUL16(a, b) ((ph_i32) (a) * (ph_i32) (b))
#define PH_SDIV16(n, d) ((ph_i16) ((n) / (ph_i32) (d)))
#endif
#define ph_cosine(a, m) ph_sine ((ph_u8) ((a) + QUADRANT), (m))

/* x * x for 0 <= x <= 255 (cc65: its fast 8x8 multiply helper) */
#if defined(__CC65__)
#include <cc65.h>
#define PH_SQ8(x) umul8x8r16 ((unsigned char) (x), (unsigned char) (x))
#else
#define PH_SQ8(x) ((ph_u16) ((ph_u16) (x) * (ph_u16) (x)))
#endif

/* UQM ARCTAN: returns 0..63, or FULL_CIRCLE for (0,0). */
ph_u8 ph_arctan (ph_i16 dx, ph_i16 dy);

/* UQM square_root (integer). */
ph_u16 ph_square_root (ph_u32 value);

/* UQM VELOCITY_DESC. */
typedef struct ph_velocity
{
    ph_u8  travel_angle;
    ph_i16 vector_w, vector_h;   /* whole world units per frame */
    ph_i16 fract_w, fract_h;     /* 1/32 remainder              */
    ph_u16 error_w, error_h;     /* accumulated remainder       */
    ph_u16 incr_w, incr_h;       /* lo: step sign, hi: neg fix  */
} ph_velocity;

/* travel_angle not computed yet: read it with ph_velocity_travel_angle */
#define PH_ANGLE_STALE 0xFF

void ph_velocity_zero (ph_velocity *v);
/* UQM GetVelocityTravelAngle */
ph_u8 ph_velocity_travel_angle (ph_velocity *v);
void ph_velocity_set_components (ph_velocity *v, ph_i16 dx, ph_i16 dy);
void ph_velocity_delta (ph_velocity *v, ph_i16 dx, ph_i16 dy);
void ph_velocity_get_current (const ph_velocity *v, ph_i16 *dx, ph_i16 *dy);
/* Advance one frame: returns world-unit displacement (updates error). */
void ph_velocity_get_next (ph_velocity *v, ph_i16 *dx, ph_i16 *dy);
/* UQM SetVelocityVector: magnitude in world units, facing 0..15. */
void ph_velocity_set_vector (ph_velocity *v, ph_i16 magnitude, ph_u8 facing);
/* Same with a full 64-step angle (used for homing weapons and aiming). */
void ph_velocity_set_angle (ph_velocity *v, ph_i16 magnitude, ph_u8 angle);

/* UQM VelocitySquared */
ph_u32 ph_velocity_squared (ph_i16 dx, ph_i16 dy);

#endif /* PHYSICS64_H */
