/*
 *  rmath.h - a signed shift with the same result in every build.  In C89
 *  a negative value's ">>" is implementation-defined and "/" may round
 *  either way; gcc and cc65 differ (the race benchmark, make vice-race,
 *  caught a Kohr-Ah blade's "dx /= 2").  Race code uses r_asr instead of
 *  ">>" on a value that may be negative, and halves toward zero by hand
 *  (kohrah.c).
 *
 *  r_asr (v, n): v >> n rounding down (UQM's arithmetic shift)
 *
 *  Strict C89.
 */

#ifndef RACES_RMATH_H
#define RACES_RMATH_H

static ph_i16 r_asr (ph_i16 v, ph_u8 n)
{
    return (ph_i16) (v >= 0 ? v >> n : ~(~v >> n));
}

#endif
