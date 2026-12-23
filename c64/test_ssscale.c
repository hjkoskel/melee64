/*
 *  test_ssscale.c - ss64.c's ss_to_display gives what UQM's formula
 *  gives (v * DISPLAY_TO_LOC / radius, in 32 bits) for every location
 *  and every zoom radius: it shifts instead (scale_loc).
 *
 *  Strict C89.
 */

#include <stdio.h>

#include "game/ss64.h"

int
main (void)
{
    long v, bad = 0;
    int r;
    ph_i16 a, b, w;

    for (r = MIN_ZOOM_RADIUS; r <= MAX_ZOOM_RADIUS; r <<= 1)
        for (v = -32768L; v <= 32767L; ++v)
        {
            w = (ph_i16) (-v - 1);
            ss_to_display ((ph_i16) v, w, (ph_i16) r, &a, &b);
            if (a != (ph_i16) ((SS_W >> 1) + (ph_i32) v * DISPLAY_TO_LOC / r)
                    || b != (ph_i16) ((SS_H >> 1)
                    + (ph_i32) w * DISPLAY_TO_LOC / r))
                ++bad;
        }
    printf ("test_ssscale: %ld locations differ\n", bad);
    return bad != 0;
}
