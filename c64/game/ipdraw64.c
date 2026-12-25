/*
 *  ipdraw64.c - what SOLARSYS and ORBIT both draw (ipdraw64.h).
 *
 *  Strict C89.
 */

#include <string.h>

/* the panel's text is ASCII (the tiny font's) */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "ipdraw64.h"
#include "bitmap64.h"
#include "text64.h"

#if defined (__CC65__) && defined (PRG_ORBIT)
/* (ORBIT's: a world's picture in its report; no room for the other) */
void
ip_stamp (ph_u8 f, ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio)
{
    const ph_u8 *m;
    ph_u16 off = ip_frame_off[f];
    ph_u8 w = ip_frame_w[f], h = ip_frame_h[f], bpr = (ph_u8) ((w + 7) >> 3);
    ph_u8 r, c;
    ph_i16 sx, sy, py = -1;

    x = (ph_i16) (x - ip_frame_hx[f] + SSR_X0);
    y = (ph_i16) (y - ip_frame_hy[f]);
    for (r = 0; r < h; ++r, off += bpr)
    {
        sy = SSR_Y (y + r);
        if (sy == py)
            continue;               /* the 7/8: a row drawn once */
        py = sy;
        m = ip_mask_row (off);
        for (c = 0; c < w; ++c)
            if (m[c >> 3] & (0x80 >> (c & 7)))
            {
                sx = (ph_i16) (x + c);
                if (bm_cell (sx, sy, fg, prio))
                    bm_plot (sx, sy);
            }
    }
}
#else
#ifdef __CC65__
#pragma static-locals (push, on)    /* (often; not recursive) */
#endif
void
ip_stamp (ph_u8 f, ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio)
{
    const ph_u8 *m;
    ph_u16 off = ip_frame_off[f];
    ph_u8 w = ip_frame_w[f], h = ip_frame_h[f], bpr = (ph_u8) ((w + 7) >> 3);
    ph_u8 r, c, b, bit, pr = prio;
    ph_i16 sx, sy, py = -1, x0, y0;

    /* each pixel bm_cell's, then bm_plot's (PRIO_STAR: always; else if
     * the cell took the colour): the cores' (bitmap64.h), in the clip
     * and below x 256 */
    bm_fgs = (ph_u8) (fg << 4);
    bm_pr = pr;
    x0 = (ph_i16) (x - ip_frame_hx[f] + SSR_X0);
    y0 = (ph_i16) (y - ip_frame_hy[f]);
    for (r = 0; r < h; ++r, off += bpr)
    {
        /* the 7/8: a row drawn once (the star background's: both of
         * two rows on one) */
        sy = SSR_Y (y0 + r);
        if ((sy == py && pr != PRIO_STAR) || sy < bm_y0 || sy >= bm_y1)
            continue;
        py = sy;
        bm_dy = (ph_u8) sy;
        m = ip_mask_row (off);
        b = bit = 0;
        for (c = 0, sx = x0; c < w; ++c, ++sx)
        {
            if (!bit)
            {
                b = *m++;
                bit = 0x80;
            }
            if ((b & bit) && sx >= bm_x0 && sx < bm_x1
                    && !((ph_u16) sx >> 8))
            {
                bm_dx = (ph_u8) sx;
                if (pr == PRIO_STAR)
                    bm_star_dot_core ();
                else
                    bm_odot_core ();
            }
            bit >>= 1;
        }
    }
}
#ifdef __CC65__
#pragma static-locals (pop)
#endif
#endif

ph_u8
ip_world_color (const sys_desc *world)
{
    ph_u8 t = (ph_u8) (world->data_index & ~WORLD_TYPE_SPECIAL);

    if (t < NUMBER_OF_PLANET_TYPES)
        return ip_world_color_of[t];
    return world->data_index == SA_MATRA ? C_LTRED : C_GREY;
}

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
ph_u8
ip_world_frame (const sys_desc *world)
{
    ph_u8 index = (ph_u8) (world->data_index & ~WORLD_TYPE_SPECIAL);
    ph_u8 size, angle;

    if (index < NUMBER_OF_PLANET_TYPES)
    {
        size = PLANSIZE (PLAN_TYPE (index));
        if (worldIsMoon (world))
        {
            size += 2;
            angle = ARCTAN (world->prev->x, world->prev->y);
        }
        else
        {
            size += 3;
            angle = ARCTAN (world->x, world->y);
        }
        return ip_planet_frame[(size << 4)
                + NORMALIZE_FACING (ANGLE_TO_FACING (angle))];
    }
    if (world->data_index == HIERARCHY_STARBASE)
        return IPF_JUNK + 16;
    return IPF_JUNK + 19;           /* SA_MATRA */
}
#endif

static void
panel_line (ph_u8 y, const char *s, ph_u8 fg)
{
    bm_text (SSR_PANEL_X + 2, y, s, fg, 0);
}

static char *
put_tenths (char *p, ph_u16 v)
{
    char d[6];
    ph_u8 n = 0;

    /* (v: tenths, as the stars' coordinates) */
    do
    {
        d[n++] = (char) ('0' + v % 10);
        v = (ph_u16) (v / 10);
    } while (v || n < 2);
    while (n > 1)
        *p++ = d[--n];
    *p++ = '.';
    *p++ = d[0];
    *p = 0;
    return p;
}

void
ip_panel (ph_u8 planet)
{
    char buf[16];
    const star64 *s = &g_uqm.star;

    bm_clear_cells (SSR_PANEL_X >> 3, 0, (BM_WIDTH - SSR_PANEL_X) >> 3,
            BM_HEIGHT >> 3, C_WHITE, C_DGREY);
    bm_clip (SSR_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    /* (g_uqm.star_name: uqm_set_star's) */
    if (g_uqm.star_pre[0])
    {
        panel_line (4, g_uqm.star_pre, C_YELLOW);
        panel_line (14, g_uqm.star_name, C_YELLOW);
    }
    else
        panel_line (4, g_uqm.star_name, C_YELLOW);
    strcpy (buf, "X ");
    put_tenths (buf + 2, s->x);
    panel_line (30, buf, C_WHITE);
    strcpy (buf, "Y ");
    put_tenths (buf + 2, s->y);
    panel_line (40, buf, C_WHITE);
    if (planet)
    {
        strcpy (buf, "Planet ");
        if (planet >= 10)
        {
            buf[7] = '1';
            buf[8] = (char) ('0' + planet - 10);
            buf[9] = 0;
        }
        else
        {
            buf[7] = (char) ('0' + planet);
            buf[8] = 0;
        }
        panel_line (60, buf, C_LTGREEN);
    }
}
