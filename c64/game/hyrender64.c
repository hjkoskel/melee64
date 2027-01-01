/*
 *  hyrender64.c - hyperspace on the screen (hyrender64.h).
 *
 *  What UQM draws (hyper.c SeedUniverse, DrawHyperGrid; galaxy.c; the
 *  SIS's panel) as far as the C64 does it: the flagship, the stars,
 *  portals and globes near it as sprites, a starfield of three planes
 *  of dots that move with the view, the radar (redrawn every 8th frame,
 *  its work spread over 4: radar_phase), the place, the fuel and the
 *  date.  The panel's numbers change in place (put_coord, update_fuel:
 *  on the C64 hy_c64.s hr_coord).
 *
 *  Strict C89.
 */

#ifdef __CC65__
#pragma static-locals (on)
/* the panel's text is ASCII, as the font (data/hyper64.h): cc65 would
 * make the literals PETSCII */
#include <ascii_charmap.h>
#include <cc65.h>
#else
#include <stdlib.h>
#endif

#include <string.h>

#include "hyrender64.h"
#include "data/stars64.h"
/* the sprites and the font: on the C64 in their own file (hyspr, loaded
 * to $E000 by main_hyper.c), which hr_setup copies into the VIC's bank */
#define HYPER64_GFX_DATA
#ifdef __CC65__
#pragma rodata-name (push, "HYSPR")
#endif
#include "data/hyper64.h"
#ifdef __CC65__
#pragma rodata-name (pop)
#endif

hr_vic hr_shadow;

#ifdef __CC65__
#define SCREEN  ((ph_u8 *) 0xC000)
#define CHARS   ((ph_u8 *) 0xC800)
#define COLOR   ((ph_u8 *) 0xD800)
#define SPR_PTRS ((ph_u8 *) 0xC3F8)
#define SPR_MEM ((ph_u8 *) 0xD000)  /* frames 0..63 (blocks 64..127) */
#define SPR_MEM2 ((ph_u8 *) 0xC400) /* 64..71 (blocks 16..23)        */
#define VIC     ((volatile ph_u8 *) 0xD000)
#define CIA2_PA (*(volatile ph_u8 *) 0xDD00)
#define CPU_PORT (*(volatile ph_u8 *) 0x0001)
#else
ph_u8 hr_screen[1024], hr_chars[2048], hr_color[1000];
const ph_u8 *hr_sprmem;
#define SCREEN hr_screen
#define CHARS  hr_chars
#define COLOR  hr_color
#endif

/* the radar's 16-bit x * 53 / 600 */
#ifdef __CC65__
#define RADAR_Y(v) ((ph_i16) udiv32by16r16 (umul16x16r32 ((v), 53), 600))
#else
#define RADAR_Y(v) ((ph_i16) ((ph_u32) (v) * 53 / 600))
#endif
/* hyper.c GRID_OFFSET: the radar's grid, universe units */
#define GRID_STEP 200
/* x * 56 / 756 = x * 2 / 27 */
#define RADAR_X(v) ((ph_i16) ((ph_u16) ((v) << 1) / 27))

/* the panel's rows, in UQM's status panel's order (the place; the
 * captain and the flagship's name; FUEL, CREW; the date) */
#define P_COL     30
#define P_TITLE   0
#define P_X       1
#define P_Y       2
#define P_CAPT    3                 /* "CAPTAIN", the name, the ship's */
#define P_FUEL    6
#define P_CREW    8                 /* the flagship's crew */
#define P_ESC     9                 /* how many escorts */
#define P_LAND    10                /* how many landers (P_ESC + 1) */
#define P_DATE    11
#define P_AUTO    12
#define P_MSG     14

#define INK_TEXT  (8 | 1)           /* multicolour, white */
#define INK_KEEP  0xFF              /* text_at: the colours as they are */
#define INK_LABEL (8 | 7)           /* multicolour, yellow */
#define INK_AUTO  (8 | 3)           /* multicolour, cyan */
#define INK_CAPT  (8 | 3)           /* UQM's: the captain's box, cyan */
                                    /*   (FUEL: its red unreadable here) */
#define INK_CREW  (8 | 5)           /*   CREW and the date, green */

static ph_u16 row40[HR_ROWS];
ph_u8 glyph[96];                    /* ASCII 32..127: its character
                                     * (hy_c64.s hr_coord) */

/* the state of the view from frame to frame; the C64: in the zero page
 * (hyper.cfg), not zeroed: hr_init (or what draws it first) sets it */
#ifdef __CC65__
#define HZ                          /* (global: for #pragma zpsym) */
#pragma bss-name (push, "ZEROPAGE")
#else
#define HZ static
#endif
HZ ph_u8 last_side, last_auto;      /* hr_init: 0xFF (none yet) */
HZ ph_i16 shown_ux, shown_uy;       /* the coordinates on the panel */
HZ ph_u32 shown_fuel;               /* the fuel on the panel */
HZ ph_u8 shown_r;                   /* its hundredths */
HZ ph_u8 radar_shown;               /* 0: set A on the screen */
HZ ph_u8 radar_swap;                /* hr_commit: show the other */
HZ ph_u8 rc_n[2], rc_cur, rc_quasi; /* the radar's star cache (below) */
HZ ph_u8 radar_phase;               /* draw_radar's (below) */
HZ ph_i16 rad_ox, rad_oy;
HZ ph_i16 far_d[2];                 /* the far plane's halves left: x, y */
HZ ph_u8 n_spr;                     /* the sprites used */
#ifdef __CC65__
#pragma bss-name (pop)
#pragma zpsym ("last_side")
#pragma zpsym ("last_auto")
#pragma zpsym ("shown_ux")
#pragma zpsym ("shown_uy")
#pragma zpsym ("shown_fuel")
#pragma zpsym ("shown_r")
#pragma zpsym ("radar_shown")
#pragma zpsym ("radar_swap")
#pragma zpsym ("rc_n")
#pragma zpsym ("rc_cur")
#pragma zpsym ("rc_quasi")
#pragma zpsym ("radar_phase")
#pragma zpsym ("rad_ox")
#pragma zpsym ("rad_oy")
#pragma zpsym ("far_d")
#pragma zpsym ("n_spr")
#endif

/* --- the panel ------------------------------------------------------- */

static void text_at (ph_u8 col, ph_u8 row, const char *s, ph_u8 w,
        ph_u8 ink)
{
    ph_u16 o = row40[row] + col;
    ph_u8 c;

    while (w--)
    {
        c = *s ? (ph_u8) *s++ : (ph_u8) ' ';
        if (c >= 'a' && c <= 'z')
            c = (ph_u8) (c - 'a' + 'A');
        SCREEN[o] = (c >= 32 && c < 128) ? glyph[c - 32] : HR_PAPER;
        if (ink != INK_KEEP)
            COLOR[o] = ink;
        ++o;
    }
}

/* a whole row of the panel (its 10 columns): fewer bytes a call */
static void line_at (ph_u8 row, const char *s, ph_u8 ink)
{
    text_at (P_COL, row, s, 10, ink);
}

/* v (< 10^n, n <= 5) as n digits at p (zero: with leading zeros, else
 * spaces), by subtraction (no divisions) */
#ifndef __CC65__
static const ph_u16 pow10[5] = { 10000, 1000, 100, 10, 1 };
#endif

#ifdef __CC65__
/* hy_c64.s: v's hy_decn digits (0 ..) to hy_dig, the first taking what
 * is left over (as fmt_u's loop) */
extern ph_u8 hy_decn, hy_dig[5];
#pragma zpsym ("hy_decn")
#pragma zpsym ("hy_dig")
void __fastcall__ hy_dec (ph_u16 v);
#endif

static char *fmt_u (char *p, ph_u16 v, ph_u8 n, ph_u8 zero)
#ifdef __CC65__
{
    char *q = p;
    ph_u8 i, d;

    hy_decn = n;
    hy_dec (v);
    for (i = 0; i < n; ++i)
    {
        d = hy_dig[i];
        if (d || zero || i == (ph_u8) (n - 1))
        {
            *q++ = (char) ('0' + d);
            zero = 1;
        }
        else
            *q++ = ' ';
    }
    return p;
}
#else
{
    const ph_u16 *t = pow10 + 5 - n;
    char *q = p;
    ph_u16 m;
    ph_u8 d;

    while (n--)
    {
        m = *t++;
        for (d = 0; v >= m; ++d)
            v -= m;
        if (d || zero || !n)
        {
            *q++ = (char) ('0' + d);
            zero = 1;
        }
        else
            *q++ = ' ';
    }
    return p;
}
#endif

/* "X  123.4": u (0..9999) */
static void draw_coord (ph_u8 row, char c, ph_i16 u)
{
    char b[11];
    memcpy (b, "X  000.0", 9);
    b[0] = c;
    fmt_u (b + 3, (ph_u16) u, 4, 1);
    b[7] = b[6];
    b[6] = '.';
    line_at (row, b, INK_TEXT);
}


/* the digits of shown_ux, shown_uy on the panel: cdig_ok bit 0, 1 when
 * they are (put_coord; the C64: hy_c64.s hr_coord's) */
#ifdef __CC65__
extern ph_i16 hc_u, hc_old;
extern ph_u8 hc_k, cdig_ok;
void hr_coord (void);
#define put_coord(k, u, old) \
        (hc_k = (k), hc_u = (u), hc_old = (old), hr_coord ())
#else
static ph_u8 cdig[2][4], cdig_ok;
#endif

static void draw_coords (void)
{
    cdig_ok = 0;
    draw_coord (P_X, 'X', shown_ux = g_hy.ux);
    draw_coord (P_Y, 'Y', shown_uy = g_hy.uy);
}

#ifndef __CC65__
/* a coordinate's 4 digits alone ("X  123.4": columns 3, 4, 5 and 7), of
 * coordinate k (0: X, 1: Y) from old to u: a step of 9 at most on its
 * digits (with the carry), else in full */
static void put_coord (ph_u8 k, ph_i16 u, ph_i16 old)
{
    ph_u8 *p = SCREEN + row40[k ? P_Y : P_X] + P_COL + 3;
    ph_u8 *dg = cdig[k], i;
    ph_i16 d = (ph_i16) (u - old);
    signed char t;

    if ((cdig_ok & (k + 1)) && (ph_u16) u <= 9999 && d >= -9 && d <= 9)
    {
        /* (old, u: 0 .. 9999, no carry out of the first) */
        t = (signed char) (dg[3] + d);
        if (t >= 10)
        {
            dg[3] = (ph_u8) (t - 10);
            for (i = 2; ++dg[i] == 10; --i)
                dg[i] = 0;
        }
        else if (t < 0)
        {
            dg[3] = (ph_u8) (t + 10);
            for (i = 2; dg[i]-- == 0; --i)
                dg[i] = 9;
        }
        else
            dg[3] = (ph_u8) t;
    }
    else
    {
        char b[4];
        fmt_u (b, (ph_u16) u, 4, 1);
        for (i = 0; i < 4; ++i)
            dg[i] = (ph_u8) (b[i] - '0');
        cdig_ok &= (ph_u8) ~(k + 1);
        if ((ph_u16) u <= 9999)
            cdig_ok |= (ph_u8) (k + 1);
    }
    p[0] = glyph['0' - 32 + dg[0]];
    p[1] = glyph['0' - 32 + dg[1]];
    p[2] = glyph['0' - 32 + dg[2]];
    p[4] = glyph['0' - 32 + dg[3]];
}
#endif

/* the coordinates that changed (as draw_coords would) */
static void update_coords (void)
{
    if (g_hy.ux != shown_ux)
    {
        put_coord (0, g_hy.ux, shown_ux);
        shown_ux = g_hy.ux;
    }
    if (g_hy.uy != shown_uy)
    {
        put_coord (1, g_hy.uy, shown_uy);
        shown_uy = g_hy.uy;
    }
}


/* ink: INK_TEXT, or INK_KEEP once it is on the panel */
static void draw_fuel (ph_u8 ink)
{
    char b[11];
    ph_u32 f = g_uqm.fuel;
    ph_u16 q, r;
#ifdef __CC65__
    if (f < 65536uL * FUEL_TANK_SCALE)
    {
        f = udiv32by16r16 (f, FUEL_TANK_SCALE);
        q = (ph_u16) f;
        r = (ph_u16) (f >> 16);
    }
    else
#endif
    {
        q = (ph_u16) (f / FUEL_TANK_SCALE);
        r = (ph_u16) (f % FUEL_TANK_SCALE);
    }
    shown_fuel = g_uqm.fuel;
    shown_r = (ph_u8) r;
    memcpy (b, "     .00  ", 11);
    fmt_u (b, q, 5, 0);
    fmt_u (b + 6, r, 2, 1);
    line_at (P_FUEL + 1, b, ink);
}

/* the fuel that changed (as draw_fuel would): down by less than its
 * hundredths, the 2 digits of those alone ("12345.67": columns 6, 7) */
static void update_fuel (void)
{
    ph_u32 t = shown_fuel - g_uqm.fuel;
    ph_u8 d, r, *p;
    if (!t)
        return;
    /* (down by 1 .. shown_r: t - 1 under shown_r) */
    if (t - 1 < shown_r)
    {
        r = shown_r = (ph_u8) (shown_r - (ph_u8) t);
        shown_fuel = g_uqm.fuel;
        p = SCREEN + row40[P_FUEL + 1] + P_COL + 6;
        for (d = 0; r >= 10; ++d)
            r -= 10;
        p[0] = glyph['0' - 32 + d];
        p[1] = glyph['0' - 32 + r];
        return;
    }
    draw_fuel (INK_KEEP);
}

static void draw_date (void)
{
    char b[11];
    memcpy (b, "00.00.0000", 11);
    fmt_u (b, g_uqm.day_index, 2, 1);
    fmt_u (b + 3, g_uqm.month_index, 2, 1);
    fmt_u (b + 6, g_uqm.year_index, 4, 1);
    line_at (P_DATE, b, INK_CREW);
}

#ifdef __CC65__
#pragma code-name (push, "HICODE")
#endif
/* (draw_panel, hr_message, grid_tables: the C64's code under the KERNAL,
 * hyhi: loaded before the first) */
/* a name the player may edit (COMM's menu): PETSCII on the C64, its
 * capitals as ASCII (text_at makes the rest capitals) */
static void name_at (ph_u8 row, const char *s, ph_u8 ink)
{
    char b[11];
    ph_u8 i, c;

    for (i = 0; i < 10 && (c = (ph_u8) s[i]) != 0; ++i)
        b[i] = (char) (c >= 0xC1 && c <= 0xDA ? c - 0x80 : c);
    b[i] = 0;
    line_at (row, b, ink);
}

static void draw_panel (void)
{
    char b[5];
    ph_u8 i;

    line_at (P_TITLE, last_side >= 2 ? "QUASISPACE" : "HYPERSPACE",
            INK_LABEL);
    line_at (P_CAPT, "CAPTAIN", INK_CAPT);
    name_at (P_CAPT + 1, g_uqm.captain_name, INK_TEXT);
    name_at (P_CAPT + 2, g_uqm.ship_name, INK_LABEL);
    line_at (P_FUEL, "FUEL", INK_LABEL);
    /* the crew, the escorts and the landers: as they are until a switch
     * (an encounter's battle, the starbase) */
    text_at (P_COL, P_CREW, "CREW", 5, INK_CREW);
    text_at (P_COL + 5, P_CREW, fmt_u (b, g_uqm.crew_enlisted, 5, 0), 5,
            INK_TEXT);
    for (i = 0; i < 2; ++i)         /* the escorts', the landers' rows */
    {
        text_at (P_COL, P_ESC + i, "ESCORTSLANDERS" + (i ? 7 : 0), 7,
                INK_LABEL);
        text_at (P_COL + 7, P_ESC + i, fmt_u (b, i ? g_uqm.landers
                : g_uqm.n_escorts, 3, 0), 3, INK_TEXT);
    }
    draw_coords ();
    draw_fuel (INK_TEXT);
    draw_date ();
}
#ifdef __CC65__
#pragma code-name (pop)
#endif

#ifdef __CC65__
#pragma code-name (push, "HICODE")
#endif
void hr_message (const char *l1, const char *l2, const char *l3)
{
    static const char none[] = "";
    line_at (P_MSG, l1 ? l1 : none, INK_TEXT);
    line_at (P_MSG + 1, l2 ? l2 : none, INK_TEXT);
    line_at (P_MSG + 2, l3 ? l3 : none, INK_TEXT);
}
#ifdef __CC65__
#pragma code-name (pop)
#endif

/* --- the radar ------------------------------------------------------- */


/* The pixel work (the C64's in hyr_c64.s): the set being drawn
 * (rad_buf, after rad_begin), and the parameters of each call. */
#ifdef __CC65__
extern ph_u8 *rad_buf;             /* (zero page) */
extern signed char rad_x, rad_y;
extern ph_u8 rad_w, rad_h, rad_v;
#pragma zpsym ("rad_buf")
#pragma zpsym ("rad_x")
#pragma zpsym ("rad_y")
#pragma zpsym ("rad_w")
#pragma zpsym ("rad_h")
#pragma zpsym ("rad_v")
void rad_begin (void);
void rad_blip (void);               /* rad_w x rad_h from rad_x, rad_y,
                                     * what is outside left out */
extern ph_u8 rad_gvn, rad_gv[6], rad_ghn, rad_gh[6];
void rad_grid (void);               /* the grid's rows (radar_grid) */
#else
static ph_u8 *rad_buf;
static signed char rad_x, rad_y;
static ph_u8 rad_w, rad_h, rad_v;

/* the radar's pixel x (0..27, multicolour), y (0..52) to v */
static void rplot (ph_i16 x, ph_i16 y, ph_u8 v)
{
    ph_u8 *b;
    ph_u8 sh;

    if (x < 0 || x >= HR_RADAR_W * 4 || y < 0 || y >= RADAR_HEIGHT)
        return;
    b = rad_buf + ((ph_u16) ((y >> 3) * HR_RADAR_W + (x >> 2)) << 3)
            + (y & 7);
    sh = (ph_u8) (6 - ((x & 3) << 1));
    *b = (ph_u8) ((*b & ~(3 << sh)) | (v << sh));
}

static void rad_begin (void)
{
}

/* all the radar's rows: the background (0x55) with, in rows rad_y ..
 * rad_h, the vertical lines' pixels at rad_gv[], and in the rows rad_gh[]
 * (down) a horizontal line from rad_x to rad_w, all of value 2 (the C64:
 * from the 4 kinds of row) */
static ph_u8 rad_gvn, rad_gv[6], rad_ghn, rad_gh[6];

static void rad_grid (void)
{
    ph_u8 y, x, k, j = rad_ghn, v;
    for (y = 0; y < HR_RADAR_H * 8; ++y)
    {
        ph_u8 vert = (ph_u8) (y >= (ph_u8) rad_y && y <= rad_h);
        ph_u8 hor = (ph_u8) (j && rad_gh[j - 1] == y);
        if (hor)
            --j;
        for (x = 0; x < HR_RADAR_W * 4; ++x)
        {
            v = 1;
            for (k = 0; k < rad_gvn; ++k)
                if (vert && rad_gv[k] == x)
                    v = 2;
            if (hor && x >= (ph_u8) rad_x && x <= rad_w)
                v = 2;
            rplot (x, y, v);
        }
    }
}

static void rad_blip (void)
{
    ph_u8 i, j;
    for (j = 0; j < rad_h; ++j)
        for (i = 0; i < rad_w; ++i)
            rplot ((ph_i16) (rad_x + i), (ph_i16) (rad_y + j), rad_v);
}
#endif

/* a blip at UQM's radar pixel x, y */
static void rblip (ph_i16 x, ph_i16 y, ph_u8 w, ph_u8 h, ph_u8 v)
{
    x >>= 1;
    if (x < -8 || x > 40 || y < -8 || y > 60)
        return;                     /* (all outside) */
    rad_x = (signed char) x;
    rad_y = (signed char) y;
    rad_w = w;
    rad_h = h;
    rad_v = v;
    rad_blip ();
}

/* the grid's lines: RADAR_X (k * GRID_STEP), RADAR_Y (MAX_Y_UNIVERSE -
 * k * GRID_STEP) (k = 50: -1, rounded down) */
#define GRID_N ((MAX_X_UNIVERSE + 1) / GRID_STEP + 1)
#ifdef __CC65__
#pragma bss-name (push, "CEBSS")    /* (hyper.cfg: $CEA0, characters 212..) */
#endif
static ph_i16 grid_x[GRID_N], grid_y[GRID_N];
#ifdef __CC65__
#pragma bss-name (pop)
#endif

#ifdef __CC65__
#pragma code-name (push, "HICODE")
#endif
static void grid_tables (void)
{
    ph_u8 k;
    ph_i16 v;
    for (k = 0; k < GRID_N; ++k)
    {
        grid_x[k] = RADAR_X (k * GRID_STEP);
        v = (ph_i16) (MAX_Y_UNIVERSE - k * GRID_STEP);
        grid_y[k] = v >= 0 ? RADAR_Y (v)
                : (ph_i16) -(ph_i16) (((ph_u16) -v * 53u + 599) / 600);
    }
}
#ifdef __CC65__
#pragma code-name (pop)
#endif

/* the radar's stars' RADAR_X, RADAR_Y, kept while they stay on it (the
 * radar list is in the table's order): the last frame's and this one's */
#ifdef __CC65__
#pragma bss-name (push, "C6BSS")    /* (hyper.cfg: $C600, not zeroed) */
#endif
static ph_u16 rc_idx[2][HY_MAX_RADAR];
static ph_i16 rc_x[2][HY_MAX_RADAR], rc_y[2][HY_MAX_RADAR];
#ifdef __CC65__
#pragma bss-name (pop)
#endif

/* the radar is drawn every 8 frames, over 4 of them (radar_phase),
 * into the set not shown: 0 clears it, 1 draws the grid, 2 the stars, 3
 * the rest; then hr_commit shows it.  All of it about the place of
 * phase 1 (rad_ox, rad_oy).  (It moves a pixel in 13.5 universe units,
 * 15 frames or more at full speed.) */

static void radar_clear (void)
{
    /* (radar_grid writes all its rows) */
    rad_buf = CHARS + (radar_shown ? HR_RADAR_A : HR_RADAR_B) * 8;
    rad_begin ();
}

/* DrawHyperGrid: the lines' places (rad_grid draws all the rows).  The
 * lines k * GRID_STEP from the scan's start, rounded down, to its end:
 * k from kx (ky) to kxe (kye) */
static void radar_grid (void)
{
    ph_u16 ux = (ph_u16) g_hy.ux, uy = (ph_u16) g_hy.uy, ex, ey;
    ph_i16 ox, oy, x, y, y0, y1, x1;
    ph_u8 k, kx, kxe, ky, kye, n;

    rad_ox = ox = (ph_i16) (RADAR_X (ux) - (RADAR_WIDTH >> 1));
    rad_oy = oy = (ph_i16) (RADAR_Y (MAX_Y_UNIVERSE - uy)
            - (RADAR_HEIGHT >> 1));

    kx = (ph_u8) (ux > (RADAR_SCAN_WIDTH >> 1)
            ? (ph_u16) (ux - (RADAR_SCAN_WIDTH >> 1)) / GRID_STEP : 0);
    ex = (ph_u16) (ux + (RADAR_SCAN_WIDTH >> 1));
    if (ex > MAX_X_UNIVERSE + 1)
        ex = MAX_X_UNIVERSE + 1;
    kxe = (ph_u8) (ex / GRID_STEP);
    ky = (ph_u8) (uy > (RADAR_SCAN_HEIGHT >> 1)
            ? (ph_u16) (uy - (RADAR_SCAN_HEIGHT >> 1)) / GRID_STEP : 0);
    ey = (ph_u16) (uy + (RADAR_SCAN_HEIGHT >> 1));
    if (ey > MAX_Y_UNIVERSE + 1)
        ey = MAX_Y_UNIVERSE + 1;
    kye = (ph_u8) (ey / GRID_STEP);

    /* the vertical lines: rows y0 .. y1 */
    y0 = (ph_i16) (RADAR_Y (MAX_Y_UNIVERSE + 1 - ey) - oy);
    y1 = (ph_i16) (grid_y[ky] - oy);
    if (y0 < 0)
        y0 = 0;
    if (y1 >= RADAR_HEIGHT)
        y1 = RADAR_HEIGHT - 1;
    n = 0;
    if (y0 <= y1)
        for (k = kx; k <= kxe; ++k)
        {
            x = (ph_i16) ((grid_x[k] - ox) >> 1);
            if (x >= 0 && x < HR_RADAR_W * 4)
                rad_gv[n++] = (ph_u8) x;
        }
    else
    {
        y0 = 1;                     /* (none) */
        y1 = 0;
    }
#ifndef __CC65__
    if (n > 6)
        abort ();
#endif
    rad_gvn = n;
    rad_y = (signed char) y0;
    rad_h = (ph_u8) y1;

    /* the horizontal: columns x0 .. x1; RADAR_X (ux + RADAR_SCAN_WIDTH /
     * 2) is RADAR_X (ux) + 28 (756 = 27 * 28): x1 is 28, the last */
    x = (ph_i16) ((grid_x[kx] - ox) >> 1);
    x1 = ex == ux + (RADAR_SCAN_WIDTH >> 1) ? HR_RADAR_W * 4 - 1
            : (ph_i16) ((RADAR_X (ex) - ox) >> 1);
    if (x < 0)
        x = 0;
    if (x1 >= HR_RADAR_W * 4)
        x1 = HR_RADAR_W * 4 - 1;
    n = 0;
    if (x <= x1)
        for (k = ky; k <= kye; ++k)
        {
            y = (ph_i16) (grid_y[k] - oy);
            if (y >= 0 && y < RADAR_HEIGHT)
                rad_gh[n++] = (ph_u8) y;    /* (k up: y down) */
        }
#ifndef __CC65__
    if (n > 6)
        abort ();
#endif
    rad_ghn = n;
    rad_x = (signed char) x;
    rad_w = (ph_u8) x1;
    rad_grid ();
}

static void radar_stars (void)
{
    ph_i16 ox = rad_ox, oy = rad_oy, x, y;
    ph_u8 i, j, on, old, nw, quasi = (ph_u8) (last_side >= 2);
    const ph_u16 *oi;
    const ph_i16 *ox_, *oy_;
    ph_u16 *ni;
    ph_i16 *nx_, *ny_;

    /* the stars (blips 92..94: by type) */
    old = rc_cur;
    nw = (ph_u8) (old ^ 1);
    on = quasi == rc_quasi ? rc_n[old] : 0;
    oi = rc_idx[old];
    ox_ = rc_x[old];
    oy_ = rc_y[old];
    ni = rc_idx[nw];
    nx_ = rc_x[nw];
    ny_ = rc_y[nw];
    j = 0;
    for (i = 0; i < g_hy.n_radar; ++i)
    {
        ph_u16 idx = g_hy.radar[i];
        const star64 *sd = (quasi ? quasi_table : star_table) + idx;
        ph_u8 type = (ph_u8) STAR_TYPE (sd->type);
        if (quasi && sd->x == ARILOU_HOME_X && sd->y == ARILOU_HOME_Y)
            type = SUPER_GIANT_STAR;
        while (j < on && oi[j] < idx)
            ++j;
        if (j < on && oi[j] == idx)
        {
            x = ox_[j];
            y = oy_[j];
        }
        else
        {
            x = RADAR_X (sd->x);
            y = RADAR_Y (MAX_Y_UNIVERSE - sd->y);
        }
        ni[i] = idx;
        nx_[i] = x;
        ny_[i] = y;
        x = (ph_i16) (x - ox);
        y = (ph_i16) (y - oy);
        if (type == DWARF_STAR)
            rblip (x, y, 1, 1, 3);
        else if (type == GIANT_STAR)
            rblip (x, (ph_i16) (y - 1), 1, 2, 3);
        else
            rblip ((ph_i16) (x - 2), (ph_i16) (y - 1), 2, 3, 3);
    }
    rc_n[nw] = g_hy.n_radar;
    rc_cur = nw;
    rc_quasi = quasi;
}

static void radar_rest (void)
{
    ph_i16 ox = rad_ox, oy = rad_oy;
    ph_u8 i;

    /* the portals (blip 95) */
    for (i = 0; i < g_hy.n_obj; ++i)
        if (g_hy.obj[i].kind == HO_PORTAL)
            rblip ((ph_i16) (RADAR_X (g_hy.obj[i].ux) - ox),
                    (ph_i16) (RADAR_Y (MAX_Y_UNIVERSE - g_hy.obj[i].uy) - oy),
                    1, 1, 2);
    /* the encounters (blip 91), in the background's colour */
    for (i = 0; i < g_uqm.n_enc; ++i)
        if (g_hy.globe[i].alive)
            rblip ((ph_i16) (RADAR_X (g_uqm.enc[i].star_x) - ox),
                    (ph_i16) (RADAR_Y (MAX_Y_UNIVERSE
                    - g_uqm.enc[i].star_y) - oy - 1), 1, 2, 0);
    /* the flagship (blip 90) */
    rblip (RADAR_WIDTH >> 1, (RADAR_HEIGHT >> 1) - 1, 1, 3, 3);
    rblip ((RADAR_WIDTH >> 1) - 2, RADAR_HEIGHT >> 1, 3, 1, 3);

    radar_swap = 1;
}

#ifdef __CC65__
void __fastcall__ rad_cells (ph_u8 code);     /* hyr_c64.s */
#define radar_cells() rad_cells (radar_shown ? HR_RADAR_B : HR_RADAR_A)
#else
static void radar_cells (void)
{
    ph_u8 r, c, code;
    code = radar_shown ? HR_RADAR_B : HR_RADAR_A;
    for (r = 0; r < HR_RADAR_H; ++r)
        for (c = 0; c < HR_RADAR_W; ++c)
            SCREEN[row40[HR_RADAR_ROW + r] + HR_RADAR_COL + c] = code++;
}
#endif

/* --- the starfield (galaxy.c, reduced) ------------------------------- */

#define NDOTS 36
#define NEAR 8                      /* dots 0..7: twice the view's move */
#define MID 20                      /* 8..19: as the view, 20..: half   */
#define DOT_W ((ph_u16) HR_PLAY_W * 32)  /* 1/32 pixels */
#define DOT_H ((ph_u16) HR_PLAY_H * 32)

/* the dots, pixel.fraction: the high byte the pixel (0 .. 239, 0 .. 199),
 * the low 1/256s (the moves are 1/32 pixels, times 8); their cells,
 * ch:cl the C64's screen address (ch 0: none); the planes' moves of this
 * frame (1/256 pixels): near x, y, mid x, y, far x, y (the C64:
 * hyr_c64.s hr_dots) */
#ifdef __CC65__
#pragma bss-name (push, "LOWBSS")   /* (main_hyper.c zeroes it) */
#endif
ph_u8 hr_dot_xl[NDOTS], hr_dot_xh[NDOTS], hr_dot_yl[NDOTS],
        hr_dot_yh[NDOTS], hr_dot_cl[NDOTS], hr_dot_ch[NDOTS];
#ifdef __CC65__
#pragma bss-name (pop)
#endif
#ifdef __CC65__
extern ph_i16 hr_dd[6];            /* (zero page) */
extern ph_i16 hr_m[2];             /* the view's move: hr_dots makes hr_dd */
#pragma zpsym ("hr_dd")
#pragma zpsym ("hr_m")
extern ph_u8 hr_scroll[12];
void hr_dots (void);
#else
static ph_i16 hr_dd[6];
/* the planes' scrolls, as a dot's place: x lo, x hi, y lo, y hi (3
 * each); a dot is at its hr_dot_* + its plane's, within the field */
static ph_u8 hr_scroll[12];
#endif
static ph_u16 dot_seed = 0x1234;

static ph_u16 dot_rand (void)
{
    dot_seed = (ph_u16) (dot_seed * 25173u + 13849u);
    return dot_seed;
}

#ifndef __CC65__
/* lo, hi + d (1/256 pixels) within 0 .. m pixels */
static void dot_add (ph_u8 *lo, ph_u8 *hi, ph_i16 d, ph_u16 m)
{
    long n = (long) (*hi << 8 | *lo) + d;
    if (n < 0)
        n += (long) m << 8;
    else if (n >= (long) m << 8)
        n -= (long) m << 8;
    *lo = (ph_u8) n;
    *hi = (ph_u8) (n >> 8);
}

/* a dot's place: lo, hi + the scroll's, within 0 .. m pixels */
static ph_u8 dot_at (ph_u8 lo, ph_u8 hi, ph_u8 slo, ph_u8 shi, ph_u16 m)
{
    ph_u16 v = (ph_u16) (hi + shi + ((lo + slo) >> 8));
    return (ph_u8) (v >= m ? v - m : v);
}

/* each plane's scroll moved by its move, the old dots off, the new on
 * (each dot moves as its plane) */
static void hr_dots (void)
{
    static const ph_u8 dot_col[3] = { 1, 3, 4 };
    ph_u8 i, pl;

    for (pl = 0; pl < 3; ++pl)
    {
        dot_add (&hr_scroll[pl], &hr_scroll[3 + pl], hr_dd[pl * 2],
                HR_PLAY_W);
        dot_add (&hr_scroll[6 + pl], &hr_scroll[9 + pl], hr_dd[pl * 2 + 1],
                HR_PLAY_H);
    }
    for (i = 0; i < NDOTS; ++i)
        if (hr_dot_ch[i])
            SCREEN[(hr_dot_ch[i] << 8 | hr_dot_cl[i]) - 0xC000] = 0;
    for (i = 0; i < NDOTS; ++i)
    {
        ph_u8 x, y;
        ph_u16 c;
        pl = (ph_u8) (i < NEAR ? 0 : i < MID ? 1 : 2);
        x = dot_at (hr_dot_xl[i], hr_dot_xh[i], hr_scroll[pl],
                hr_scroll[3 + pl], HR_PLAY_W);
        y = dot_at (hr_dot_yl[i], hr_dot_yh[i], hr_scroll[6 + pl],
                hr_scroll[9 + pl], HR_PLAY_H);
        c = (ph_u16) (row40[y >> 3] + (x >> 3));
        SCREEN[c] = (ph_u8) (HR_DOT + ((y & 7) << 3) + (x & 7));
        COLOR[c] = dot_col[i < NEAR ? 0 : i < MID ? 1 : 2];
        hr_dot_cl[i] = (ph_u8) (c + 0xC000);
        hr_dot_ch[i] = (ph_u8) ((c + 0xC000) >> 8);
    }
}
#endif

/* the planes' moves for the view's (logical): 7/32 of a pixel each */
static void dots (ph_i16 mx, ph_i16 my)
{
#ifdef __CC65__
    hr_m[0] = mx;                   /* (hr_dots: the moves below) */
    hr_m[1] = my;
#else
    ph_i16 nx = (ph_i16) (mx * 14), ny = (ph_i16) (my * 14);

    far_d[0] = (ph_i16) (far_d[0] + mx * 7);
    far_d[1] = (ph_i16) (far_d[1] + my * 7);
    hr_dd[0] = (ph_i16) (nx * 8);
    hr_dd[1] = (ph_i16) (ny * 8);
    hr_dd[2] = (ph_i16) ((nx >> 1) * 8);
    hr_dd[3] = (ph_i16) ((ny >> 1) * 8);
    hr_dd[4] = (ph_i16) ((far_d[0] >> 1) * 8);
    hr_dd[5] = (ph_i16) ((far_d[1] >> 1) * 8);
    far_d[0] &= 1;
    far_d[1] &= 1;
#endif
    hr_dots ();
}

/* --- the sprites ----------------------------------------------------- */

/* a star's colour by its frame (type * 6 + colour): star_col[f % 6] */
#define SC 14, 13, 8, 10, 15, 7
static const ph_u8 star_col[32] = { SC, SC, SC, SC, SC, 14, 13 };
#undef SC

#define PLAY_CX (HR_PLAY_W / 2)
#define PLAY_CY (HR_PLAY_H / 2)

/* UQM's pixels at 7/8 */
/* v * 7 / 8, rounded towards 0: v - ceil (v / 8) up, -(w - floor (w / 8))
 * of w = -v down (in 16 bits, as (ph_i32) v * 7 >> 3 gave) */
#ifdef __CC65__
/* hy_c64.s: scale78 (hy_screen_dx (lx)), the same of y */
ph_i16 __fastcall__ hr_scrx (ph_i32 lx);
ph_i16 __fastcall__ hr_scry (ph_i32 ly);
#else
#define hr_scrx(lx) scale78 (hy_screen_dx (lx))
#define hr_scry(ly) scale78 (hy_screen_dy (ly))

static ph_i16 scale78 (ph_i16 v)
{
    ph_u16 w;
    if (v >= 0)
    {
        w = (ph_u16) v;
        return (ph_i16) (w - ((ph_u16) (w + 7u) >> 3));
    }
    w = (ph_u16) (0u - (ph_u16) v);
    return (ph_i16) (0u - (ph_u16) (w - (w >> 3)));
}
#endif


/* a sprite (block: in the bank) on logical lx, ly; big: expanded */
/* a sprite at the place lp[0], lp[1] (logical; block, big 0 or 1, col):
 * the next (n_spr) when it is on the play area (the C64: hyr_c64.s) */
#ifdef __CC65__
extern ph_u8 sp_blk, sp_big, sp_col;
void __fastcall__ hr_spr (const ph_i32 *lp);
#define spr_put(lp, block, big, col) \
        (sp_blk = (block), sp_big = (big), sp_col = (col), hr_spr (lp))
#else
static void spr_put (const ph_i32 *lp, ph_u8 block, ph_u8 big, ph_u8 col)
{
    ph_i32 lx = lp[0], ly = lp[1];
    ph_i16 x, y;
    ph_u8 s, bit;

    if (n_spr >= 8)
        return;
    x = (ph_i16) (PLAY_CX + hr_scrx (lx) - (big ? 24 : 12));
    y = (ph_i16) (PLAY_CY + hr_scry (ly) - (big ? 20 : 10));
    if (x + (big ? 48 : 24) <= 0 || x >= HR_PLAY_W
            || y + (big ? 42 : 21) <= 0 || y >= HR_PLAY_H)
        return;
    s = n_spr++;
    bit = (ph_u8) (1 << s);
    x = (ph_i16) (x + 24);
    if (x < 0)
        x = (ph_i16) (x + 504);     /* PAL: left of the line's start */
    hr_shadow.xy[s * 2] = (ph_u8) x;
    if (x > 255)
        hr_shadow.msb |= bit;
    hr_shadow.xy[s * 2 + 1] = (ph_u8) (y + 50);
    hr_shadow.ptr[s] = block;
    hr_shadow.col[s] = col;
    hr_shadow.on |= bit;
    hr_shadow.mc |= bit;
    hr_shadow.prio |= bit;
    if (big)
    {
        hr_shadow.expx |= bit;
        hr_shadow.expy |= bit;
    }
}
#endif

static void sprites (void)
{
    ph_u8 i, quasi = (ph_u8) (last_side >= 2);
    const hy_globe *g;
    const enc64 *e;
    const hy_obj *o;

    hr_shadow.msb = hr_shadow.on = hr_shadow.expx = hr_shadow.expy = hr_shadow.mc = hr_shadow.prio = 0;
    n_spr = 1;
    if (g_hy.ship.mode != HM_GONE)
    {
        /* the flagship: hires, expanded, its hot spot in the middle */
        hr_shadow.xy[0] = (ph_u8) (24 + PLAY_CX - 24);
        hr_shadow.xy[1] = (ph_u8) (50 + PLAY_CY - 20);
        hr_shadow.ptr[0] = HR_BLOCK (HY_SPR_SHIP + g_hy.ship.frame);
        hr_shadow.col[0] = 1;
        hr_shadow.on = hr_shadow.expx = hr_shadow.expy = 1;
    }
    /* the globes, in front of the stars */
    for (i = g_uqm.n_enc, g = g_hy.globe, e = g_uqm.enc; i; --i, ++g, ++e)
        if (g->alive && g->shown)
            spr_put (&e->log_x, HR_BLOCK (HY_SPR_STARS + g->frame), 0, 0);
    for (i = g_hy.n_obj, o = g_hy.obj; i; --i, ++o)
    {
        ph_u8 col;
        if (quasi)
            col = (ph_u8) (o->frame == 5 ? 6 : 10);
        else if (o->kind == HO_PORTAL)
            col = 5;
        else
            col = star_col[o->frame & 31];   /* (frames 0 .. 23) */
        spr_put (&o->lx, HR_BLOCK ((quasi ? HY_SPR_QUASI
                : HY_SPR_STARS) + o->frame), 1, col);
    }
}

/* --- the frame ------------------------------------------------------- */

void hr_init (void)
{
    ph_u8 i, r;

    for (r = 0; r < HR_ROWS; ++r)
        row40[r] = (ph_u16) r * HR_COLS;
    for (i = 0; i < 96; ++i)
        glyph[i] = HR_FONT;         /* the space */
    for (i = 0; i < HY_FONT_CHARS; ++i)
        glyph[HY_FONT_ORDER[i] - 32] = (ph_u8) (HR_FONT + i);

    /* the characters (the font's: hr_setup) */
#ifndef __CC65__
    hr_setup ();
#endif
    memset (CHARS, 0, HR_FONT * 8);
    for (i = 0; i < 64; ++i)
        CHARS[(HR_DOT + i) * 8 + (i >> 3)] = (ph_u8) (0x80 >> (i & 7));
    memset (CHARS + HR_PAPER * 8, 0xAA, 8);
    memset (CHARS + HR_RADAR_A * 8, 0x55, HR_RADAR_W * HR_RADAR_H * 8 * 2);

    /* the screen: the playfield empty, the panel paper */
    for (r = 0; r < HR_ROWS; ++r)
    {
        ph_u16 o = row40[r];
        memset (SCREEN + o, 0, HR_PLAY_COLS);
        memset (COLOR + o, 1, HR_PLAY_COLS);
        memset (SCREEN + o + HR_PLAY_COLS, HR_PAPER, HR_COLS - HR_PLAY_COLS);
        memset (COLOR + o + HR_PLAY_COLS, INK_TEXT, HR_COLS - HR_PLAY_COLS);
    }
    radar_shown = 0;
    radar_swap = 0;
    rc_cur = rc_quasi = 0;
    radar_cells ();
    radar_clear ();
    radar_phase = 1;
    grid_tables ();
    rc_n[0] = rc_n[1] = 0;

    for (i = 0; i < NDOTS; ++i)
    {
        ph_u16 v = (ph_u16) ((dot_rand () % DOT_W) * 8);
        hr_dot_xl[i] = (ph_u8) v;
        hr_dot_xh[i] = (ph_u8) (v >> 8);
        v = (ph_u16) ((dot_rand () % DOT_H) * 8);
        hr_dot_yl[i] = (ph_u8) v;
        hr_dot_yh[i] = (ph_u8) (v >> 8);
        hr_dot_ch[i] = 0;
    }
    far_d[0] = far_d[1] = 0;
    memset (hr_scroll, 0, sizeof hr_scroll);
    memset (&hr_shadow, 0, sizeof hr_shadow);
    last_side = 0xFF;
    last_auto = 0xFF;

#ifdef __CC65__
    VIC[0x11] = 0x0B;               /* blank while it changes */
    CIA2_PA = (ph_u8) ((CIA2_PA & 0xFC) | 0);   /* VIC bank 3 */
    VIC[0x18] = 0x02;               /* screen $C000, characters $C800 */
    VIC[0x16] = 0x18;               /* multicolour, 40 columns */
    VIC[0x15] = 0;
    VIC[0x20] = 0;                  /* black border */
    VIC[0x22] = HR_RADAR_PAPER;
    VIC[0x23] = HR_PAPER_COL;
    VIC[0x25] = HR_SPR_MC1;
    VIC[0x26] = HR_SPR_MC2;
#endif
}

void hr_setup (void)
{
    memcpy (CHARS + HR_FONT * 8, hy_font, sizeof hy_font);
#ifdef __CC65__
    /* the sprites' data: under the I/O, and the last at $C400 */
    __asm__ ("sei");
    CPU_PORT = 0x34;
    memcpy (SPR_MEM, hy_sprites, 64 * 64);
    CPU_PORT = 0x35;
    __asm__ ("cli");
    memcpy (SPR_MEM2, hy_sprites + 64 * 64, (HY_SPR_COUNT - 64) * 64);
#else
    hr_sprmem = hy_sprites;
#endif
}

void hr_off (void)
{
#ifdef __CC65__
    VIC[0x11] = 0x0B;
    VIC[0x15] = 0;
#endif
}

void hr_frame (ph_u8 events)
{
    ph_u8 side = (ph_u8) GET_GS1 (ARILOU_SPACE_SIDE);
    ph_u8 autop = (ph_u8) (g_uqm.autopilot_x != NO_AUTOPILOT);

    PROF_START ();
    if ((side >= 2) != (last_side >= 2) || last_side == 0xFF)
    {
        last_side = side;
        hr_shadow.bg = side >= 2 ? HR_BG_QUASI : HR_BG_HYPER;
        draw_panel ();
        events = 0;
    }
    last_side = side;
    if (events & HE_COORDS)
        update_coords ();
    if (events & HE_FUEL)
        update_fuel ();
    if (events & HE_DAY)
        draw_date ();
    if (autop != last_auto)
    {
        last_auto = autop;
        line_at (P_AUTO, autop ? "AUTOPILOT" : "", INK_AUTO);
    }

    PROF_LAP (6);
    dots (g_hy.move_x, g_hy.move_y);
    PROF_LAP (7);
    sprites ();
    PROF_LAP (8);
    switch (radar_phase)
    {
        case 0:
            radar_clear ();
            PROF_LAP (14);
            break;
        case 1:
            radar_grid ();
            PROF_LAP (11);
            break;
        case 2:
            radar_stars ();
            PROF_LAP (12);
            break;
        case 3:
            radar_rest ();
            PROF_LAP (13);
            break;
    }
    radar_phase = (ph_u8) ((radar_phase + 1) & 7);
    PROF_LAP (9);
}

#ifdef __CC65__
void hr_vic_put (void);
#endif

void hr_commit (void)
{
    PROF_START ();
    if (radar_swap)
    {
        radar_shown ^= 1;
        radar_cells ();
        radar_swap = 0;
    }
#ifdef __CC65__
    hr_vic_put ();                  /* hyr_c64.s: hr_shadow to the VIC */
#endif
    PROF_LAP (10);
}

#if !defined(__CC65__) || defined(HY_RCHK)  /* the checks only */
ph_u16 hr_hash (void)
{
    ph_u16 h = 0, i;
    const ph_u8 *p;

    for (i = 0; i < 1000; ++i)
        h = (ph_u16) (((h << 1) | (h >> 15)) ^ SCREEN[i]
                ^ ((COLOR[i] & 15) << 8));
    p = CHARS + HR_RADAR_A * 8;
    for (i = 0; i < HR_RADAR_W * HR_RADAR_H * 8 * 2; ++i)
        h = (ph_u16) (((h << 1) | (h >> 15)) ^ p[i]);
    p = (const ph_u8 *) &hr_shadow;
    for (i = 0; i < sizeof hr_shadow; ++i)
        h = (ph_u16) (((h << 1) | (h >> 15)) ^ p[i]);
    return h;
}
#endif
