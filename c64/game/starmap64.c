/*
 *  starmap64.c - the starmap (UQM's planets/pstarmap.c): see
 *  starmap64.h.
 *
 *  Strict C89.
 */

#include "starmap64.h"
#include "bitmap64.h"
#include "text64.h"

#include <string.h>

#ifdef __CC65__
#include <cc65.h>
#endif

/* the text is ASCII, as the font (data/tiny64.h) and the star names
 * (data/stars64.h): cc65 would make the literals PETSCII */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "data/stars64.h"
#define FLEET64_NAMES
#undef FLEET64_DATA_H
#include "data/fleet64.h"

/* SM_PROF: the cycles of each part (main_starmap.c's sm_prof_mark) */
#ifdef SM_PROF
void sm_prof_mark (ph_u8 part);
#define PROF(n) sm_prof_mark (n)
#else
#define PROF(n)
#endif

#define ARILOU_SPACE_X  438         /* hyper.h */
#define ARILOU_SPACE_Y  6372
#define QUASI_SPACE_X   5000
#define QUASI_SPACE_Y   5000
/* QUASI_SPACE + (RADAR_SCAN_WIDTH / 2) * 3, 12 radar screens of 63x50 */
#define ARILOU_HOME_X   (QUASI_SPACE_X + (63 * 12 / 2) * 3)
#define ARILOU_HOME_Y   (QUASI_SPACE_Y + (50 * 12 / 2) * 3)
#define GRID_DELTA      500

#define PORTAL_NAME     132         /* STAR_STRING_BASE + 132 */

/* The map's scale: at zoom 0, KX0 / 65536 pixels a universe unit across
 * (UQM's universeToDispx: 10000 units on the 256 pixels) and KY0 / 65536
 * down (200 pixels); each zoom level doubles it.  A coordinate is first
 * made "base" pixels, in 1/256 at zoom 0 (base (): 16 bits, the stars'
 * once), then a zoom level is only shifts and adds (to_map,
 * sm_stars_core). */
#define KX0     1671u
#define KY0     1311u
#define RY_FRAC 201                 /* KY0 / KX0 * 256 */
#define UNITS_PER_PIXEL 39          /* 65536 / KX0, rounded down */
/* the map's centre in 1/256 pixels, and the rounding */
#define BIAS_X  ((ph_i32) SM_CX * 256 + 128)
#define BIAS_Y  ((ph_i32) SM_CY * 256 + 128)

#ifndef __CC65__
/* the C64 colour of each star colour (BLUE_BODY ..): bm_c64.s's
 * star_fgs on the C64 */
static const ph_u8 star_color[6] =
{
    C_LTBLUE, C_LTGREEN, C_ORANGE, C_LTRED, C_WHITE, C_YELLOW
};
#endif

static const char *const month_name[12] =
{
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

ph_u8 sm_zoom;
ph_i16 sm_ox, sm_oy;
ph_i16 sm_cux, sm_cuy;
/* the ship (universe units; sm_enter) */
static ph_i16 sm_shx, sm_shy;
ph_i16 sm_star = -1;
char sm_name[40];

/* sm_stars_core (bm_c64.s on the C64): from the stars' base coordinates
 * sm_st_bx, sm_st_by (sm_n of them, of table sm_tab; st_base: which,
 * 1 + quasi ()) and the centre's (sm_box, sm_boy), their places on the
 * map sm_st_x, sm_st_y (y 0xFF: off it); with sm_types it draws each by
 * its type and colour */
void sm_stars_core (void);
void sm_origin (void);
ph_i16 sm_scan (ph_u16 i);
ph_u8 sm_sx, sm_sy;
ph_u16 sm_st_bx[NUM_STARS], sm_st_by[NUM_STARS];
ph_u8 sm_st_x[NUM_STARS], sm_st_y[NUM_STARS];
ph_u16 sm_box, sm_boy, sm_n;
const star64 *sm_tab;
ph_u8 sm_types;
static ph_u8 st_base;

/* the panel drawn whole, for 1 + quasi () (0: not; sm_enter) */
static ph_u8 panel_ok;
static void panel_update (void);

static ph_u8
quasi (void)
{
    return GET_GAME_STATE (ARILOU_SPACE_SIDE) > 1;
}

static const star64 *
stars (ph_u16 *n)
{
    if (quasi ())
    {
        *n = NUM_QUASI;
        return quasi_table;
    }
    *n = NUM_STARS;
    return star_table;
}

static ph_u32
mul16 (ph_u16 a, ph_u16 b)
{
#ifdef __CC65__
    return umul16x16r32 (a, b);
#else
    return (ph_u32) a * b;
#endif
}

/* a universe coordinate (0..10000) in base pixels, KX0 or KY0 */
static ph_u16
base (ph_i16 u, ph_u16 k)
{
    if (u < 0)
        u = 0;
    else if (u > MAX_X_UNIVERSE + 1)
        u = MAX_X_UNIVERSE + 1;
    return (ph_u16) ((mul16 ((ph_u16) u, k) + 128) >> 8);
}

#ifndef __CC65__
/* the map's centre in base pixels, sm_box / sm_boy, kept while it stays
 * (bm_c64.s on the C64: sm_origin, sm_disp_x, sm_disp_y) */
static ph_i16 o_x = -1, o_y = -1;

void
sm_origin (void)
{
    if (o_x != sm_ox)
    {
        o_x = sm_ox;
        sm_box = base (sm_ox, KX0);
    }
    if (o_y != sm_oy)
    {
        o_y = sm_oy;
        sm_boy = base (sm_oy, KY0);
    }
}

/* base pixels to the map: bias + (b - the centre's) << zoom, / 256
 * rounded down */
static ph_i16
to_map (ph_i32 d, ph_i32 bias)
{
    ph_u8 z;

    for (z = sm_zoom; z; --z)
        d += d;
    d += bias + 0x1000000L;         /* (positive: a plain shift) */
    return (ph_i16) ((ph_i32) ((ph_u32) d >> 8) - 65536L);
}

ph_i16
sm_disp_x (ph_i16 ux)
{
    sm_origin ();
    return to_map ((ph_i32) base (ux, KX0) - sm_box, BIAS_X);
}

ph_i16
sm_disp_y (ph_i16 uy)
{
    sm_origin ();
    return to_map ((ph_i32) sm_boy - base (uy, KY0), BIAS_Y);
}

/* the next star from index i on at sm_sx, sm_sy, or -1 */
ph_i16
sm_scan (ph_u16 i)
{
    for (; i < sm_n; ++i)
        if (sm_st_x[i] == sm_sx && sm_st_y[i] == sm_sy)
            return (ph_i16) i;
    return -1;
}
#endif

/* a universe length in map pixels at this zoom, rounded */
static ph_u16
px_len (ph_u16 u)
{
    ph_u32 p = mul16 (u, KX0);
    ph_u8 z;

    for (z = sm_zoom; z; --z)
        p += p;
    return (ph_u16) ((p + 0x8000) >> 16);
}

void
sm_update_spheres (void)
{
    ph_u8 i;
    fleet64 *f;

    for (i = 0, f = g_uqm.fleet; i < NUM_AVAILABLE_RACES; ++i, ++f)
    {
        if (f->known_strength)
        {
            f->known_x = f->loc_x;
            f->known_y = f->loc_y;
            f->known_strength = f->actual_strength;
        }
    }
}

void
sm_enter (void)
{
    panel_ok = 0;
    sm_zoom = 0;
    sm_ox = MAX_X_UNIVERSE >> 1;
    sm_oy = MAX_Y_UNIVERSE >> 1;
    sm_shx = LOGX_TO_UNIVERSE (g_uqm.log_x);
    sm_shy = LOGY_TO_UNIVERSE (g_uqm.log_y);
    if (g_uqm.autopilot_x != NO_AUTOPILOT
            || g_uqm.autopilot_y != NO_AUTOPILOT)
    {
        sm_cux = g_uqm.autopilot_x;
        sm_cuy = g_uqm.autopilot_y;
    }
    else
    {
        sm_cux = sm_shx;
        sm_cuy = sm_shy;
    }
    if (!quasi ())
        sm_update_spheres ();
}

/* --- drawing -------------------------------------------------------- */

/* the fuel range: the background of the cells whose centre is in it
 * (an oval as the spheres: y * 256 / RY_FRAC in its circle) */
static void
draw_fuel (void)
{
    ph_i16 cx, cy, rx, dy, half, lo, hi, rim;
    ph_u32 r, rr, rim2;
    ph_u8 row, c0, c1, *p;

    r = g_uqm.fuel;
    if (!r)
        return;
    if (r > 30000)
        r = 30000;
    rx = (ph_i16) px_len ((ph_u16) r);
    cx = sm_disp_x (sm_shx);
    cy = sm_disp_y (sm_shy);
    rr = mul16 ((ph_u16) rx, (ph_u16) rx);
    /* the farthest column centre from cx: a row in the range that far
     * is all in it */
    rim = cx - 4;
    if (rim < SM_W - 4 - cx)
        rim = SM_W - 4 - cx;
    rim2 = rim < 0 || rim > 4000 ? 0xFFFFFFFFul
            : mul16 ((ph_u16) rim, (ph_u16) rim);
    for (row = 0, p = BM_SCREEN; row < BM_ROWS; ++row, p += BM_COLS)
    {
        dy = (ph_i16) (row * 8 + 4) - cy;
        if (dy < 0)
            dy = -dy;
        if (dy > rx)
            continue;
        dy = (ph_i16) (mul16 ((ph_u16) dy, 326) >> 8);  /* 256 / 201 */
        if (dy > rx)
            continue;
        r = rr - mul16 ((ph_u16) dy, (ph_u16) dy);
        if (r >= rim2)
        {
            for (c0 = 0; c0 < SM_COLS; ++c0)
                p[c0] = (ph_u8) ((p[c0] & 0xF0) | C_DGREY);
            continue;
        }
        half = (ph_i16) square_root (r);
        /* the columns whose centre (col * 8 + 4) is within half of cx */
        lo = cx - half - 4;
        hi = cx + half - 4;
        if (hi < 0 || lo > (SM_COLS - 1) * 8)
            continue;
        c0 = lo <= 0 ? 0 : (ph_u8) ((lo + 7) >> 3);
        c1 = hi >= SM_COLS * 8 ? SM_COLS - 1 : (ph_u8) (hi >> 3);
        for (; c0 <= c1; ++c0)
            p[c0] = (ph_u8) ((p[c0] & 0xF0) | C_DGREY);
    }
}

/* a star's pixel, on the map */
static void
star_dot (ph_i16 x, ph_i16 y)
{
    if ((ph_u16) x < SM_W && (ph_u16) y < SM_H)
    {
        bm_dx = (ph_u8) x;
        bm_dy = (ph_u8) y;
        bm_star_dot_core ();
    }
}

/* a star of type t (DWARF_STAR ..) at x, y, colour c */
static void
draw_star (ph_i16 x, ph_i16 y, ph_u8 t, ph_u8 c)
{
    bm_fgs = (ph_u8) (c << 4);
    bm_pr = (ph_u8) (SM_PRIO_STAR + t);
    star_dot (x, y);
    if (t == GIANT_STAR)
    {
        star_dot (x + 1, y);
        star_dot (x, y + 1);
        star_dot (x + 1, y + 1);
    }
    else if (t == SUPER_GIANT_STAR)
    {
        star_dot (x - 1, y);
        star_dot (x + 1, y);
        star_dot (x, y - 1);
        star_dot (x, y + 1);
    }
}

#ifndef __CC65__
/* each star's place on the map, and (sm_types) the star drawn by its
 * type and colour: as bm_c64.s */
void
sm_stars_core (void)
{
    ph_u16 i;
    ph_i32 e;
    ph_u8 z, x, y, t;

    for (i = 0; i < sm_n; ++i)
    {
        e = (ph_i32) sm_st_bx[i] - sm_box;
        for (z = sm_zoom; z; --z)
            e += e;
        e += BIAS_X;
        if (e < 0 || e > 0xFFFF)
        {
            sm_st_y[i] = 0xFF;
            continue;
        }
        x = (ph_u8) (e >> 8);
        e = (ph_i32) sm_boy - sm_st_by[i];
        for (z = sm_zoom; z; --z)
            e += e;
        e += BIAS_Y;
        if (e < 0 || e >= (ph_i32) SM_H * 256)
        {
            sm_st_y[i] = 0xFF;
            continue;
        }
        y = (ph_u8) (e >> 8);
        sm_st_x[i] = x;
        sm_st_y[i] = y;
        if (sm_types)
        {
            t = sm_tab[i].type;
            draw_star (x, y, STAR_TYPE (t), star_color[STAR_COLOR (t)]);
        }
    }
}
#endif

static void
draw_stars (void)
{
    ph_u16 i;
    ph_u8 q = quasi ();
    ph_i16 x, y;

    sm_tab = stars (&sm_n);
    if (st_base != q + 1)
    {   /* the table's base coordinates, once */
        for (i = 0; i < sm_n; ++i)
        {
            sm_st_bx[i] = base ((ph_i16) sm_tab[i].x, KX0);
            sm_st_by[i] = base ((ph_i16) sm_tab[i].y, KY0);
        }
        st_base = (ph_u8) (q + 1);
    }
    sm_origin ();
    sm_types = (ph_u8) !q;
    sm_stars_core ();
    if (q)
    {
        for (i = 0; i < sm_n; ++i)
            if (sm_st_y[i] != 0xFF)
                draw_star (sm_st_x[i], sm_st_y[i],
                        sm_tab[i].x == ARILOU_HOME_X
                        && sm_tab[i].y == ARILOU_HOME_Y
                        ? SUPER_GIANT_STAR : GIANT_STAR, C_LTGREEN);
    }
    if (GET_GAME_STATE (ARILOU_SPACE))
    {   /* the portal */
        x = sm_disp_x (q ? QUASI_SPACE_X : ARILOU_SPACE_X);
        y = sm_disp_y (q ? QUASI_SPACE_Y : ARILOU_SPACE_Y);
        draw_star (x, y, GIANT_STAR, C_LTGREEN);
    }
}

/* the autopilot's path (pstarmap.c DrawAutoPilot): every other point of
 * a line from the ship (in a system: its star) to the target, Bresenham's
 * steps as UQM's; the spheres' priority, drawn before them (a cell of a
 * sphere keeps its colour; one of a star its own, the dot in it) */
static void
draw_autopilot (void)
{
    static ph_i16 x, y, dx, dy, xe, ye, cycle;
    static ph_u16 delta;
    static ph_s8 xi, yi;
    ph_u16 cur = g_uqm.cur_star;

    if (g_uqm.autopilot_x == NO_AUTOPILOT
            || g_uqm.autopilot_y == NO_AUTOPILOT)
        return;
    if ((g_uqm.activity & 0xFF) != IN_HYPERSPACE && cur != CUR_NONE
            && cur <= NUM_STARS)
    {
        x = sm_disp_x ((ph_i16) star_table[cur - 1].x);
        y = sm_disp_y ((ph_i16) star_table[cur - 1].y);
    }
    else
    {
        x = sm_disp_x (sm_shx);
        y = sm_disp_y (sm_shy);
    }
    dx = sm_disp_x (g_uqm.autopilot_x) - x;
    xi = 1;
    if (dx < 0)
    {
        xi = -1;
        dx = -dx;
    }
    dx <<= 1;
    dy = sm_disp_y (g_uqm.autopilot_y) - y;
    yi = 1;
    if (dy < 0)
    {
        yi = -1;
        dy = -dy;
    }
    dy <<= 1;
    cycle = dx >= dy ? dx : dy;
    xe = ye = cycle >> 1;
    delta = (ph_u16) (xe & ~1);

    bm_fgs = (ph_u8) (C_LTBLUE << 4);
    bm_pr = SM_PRIO_SPHERE;
    while (delta--)
    {
        if (!(delta & 1))
            star_dot (x, y);
        if ((xe -= dx) <= 0)
        {
            x += xi;
            xe += cycle;
        }
        if ((ye -= dy) <= 0)
        {
            y += yi;
            ye += cycle;
        }
    }
}

static void
draw_spheres (void)
{
    ph_u8 i;
    const fleet64 *f;
    ph_i16 cx, cy, w, h, rx, tx, ty, tw, corner;

    for (i = 0, f = g_uqm.fleet; i < NUM_AVAILABLE_RACES; ++i, ++f)
    {
        if (!f->known_strength)
            continue;
        w = (ph_i16) px_len ((ph_u16) (f->known_strength
                * SPHERE_RADIUS_INCREMENT));
        if (w == 0)
            w = 1;
        rx = w >> 1;
        h = (ph_i16) (mul16 ((ph_u16) w, RY_FRAC) >> 8);
        cx = sm_disp_x (f->known_x);
        cy = sm_disp_y (f->known_y);
        if (cx + rx < 0 || cx - rx >= SM_W || cy + (h >> 1) < 0
                || cy - (h >> 1) >= SM_H)
            continue;
        bm_oval (cx, cy, rx, RY_FRAC, fleet_color[i], SM_PRIO_SPHERE);

        /* the race's name in the middle, kept on the map as UQM does */
        tw = bm_text_width (fleet_name[i]);
        tx = cx - (tw >> 1);
        ty = cy - 4;
        corner = cx - rx;
        if (corner <= 0)
            tx -= corner - 1;
        else if (corner + w >= SM_W)
            tx -= corner + w - SM_W + 1;
        corner = cy - (h >> 1);
        if (corner <= 0)
            ty -= corner - 1;
        else if (corner + h >= SM_H)
            ty -= corner + h - SM_H + 1;
        if (tx < 0)
            tx = 0;
        else if (tx + tw > SM_W)
            tx = SM_W - tw;
        if (ty < 0)
            ty = 0;
        else if (ty + 8 > SM_H)
            ty = SM_H - 8;
        bm_text (tx, ty, fleet_name[i], fleet_color[i], SM_PRIO_SPHERE);
    }
}

static void
draw_grid (void)
{
    ph_i16 i, x0, x1, y0, y1;

    x0 = sm_disp_x (0);
    x1 = sm_disp_x (MAX_X_UNIVERSE + 1);
    y0 = sm_disp_y (MAX_Y_UNIVERSE + 1);
    y1 = sm_disp_y (0);
    for (i = MAX_Y_UNIVERSE + 1; i >= 0; i -= GRID_DELTA)
        bm_hline_free (x0, x1, sm_disp_y (i));
    for (i = MAX_X_UNIVERSE + 1; i >= 0; i -= GRID_DELTA)
        bm_vline_free (sm_disp_x (i), y0, y1);
}

void
sm_draw (void)
{
    ph_u8 q = quasi ();

    PROF (0);
    bm_clip (0, 0, SM_W, SM_H);
    bm_clear_cells (0, 0, SM_COLS, BM_ROWS, q ? C_LTGREEN : C_BLUE,
            q ? C_GREEN : C_BLACK);
    PROF (1);
    if (!q)
        draw_fuel ();
    PROF (2);
    draw_stars ();
    draw_autopilot ();
    PROF (3);
    if (!q)
        draw_spheres ();
    PROF (4);
    draw_grid ();
    PROF (5);
    sm_find_star ();                /* the stars are placed now */
    PROF (6);
    panel_update ();
    PROF (7);
}

/* --- the panel ------------------------------------------------------ */

/* v as decimal at p, at least `width' digits; returns the end */
static char *
put_u (char *p, ph_u16 v, ph_u8 width)
{
    char tmp[6];
    ph_u8 n = 0;

    do
    {
        tmp[n++] = (char) ('0' + v % 10);
        v /= 10;
    } while (v);
    while (n < width)
        tmp[n++] = '0';
    while (n)
        *p++ = tmp[--n];
    *p = '\0';
    return p;
}

/* v / 10 "." v % 10, UQM's "%03u.%01u" */
static char *
put_tenths (char *p, ph_u16 v, ph_u8 width)
{
    p = put_u (p, v / 10, width);
    *p++ = '.';
    return put_u (p, v % 10, 1);
}

#define PANEL_FG C_WHITE
#define PANEL_BG C_DGREY

static void
line (ph_u8 y, const char *s, ph_u8 fg)
{
    bm_text (SM_PANEL_X + 2, y, s, fg, 0);
}

/* the panel's lines that follow the cursor: pixel rows 42..111 */
#define CURSOR_Y0 42
#define CURSOR_H  70

static void
panel_cursor (void)
{
    char buf[24];
    const star64 *s;
    ph_u16 n, fuel;

    strcpy (buf, "X ");
    put_tenths (buf + 2, (ph_u16) sm_cux, 3);
    line (42, buf, PANEL_FG);
    strcpy (buf, "Y ");
    put_tenths (buf + 2, (ph_u16) sm_cuy, 3);
    line (52, buf, PANEL_FG);

    /* the star's name: the prefix (Alpha ..) on a line of its own */
    if (sm_star >= 0)
    {
        stars (&n);
        s = (quasi () ? quasi_table : star_table) + sm_star;
        if (s->prefix && !quasi ())
        {
            line (68, star_names + star_name_off[STAR_NAME_PREFIX
                    + s->prefix - 1], C_YELLOW);
            line (78, star_names + star_name_off[s->postfix], C_YELLOW);
        }
        else
            line (68, star_names + star_name_off[s->postfix], C_YELLOW);
    }
    else if (sm_name[0])
        line (68, sm_name, C_YELLOW);

    fuel = sm_fuel_required ();
    line (94, "Fuel needed", PANEL_FG);
    put_tenths (buf, fuel / 10, 1);
    line (104, buf, fuel > g_uqm.fuel ? C_LTRED : PANEL_FG);
}

/* the date and the zoom level: pixel rows 14..33 */
static void
panel_date_zoom (void)
{
    char buf[24], *p;

    p = put_u (buf, g_uqm.day_index, 1);
    *p++ = ' ';
    strcpy (p, month_name[(g_uqm.month_index - 1) % 12]);
    p += 3;
    *p++ = ' ';
    put_u (p, g_uqm.year_index, 4);
    line (14, buf, PANEL_FG);

    strcpy (buf, "Zoom x");
    put_u (buf + 6, (ph_u16) 1 << sm_zoom, 1);
    line (26, buf, PANEL_FG);
}

/* the fuel on board: pixel rows 128..135 */
static void
panel_fuel (void)
{
    char buf[12];
    ph_u16 n = g_uqm.fuel > 65535u ? 65535u : (ph_u16) g_uqm.fuel;

    put_tenths (buf, n / 10, 1);
    line (128, buf, PANEL_FG);
}

/* the keys: pixel rows 140..199 (HELP_Y..) */
#define HELP_Y 140

static void
keys_help (void)
{
    if (!quasi ())
        line (HELP_Y, "/: search", C_LGREY);
    line (150, "+ - zoom", C_LGREY);
    line (160, "Fire: go there", C_LGREY);
    line (170, "D M Y: days", C_LGREY);
    line (180, "T: all spheres", C_LGREY);
    line (190, "Stop: back", C_LGREY);
}

void
sm_draw_panel (void)
{
    bm_clip (SM_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    bm_clear_cells (SM_COLS, 0, BM_COLS - SM_COLS, BM_ROWS, PANEL_FG,
            PANEL_BG);

    line (2, quasi () ? "QuasiSpace" : "Starmap", C_YELLOW);
    panel_date_zoom ();
    panel_cursor ();
    line (118, "Fuel on board", PANEL_FG);
    panel_fuel ();

    keys_help ();

    bm_clip (0, 0, SM_W, SM_H);
    panel_ok = (ph_u8) (1 + quasi ());
}

/* the search's text, its cursor after it; the end that fits */
#define TEXT_W (BM_WIDTH - SM_PANEL_X - 4)

void
sm_draw_search (ph_u8 on)
{
    char t[SS_TEXT_SIZE + 1];
    const char *p;

    bm_clip (SM_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    if (on == 2)
        bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, HELP_Y + 10, 8);
    else
        bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, HELP_Y,
                BM_HEIGHT - HELP_Y);
    if (!on)
        keys_help ();
    else
    {
        if (on == 1)
        {
            line (HELP_Y, "Search:", C_YELLOW);
            line (HELP_Y + 22, "/: next", C_LGREY);
            line (HELP_Y + 32, "Return: done", C_LGREY);
            line (HELP_Y + 42, "Stop: undo", C_LGREY);
        }
        strcpy (t, ss_text);
        strcat (t, "_");
        for (p = t; bm_text_width (p) > TEXT_W; ++p)
            ;
        line (HELP_Y + 10, p, ss_cur < 0 && ss_text[0] ? C_LTRED
                : PANEL_FG);
    }
    bm_clip (0, 0, SM_W, SM_H);
}

/* only the lines that change, the rest as it is */
static void
panel_update (void)
{
    if (panel_ok != 1 + quasi ())
    {
        sm_draw_panel ();
        return;
    }
    bm_clip (SM_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, 14, 20);
    panel_date_zoom ();
    bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, CURSOR_Y0, CURSOR_H);
    panel_cursor ();
    bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, 128, 8);
    panel_fuel ();
    bm_clip (0, 0, SM_W, SM_H);
}

void
sm_draw_panel_cursor (void)
{
    bm_clip (SM_PANEL_X, 0, BM_WIDTH, BM_HEIGHT);
    bm_clear_rows (SM_COLS, BM_COLS - SM_COLS, CURSOR_Y0, CURSOR_H);
    panel_cursor ();
    bm_clip (0, 0, SM_W, SM_H);
}

/* --- the cursor ------------------------------------------------------ */

/* a star's name in sm_name (GetClusterName: "Alpha Centauri"; pre 0:
 * the prefix left out, as QuasiSpace's) */
static void
set_name (const star64 *s, ph_u8 pre)
{
    sm_name[0] = '\0';
    if (s->prefix && pre)
    {
        strcpy (sm_name, star_names + star_name_off[STAR_NAME_PREFIX
                + s->prefix - 1]);
        strcat (sm_name, " ");
    }
    strcat (sm_name, star_names + star_name_off[s->postfix]);
}

void
sm_find_star (void)
{
    ph_i16 x = sm_disp_x (sm_cux), y = sm_disp_y (sm_cuy);
    ph_u16 n;
    const star64 *s = stars (&n), *best = 0;
    ph_i16 bi = -1;

    sm_name[0] = '\0';
    if (x >= 0 && x < SM_W && y >= 0 && y < SM_H)
    {
        ph_i16 j;

        sm_sx = (ph_u8) x;
        sm_sy = (ph_u8) y;
        for (j = sm_scan (0); j >= 0; j = sm_scan ((ph_u16) j + 1))
        {
            if (!best || STAR_TYPE (s[j].type) >= STAR_TYPE (best->type))
            {
                best = s + j;
                bi = j;
            }
        }
    }
    sm_star = bi;
    if (best)
    {
        sm_cux = (ph_i16) best->x;
        sm_cuy = (ph_i16) best->y;
        set_name (best, n == NUM_STARS);
    }
    if (GET_GAME_STATE (ARILOU_SPACE))
    {
        ph_i16 ax = quasi () ? QUASI_SPACE_X : ARILOU_SPACE_X;
        ph_i16 ay = quasi () ? QUASI_SPACE_Y : ARILOU_SPACE_Y;

        if (sm_disp_x (ax) == x && sm_disp_y (ay) == y)
        {
            sm_cux = ax;
            sm_cuy = ay;
            sm_star = -1;
            strcpy (sm_name, star_names + star_name_off[PORTAL_NAME]);
        }
    }
}

/* the first universe coordinate from u on (step +1 or -1) that is on
 * another map pixel than u: a jump of almost a pixel's units first */
static ph_i16
next_pixel (ph_i16 u, ph_i16 step, ph_i16 (*disp) (ph_i16), ph_i16 max)
{
    ph_i16 p = disp (u), jump = (UNITS_PER_PIXEL >> sm_zoom) - 1;

    if (jump > 0)
    {
        u += step * jump;
        if (u < 0)
            u = 0;
        else if (u > max)
            u = max;
    }
    while (disp (u) == p && u > 0 && u < max)
        u += step;
    /* back to the pixel's first unit (the jump may have gone past it) */
    while (u - step >= 0 && u - step <= max && disp (u - step) != p)
        u -= step;
    if (u < 0)
        u = 0;
    else if (u > max)
        u = max;
    return u;
}

ph_u8
sm_move_cursor (ph_i16 dx, ph_i16 dy)
{
    ph_i16 x, y;

    if (dx)
        sm_cux = next_pixel (sm_cux, dx, sm_disp_x, MAX_X_UNIVERSE);
    if (dy)     /* down the screen is down the universe */
        sm_cuy = next_pixel (sm_cuy, (ph_i16) -dy, sm_disp_y,
                MAX_Y_UNIVERSE);
    x = sm_disp_x (sm_cux);
    y = sm_disp_y (sm_cuy);
    if (x < 0 || x >= SM_W || y < 0 || y >= SM_H)
    {
        sm_ox = sm_cux;
        sm_oy = sm_cuy;
        sm_draw ();
        return 1;
    }
    sm_find_star ();
    return 0;
}

/* the cursor at ux, uy; the map drawn again around it if it is off */
static void
cursor_at (ph_i16 ux, ph_i16 uy)
{
    ph_i16 x = sm_disp_x (ux), y = sm_disp_y (uy);

    sm_cux = ux;
    sm_cuy = uy;
    if (x < 0 || x >= SM_W || y < 0 || y >= SM_H)
    {
        sm_ox = ux;
        sm_oy = uy;
        sm_draw ();
    }
}

void
sm_goto_star (ph_i16 k)
{
    const star64 *s = star_table + k;

    cursor_at ((ph_i16) s->x, (ph_i16) s->y);
    /* the star found, not another on its map pixel (sm_find_star's) */
    sm_cux = (ph_i16) s->x;
    sm_cuy = (ph_i16) s->y;
    sm_star = k;
    set_name (s, 1);
    sm_draw_panel_cursor ();
}

void
sm_goto (ph_i16 ux, ph_i16 uy)
{
    cursor_at (ux, uy);
    sm_cux = ux;
    sm_cuy = uy;
    sm_find_star ();
    sm_draw_panel_cursor ();
}

ph_u8
sm_zoom_by (ph_s8 dir)
{
    if (dir > 0)
    {
        if (sm_zoom >= SM_MAX_ZOOM)
            return 0;
        ++sm_zoom;
        sm_ox = sm_cux;
        sm_oy = sm_cuy;
    }
    else
    {
        if (sm_zoom == 0)
            return 0;
        if (sm_zoom > 1)
        {
            sm_ox = sm_cux;
            sm_oy = sm_cuy;
        }
        else
        {
            sm_ox = MAX_X_UNIVERSE >> 1;
            sm_oy = MAX_Y_UNIVERSE >> 1;
        }
        --sm_zoom;
    }
    sm_draw ();
    return 1;
}

ph_u16
sm_fuel_required (void)
{
    ph_i32 dx = (ph_i32) sm_shx - sm_cux;
    ph_i32 dy = (ph_i32) sm_shy - sm_cuy;
    ph_u32 f = (ph_u32) (dx * dx + dy * dy);

    if (f == 0 || quasi ())
        return 0;
    return square_root (f) + FUEL_TANK_SCALE / 20;
}

void
sm_markers (ph_i16 *cx, ph_i16 *cy, ph_i16 *shx, ph_i16 *shy,
        ph_i16 *apx, ph_i16 *apy)
{
    *cx = sm_disp_x (sm_cux);
    *cy = sm_disp_y (sm_cuy);
    *shx = sm_disp_x (sm_shx);
    *shy = sm_disp_y (sm_shy);
    if (g_uqm.autopilot_x == NO_AUTOPILOT
            && g_uqm.autopilot_y == NO_AUTOPILOT)
        *apx = *apy = -1;
    else
    {
        *apx = sm_disp_x (g_uqm.autopilot_x);
        *apy = sm_disp_y (g_uqm.autopilot_y);
    }
}
