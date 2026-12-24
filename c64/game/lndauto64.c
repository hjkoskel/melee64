/*
 *  lndauto64.c - a player for the lander's checks (lndauto64.h).
 *  Strict C89.
 */

#include <string.h>

#include "lndauto64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

static ph_u16 left;

#ifndef __CC65__
ph_u8 lnd_auto_energy;
static ph_u8 seen[LND_MAX_NODES];
#endif

void
lnd_auto_init (ph_u16 limit)
{
    left = limit;
#ifndef __CC65__
    memset (seen, 0, sizeof seen);
#endif
}

/* the distance's measure (|dx| + |dy|) */
static ph_u16
dist (ph_i16 dx, ph_i16 dy)
{
    return (ph_u16) ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy));
}

ph_u8
lnd_auto_input (void)
{
    ph_u8 k, i, input = 0, want, diff;
    ph_u16 best = 0xFFFF, d;
    ph_i16 dx, dy, tx = 0, ty = 0;
    const lnd_node *n;
    const lnd_obj *o;

    if (lnd.phase != LP_PLAY || !lnd.crew)
        return 0;
    if (left)
        --left;
    if (!left || lnd.crew < 4
            || (lnd.element_level >= lnd.max_element_level
            && lnd.bio_level >= MAX_SCROUNGED))
        return LI_LEAVE;

#ifndef __CC65__
    /* (the story's check) each energy node once, the nearest first,
     * before the rest */
    if (lnd_auto_energy)
        for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
        {
            if (lnd.node_gone[k] || seen[k] || LND_SCAN (n) != ENERGY_SCAN)
                continue;
            dx = lnd_rel_x ((ph_i16) ((ph_i16) n->x << MAG_SHIFT));
            dy = (ph_i16) (((ph_i16) n->y << MAG_SHIFT) - lnd.y);
            d = dist (dx, dy);
            if (d < 6)
            {
                seen[k] = 1;
                continue;
            }
            if (d < best)
            {
                best = d;
                tx = dx;
                ty = dy;
            }
        }
#endif
    /* the nearest deposit (with room), canister or creature */
    if (best == 0xFFFF && lnd.element_level < lnd.max_element_level)
        for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
        {
            if (lnd.node_gone[k] || LND_SCAN (n) != MINERAL_SCAN)
                continue;
            dx = lnd_rel_x ((ph_i16) ((ph_i16) n->x << MAG_SHIFT));
            dy = (ph_i16) (((ph_i16) n->y << MAG_SHIFT) - lnd.y);
            d = dist (dx, dy);
            if (d < best)
            {
                best = d;
                tx = dx;
                ty = dy;
            }
        }
    for (i = best == 0xFFFF ? lnd_head : LND_NONE; i != LND_NONE;
            i = o->next)
    {
        o = &lnd_obj_pool[i];
        if (o->kind != LK_LIFE || (o->flags & LF_GONE)
                || (!o->hit_points && lnd.bio_level >= MAX_SCROUNGED))
            continue;
        dx = lnd_rel_x (o->x);
        dy = (ph_i16) (o->y - lnd.y);
        d = dist (dx, dy);
        if (d < best)
        {
            best = d;
            tx = dx;
            ty = dy;
            /* a living one in reach, ahead: fire */
            if (o->hit_points && d < 90)
                input |= LI_FIRE;
            else
                input &= (ph_u8) ~LI_FIRE;
        }
    }
    if (best == 0xFFFF)
        return LI_LEAVE;            /* nothing left to take */

    want = ANGLE_TO_FACING (ph_arctan (tx, ty));
    diff = NORMALIZE_FACING (want - lnd.facing);
    if (diff && diff < 8)
        input |= LI_RIGHT;
    else if (diff >= 8)
        input |= LI_LEFT;
    if (diff <= 1 || diff >= 15)
        input |= LI_UP;
    else
        input &= (ph_u8) ~LI_FIRE;
    return input;
}
