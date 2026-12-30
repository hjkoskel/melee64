/*
 *  wlsave64.c - the worlds the lander took nodes on (worlds64.h): the
 *  lists of the saved games (game/save64.c, game/menuovl64.c).
 *
 *  Strict C89.
 */

#include <string.h>

#include "worlds64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

ph_u8
wl_check (const ph_u8 *l, ph_u16 n)
{
    const ph_u8 *end = l + n;
    ph_u8 i, s;

    while (l < end)
    {
        if (end - l < 3 || !l[2] || (l[2] & ~7)
                || end - l < (s = wl_size (l)))
            return 0;
        for (i = 3; i < s; i += 4)
            if (!(l[i] | l[i + 1] | l[i + 2] | l[i + 3]))
                return 0;
        l += s;
    }
    return 1;
}

ph_u16
wl_tail (const ph_u8 *l, ph_u16 n, ph_u16 room)
{
    ph_u16 p = 0;

    while (n - p > room)
        p += wl_size (l + p);
    return p;
}

ph_u16
wl_merge (ph_u8 *l, ph_u16 n)
{
    ph_u8 *r = g_wl.list, *rend = r + g_wl.used, *s, *w = l + n, z;
    ph_u32 m[WL_SCANS];
    ph_u16 i, o;

    /* the RAM's entries after the saved ones, the saved masks in */
    for (; r < rend; r += wl_size (r))
    {
        memset (m, 0, sizeof m);
        wl_masks (r, m);
        if ((s = wl_find (l, n, r)) != 0)
        {
            wl_masks (s, m);
            s[2] |= WL_GONE;
        }
        w += wl_make (w, r, m);
    }
    /* the saved ones the RAM had taken out, the RAM's down after */
    for (i = o = 0; i < n; i += z)
    {
        z = wl_size (l + i);
        if (!(l[i + 2] & WL_GONE))
        {
            memmove (l + o, l + i, z);
            o += z;
        }
    }
    i = (ph_u16) (w - (l + n));
    memmove (l + o, l + n, i);
    return (ph_u16) (o + i);
}
