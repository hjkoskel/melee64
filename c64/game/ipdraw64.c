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

#if defined (__CC65__) && (defined (PRG_ORBIT) || defined (PRG_SOLARSYS))
/* (ORBIT: no pictures, its report has the turning planet,
 * game/orbsph64.h; SOLARSYS: game/ssr_c64.s's) */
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

#if !defined (__CC65__) || !defined (PRG_ORBIT)
ph_u8
ip_world_color (const sys_desc *world)
{
    ph_u8 t = (ph_u8) (world->data_index & ~WORLD_TYPE_SPECIAL);

    if (t < NUMBER_OF_PLANET_TYPES)
        return ip_world_color_of[t];
    return world->data_index == SA_MATRA ? C_LTRED : C_GREY;
}

#endif

#if !defined (PRG_SOLARSYS) && !(defined (__CC65__) && defined (PRG_ORBIT))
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

#ifndef SS_PANEL
static void
panel_line (ph_u8 y, const char *s, ph_u8 fg)
{
    bm_text (PN_X + 2, y, s, fg, 0);
}
#endif

/* SHIP_LINES: SOLARSYS's panel shows the ship's fuel, crew and escorts
 * (its test build, SS_RCHK, has no room); SS_PANEL (the game's): as
 * UQM's status panel instead (ipdraw64.h) */
#if defined (PRG_SOLARSYS) && !defined (SS_RCHK) && !defined (SS_PANEL)
#define SHIP_LINES
#endif

#if defined (SHIP_LINES) || defined (SS_PANEL)
/* v in decimal at p (frac 1: tenths, as the stars' coordinates, its last
 * digit after a point); its end */
static char *
put_dec (char *p, ph_u16 v, ph_u8 frac)
{
    char d[6];
    ph_u8 n = 0;

    do
    {
        d[n++] = (char) ('0' + v % 10);
        v = (ph_u16) (v / 10);
    } while (v || n <= frac);
    while (n > frac)
        *p++ = d[--n];
    if (frac)
    {
        *p++ = '.';
        *p++ = d[0];
    }
    *p = 0;
    return p;
}

#define put_tenths(p, v) put_dec (p, v, 1)
#else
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

#endif

#ifdef SHIP_LINES
/* the ship's lines: a label of 8, ship_v, ship_tail */
static char ship_buf[16], ship_tail[4];
static ph_u16 ship_v;

static void
ship_line (ph_u8 y, const char *label)
{
    memcpy (ship_buf, label, 8);
    strcpy (put_dec (ship_buf + 8, ship_v, 0), ship_tail);
    panel_line (y, ship_buf, C_WHITE);
}

/* the ship: its fuel (as HYPER's, to the hundredth), the crew, how many
 * escorts (all as they are until a switch) */
static void
ship_lines (void)
{
    static ph_u32 f;
    static ph_u8 h, t;

    /* (f / FUEL_TANK_SCALE, f % FUEL_TANK_SCALE: by subtraction, without
     * the runtime's 32-bit division) */
    f = g_uqm.fuel;
    for (ship_v = 0; f >= 100u * FUEL_TANK_SCALE; ship_v += 100)
        f -= 100u * FUEL_TANK_SCALE;
    for (h = (ph_u8) (ph_u16) f, t = (ph_u8) ((ph_u16) f >> 8); t || h >= 100; )
    {
        if (h < 100)
            --t;
        h -= 100;
        ++ship_v;
    }
    for (t = '0'; h >= 10; h -= 10)
        ++t;
    ship_tail[0] = '.';
    ship_tail[1] = (char) t;
    ship_tail[2] = (char) ('0' + h);
    ship_line (80, "Fuel    ");
    ship_tail[0] = 0;
    ship_v = g_uqm.crew_enlisted;
    ship_line (90, "Crew    ");
    ship_v = g_uqm.n_escorts;
    ship_line (100, "Escorts ");
}
#endif

#ifdef SS_PANEL
/* the panel's rows above its picture (UQM: the SIS title's coordinates,
 * the captain's box, the flagship's name): s centred in cell row cy */
static void
panel_mid (ph_u8 cy, const char *s, ph_u8 fg)
{
    ph_i16 w = bm_text_width (s);

    /* (wider than the boxes: from their left, the rest clipped) */
    bm_text ((ph_i16) (PN_X + (w < BM_WIDTH - PN_X
            ? (BM_WIDTH - PN_X - w) >> 1 : 1)), (ph_i16) (cy << 3),
            s, fg, 0);
}

/* a name the player may edit (COMM's menu): PETSCII, the font ASCII */
static void
panel_name (ph_u8 cy, const char *s, ph_u8 fg)
{
    char b[SIS_NAME_SIZE];
    ph_u8 i, c;

    for (i = 0; i < SIS_NAME_SIZE - 1 && (c = (ph_u8) s[i]) != 0; ++i)
        b[i] = (char) (c >= 0xC1 && c <= 0xDA ? c - 0x80
                : c >= 0x41 && c <= 0x5A ? c + 0x20 : c);
    b[i] = 0;
    panel_mid (cy, b, fg);
}

static ph_u8 shown_day = 0xFF;      /* the date's day shown ($FF: none) */

void
ip_date (void)
{
    char buf[12];
    ph_i16 x0, x1;

    if (shown_day == g_uqm.day_index)
        return;
    shown_day = g_uqm.day_index;
    /* (the panel's clip; the view's, as it was, after: the main loop's
     * call comes between the view's draws) */
    x0 = bm_x0;
    x1 = bm_x1;
    bm_x0 = PN_X;
    bm_x1 = BM_WIDTH;
    /* (UQM: the status message's box; HYPER's order, day.month.year) */
    bm_clear_cells (PN_X >> 3, PN_DATE, (BM_WIDTH - PN_X) >> 3, 1,
            C_LTGREEN, C_GREEN);
    buf[0] = (char) ('0' + g_uqm.day_index / 10);
    buf[1] = (char) ('0' + g_uqm.day_index % 10);
    buf[2] = '.';
    buf[3] = (char) ('0' + g_uqm.month_index / 10);
    buf[4] = (char) ('0' + g_uqm.month_index % 10);
    buf[5] = '.';
    put_dec (buf + 6, g_uqm.year_index, 0);
    panel_mid (PN_DATE, buf, C_LTGREEN);
    bm_x0 = x0;
    bm_x1 = x1;
}

void
ip_panel (ph_u8 planet)
{
    char buf[16];
    const star64 *s = &g_uqm.star;
    char *p;

    /* (cell column 31, between the view and the panel: black, as the
     * space; what the view's ovals drew there gone, they clip at x 256,
     * bitmap64.h.  The panel is cells 32..39, as wide as its boxes) */
    bm_clear_cells (SSR_PANEL_X >> 3, 0, 1, BM_HEIGHT >> 3, C_WHITE,
            C_BLACK);
    bm_clear_cells (PN_X >> 3, 0, (BM_WIDTH - PN_X) >> 3, PN_CY, C_WHITE,
            C_DGREY);
    bm_clear_cells (PN_X >> 3, 5, (BM_WIDTH - PN_X) >> 3, 2, C_CYAN,
            C_BLUE);
    bm_clear_cells (PN_X >> 3, 7, (BM_WIDTH - PN_X) >> 3, 1, C_YELLOW,
            C_BLACK);
    bm_clip (SSR_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    /* (g_uqm.star_name: uqm_set_star's) */
    if (g_uqm.star_pre[0])
    {
        panel_mid (0, g_uqm.star_pre, C_YELLOW);
        panel_mid (1, g_uqm.star_name, C_YELLOW);
    }
    else
        panel_mid (0, g_uqm.star_name, C_YELLOW);
    p = put_tenths (buf, s->x);
    *p++ = ':';
    put_tenths (p, s->y);
    panel_mid (2, buf, C_WHITE);
    if (planet)
    {
        strcpy (buf, "Planet ");
        put_dec (buf + 7, planet, 0);
        panel_mid (3, buf, C_LTGREEN);
    }
    panel_mid (5, "CAPTAIN", C_CYAN);
    panel_name (6, g_uqm.captain_name, C_WHITE);
    panel_name (7, g_uqm.ship_name, C_YELLOW);
    ip_landers ();                  /* (the row above the picture) */
    shown_day = 0xFF;               /* (the date: ip_date, drawn anew) */
    ip_date ();
}
#else
void
ip_panel (ph_u8 planet)
{
    char buf[16];
    const star64 *s = &g_uqm.star;

    /* (cell column 31 black, the panel cells 32..39: as HYPER's) */
    bm_clear_cells (SSR_PANEL_X >> 3, 0, 1, BM_HEIGHT >> 3, C_WHITE,
            C_BLACK);
    bm_clear_cells (PN_X >> 3, 0, (BM_WIDTH - PN_X) >> 3,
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
#ifdef SHIP_LINES
    ship_lines ();
#endif
}
#endif /* SS_PANEL */
