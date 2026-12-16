/*
 *  rdraw.h - the ring helper for the races' draw hooks (race64.h:
 *  race_plot, race_line_from).  Static, so only the overlays that
 *  include it carry it.  Drawing only: nothing here may change the
 *  battle.
 *
 *  Strict C89.
 */

#ifndef RDRAW_H
#define RDRAW_H

#include "../race64.h"

/* 8 x cos of facing a (0..15); sine: a + 12 */
static const signed char rd_cos8[16] =
    { 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3, 0, 3, 6, 7 };

static ph_i16 rd_scale (signed char v, ph_u8 r)
{
    ph_i16 p = (ph_i16) (v * r);
    return (ph_i16) (p < 0 ? -((-p) >> 3) : p >> 3);
}

/* mask at facing a on a circle of radius r px round e */
static void rd_ring (const b64_element *e, ph_u8 a, ph_u8 r,
        const ph_u8 *mask, ph_u8 n, ph_u8 color)
{
    race_plot ((ph_u8) (e->px + rd_scale (rd_cos8[a & 15], r)),
            (ph_i16) (e->py + rd_scale (rd_cos8[(a + 12) & 15], r)),
            mask, n, color);
}

#endif /* RDRAW_H */
