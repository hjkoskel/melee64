/*
 *  wlplay64.c - the worlds the lander took nodes on (worlds64.h): the
 *  RAM's list, as ORBIT reads it and LANDER adds to it (each program
 *  has its part only).
 *
 *  Strict C89.
 */

#include <string.h>

#include "worlds64.h"

#ifdef __CC65__
#pragma static-locals (on)
#else
#include <stdio.h>
#include <stdlib.h>
#endif

void
wl_key (ph_u8 *k, ph_u16 star, ph_u8 planet, ph_u8 orbit)
{
#ifndef __CC65__
    if (!star || star > 511 || !planet || planet > 16 || !orbit
            || orbit > 8)
    {
        fprintf (stderr, "wl_key: no world %u %u %u\n", (unsigned) star,
                (unsigned) planet, (unsigned) orbit);
        abort ();
    }
#endif
    k[0] = (ph_u8) star;
    k[1] = (ph_u8) ((star >> 8) | (ph_u8) (planet - 1) << 1
            | (ph_u8) (orbit - 1) << 5);
}

#ifndef PRG_LANDER
void
wl_get (const ph_u8 *k, ph_u32 *m)
{
    const ph_u8 *e = wl_find (g_wl.list, g_wl.used, k);

    memset (m, 0, WL_SCANS * sizeof *m);
    if (e)
        wl_masks (e, m);
}
#endif

#ifndef PRG_ORBIT
/* the RAM's list without its entry e */
static void
drop (ph_u8 *e)
{
    ph_u8 s = wl_size (e), at = (ph_u8) (e - g_wl.list);

    memmove (e, e + s, g_wl.used - at - s);
    g_wl.used = (ph_u8) (g_wl.used - s);
}

void
wl_put (const ph_u8 *k, const ph_u32 *m)
{
    ph_u8 e[WL_ENTRY], n = wl_make (e, k, m), *o;

    if (!n)
        return;
    if ((o = wl_find (g_wl.list, g_wl.used, k)) != 0)
        drop (o);
    while (g_wl.used + n > WL_RAM)
        drop (g_wl.list);
    memcpy (g_wl.list + g_wl.used, e, n);
    g_wl.used = (ph_u8) (g_wl.used + n);
}
#endif
