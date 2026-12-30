/*
 *  worlds64.c - the worlds the lander took nodes on (worlds64.h): a
 *  list's entries.  The RAM's list (ORBIT, LANDER) is game/wlplay64.c,
 *  the saves' lists game/wlsave64.c.  (cc65 links a file whole: LANDER
 *  has no wl_masks, ORBIT no wl_make.)
 *
 *  Strict C89.
 */

#include <string.h>

#include "worlds64.h"

#ifdef __CC65__
#pragma static-locals (on)
/* (the masks as bytes: cc65's ph_u32 is little-endian, as the list's) */
#define TO_BYTES(m, d) ph_u8 *d = (ph_u8 *) (m)
#define FROM_BYTES(d, m)
#else
#define TO_BYTES(m, d) ph_u8 d[4 * WL_SCANS]; to_bytes (m, d)
#define FROM_BYTES(d, m) from_bytes (d, m)

static void
to_bytes (const ph_u32 *m, ph_u8 *d)
{
    ph_u8 i;

    for (i = 0; i < 4 * WL_SCANS; ++i)
        d[i] = (ph_u8) (m[i >> 2] >> 8 * (i & 3));
}

static void
from_bytes (const ph_u8 *d, ph_u32 *m)
{
    ph_u8 i;

    for (i = 0; i < WL_SCANS; ++i, d += 4)
        m[i] = d[0] | (ph_u32) d[1] << 8 | (ph_u32) d[2] << 16
                | (ph_u32) d[3] << 24;
}
#endif

ph_u8
wl_size (const ph_u8 *e)
{
    static const ph_u8 size[8] = { 3, 7, 7, 11, 7, 11, 11, 15 };

    return size[e[2] & 7];
}

ph_u8 *
wl_find (ph_u8 *l, ph_u16 n, const ph_u8 *k)
{
    ph_u8 *end = l + n;

    for (; l < end; l += wl_size (l))
        if (l[0] == k[0] && l[1] == k[1])
            return l;
    return 0;
}

#ifndef PRG_LANDER
void
wl_masks (const ph_u8 *e, ph_u32 *m)
{
    ph_u8 i, j, b = e[2];
    TO_BYTES (m, d);

    e += 3;
    for (i = 0; i < 4 * WL_SCANS; i += 4, b >>= 1)
        if (b & 1)
            for (j = 0; j < 4; ++j)
                d[i + j] |= *e++;
    FROM_BYTES (d, m);
}
#endif

#ifndef PRG_ORBIT
ph_u8
wl_make (ph_u8 *e, const ph_u8 *k, const ph_u32 *m)
{
    ph_u8 i, b = 0, *p = e + 3;
    TO_BYTES (m, s);

    for (i = 0; i < 4 * WL_SCANS; i += 4)
        if (s[i] | s[i + 1] | s[i + 2] | s[i + 3])
        {
            b |= (ph_u8) (1 << (i >> 2));
            memcpy (p, s + i, 4);
            p += 4;
        }
    if (!b)
        return 0;
    e[0] = k[0];
    e[1] = k[1];
    e[2] = b;
    return (ph_u8) (p - e);
}
#endif
