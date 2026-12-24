/*
 *  stars64.c - the star map's data (data/stars64.h): the stars, the
 *  QuasiSpace portals and the names, once for the programs that use
 *  them; uqm_set_star (stars64.h).
 *
 *  Strict C89.
 */

/* the names are ASCII (data/stars64.h): cc65 would make the literals
 * PETSCII */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include <string.h>

#include "physics64.h"
#define STARS64_DATA
#include "data/stars64.h"
#include "gstate64.h"

ph_u8
star_rainbow_before (ph_u16 k)
{
    ph_u8 n = 0;

    while (k--)
        if (star_table[k].index == RAINBOW_DEFINED)
            ++n;
    return n;
}

void
uqm_set_star (ph_u16 cur)
{
    const star64 *s = &star_table[cur - 1];

    g_uqm.star = *s;
    g_uqm.star_index = s->index;    /* (CurStarDescPtr->Index) */
    g_uqm.star_rainbow = star_rainbow_before ((ph_u16) (cur - 1));
    g_uqm.star_pre[0] = g_uqm.star_name[0] = 0;
#ifndef STARS64_NO_NAMES
    if (s->prefix)
        strcpy (g_uqm.star_pre, star_names + star_name_off[
                STAR_NAME_PREFIX + s->prefix - 1]);
    strcpy (g_uqm.star_name, star_names + star_name_off[s->postfix]);
#endif
}
