/*
 *  bitmap64.c - drawing on the hires bitmap (bitmap64.h).
 *
 *  Strict C89.
 */

#include "bitmap64.h"

#include <string.h>

/* the text is ASCII, as the font (data/tiny64.h) and the star names
 * (data/stars64.h): cc65 would make the literals PETSCII */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#define TINY64_DATA
#include "data/tiny64.h"

#ifndef __CC65__
ph_u8 bm_bitmap_mem[8000];
ph_u8 bm_screen_mem[1000];
#endif

/* (the C64: in $0200-$06FF, LOWBSS, free in the bitmap programs) */
#ifdef __CC65__
#pragma bss-name (push, "LOWBSS")
#endif
ph_u8 bm_prio[BM_COLS * BM_ROWS];
#ifdef __CC65__
#pragma bss-name (pop)
#endif
ph_i16 bm_x0, bm_x1 = BM_WIDTH, bm_y0, bm_y1 = BM_HEIGHT;

/* each cell row's first byte in the bitmap and in the screen matrix */
static const ph_u16 row_bitmap[BM_ROWS] =
{
    0, 320, 640, 960, 1280, 1600, 1920, 2240, 2560, 2880, 3200, 3520,
    3840, 4160, 4480, 4800, 5120, 5440, 5760, 6080, 6400, 6720, 7040,
    7360, 7680
};
static const ph_u16 row_cell[BM_ROWS] =
{
    0, 40, 80, 120, 160, 200, 240, 280, 320, 360, 400, 440, 480, 520,
    560, 600, 640, 680, 720, 760, 800, 840, 880, 920, 960
};
static const ph_u8 bit[8] = { 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1 };

#ifdef __CC65__
#define VIC ((volatile ph_u8 *) 0xD000)
#define CIA2_PA (*(volatile ph_u8 *) 0xDD00)
#endif

void
bm_init (void)
{
    bm_clear (1, 0);
#ifdef __CC65__
    VIC[0x11] = 0x0B;               /* blank while it changes */
    CIA2_PA = (ph_u8) ((CIA2_PA & 0xFC) | 0);   /* VIC bank 3 */
    VIC[0x18] = 0x08;               /* screen $C000, bitmap $E000 */
    VIC[0x16] = 0x08;               /* hires, 40 columns */
    VIC[0x15] = 0;                  /* no sprites */
    VIC[0x20] = 0;                  /* black border */
    VIC[0x11] = 0x3B;               /* bitmap, display on, 25 rows */
#endif
}

void
bm_off (void)
{
#ifdef __CC65__
    VIC[0x11] = 0x0B;
    VIC[0x15] = 0;
#endif
}

void
bm_clear (ph_u8 fg, ph_u8 bg)
{
    memset (BM_BITMAP, 0, 8000);
    memset (BM_SCREEN, (ph_u8) (fg << 4 | bg), 1000);
    memset (bm_prio, 0, sizeof bm_prio);
}

void
bm_clear_cells (ph_u8 cx, ph_u8 cy, ph_u8 w, ph_u8 h, ph_u8 fg, ph_u8 bg)
{
    ph_u8 r;

    for (r = cy; r < cy + h; ++r)
    {
        ph_u16 c = row_cell[r] + cx;

        memset (BM_BITMAP + row_bitmap[r] + (ph_u16) cx * 8, 0,
                (ph_u16) w * 8);
        memset (BM_SCREEN + c, (ph_u8) (fg << 4 | bg), w);
        memset (bm_prio + c, 0, w);
    }
}

void
bm_clip (ph_i16 x0, ph_i16 y0, ph_i16 x1, ph_i16 y1)
{
    bm_x0 = x0;
    bm_y0 = y0;
    bm_x1 = x1;
    bm_y1 = y1;
}

#define IN_CLIP(x, y) ((x) >= bm_x0 && (x) < bm_x1 && (y) >= bm_y0 \
        && (y) < bm_y1)
#define CELL(x, y) (row_cell[(ph_u8) (y) >> 3] + ((ph_u16) (x) >> 3))

void
bm_plot (ph_i16 x, ph_i16 y)
{
    if (!IN_CLIP (x, y))
        return;
    BM_BITMAP[row_bitmap[(ph_u8) y >> 3] + ((ph_u16) x & 0x1F8)
            + ((ph_u8) y & 7)] |= bit[(ph_u8) x & 7];
}

/* (the IP groups'; ORBIT's landing spot) */
#if !defined (__CC65__) || defined (PRG_SOLARSYS) \
        || (defined (PRG_ORBIT) && !defined (OR_RCHK))
#ifdef __CC65__
#pragma static-locals (push, on)
#endif
void
bm_xor_row (ph_i16 x, ph_i16 y, ph_u16 bits)
{
    ph_i16 d;

    if (y < bm_y0 || y >= bm_y1)
        return;
    if (x >= bm_x0 && x <= (ph_i16) (bm_x1 - 16) && x < 256)
        goto in;                    /* (all 16 in the clip) */
    d = (ph_i16) (bm_x0 - x);       /* the pixels left of the clip */
    if (d > 0)
    {
        if (d >= 16)
            return;
        bits &= (ph_u16) (0xFFFFu >> d);
    }
    d = (ph_i16) (bm_x1 - x);       /* right of it */
    if (d < 16)
    {
        if (d <= 0)
            return;
        bits &= (ph_u16) ~(0xFFFFu >> d);
    }
    if (x < 0)
    {   /* (those pixels are gone) */
        bits = (ph_u16) (bits << -x);
        x = 0;
    }
    if (!bits || x > 255)
        return;
in:
    bm_dx = (ph_u8) x;
    bm_dy = (ph_u8) y;
    bm_l0 = (ph_u8) (bits >> 8);
    bm_l1 = (ph_u8) bits;
    bm_xor_core ();
}
#ifdef __CC65__
#pragma static-locals (pop)
#endif
#endif

#ifndef __CC65__                    /* C64: bm_c64.s */
void
bm_xor_core (void)
{
    ph_u8 *p, sh = bm_dx & 7, hi = bm_l0, lo = bm_l1;

    p = BM_BITMAP + row_bitmap[bm_dy >> 3] + (bm_dx & 0xF8) + (bm_dy & 7);
    p[0] ^= (ph_u8) (hi >> sh);
    /* (bytes right of the row are 0: the clip is in it) */
    if ((hi = (ph_u8) ((ph_u8) (hi << (8 - sh)) | (lo >> sh))) != 0)
        p[8] ^= hi;
    if ((lo = (ph_u8) (lo << (8 - sh))) != 0)
        p[16] ^= lo;
}
#endif

ph_u8
bm_cell (ph_i16 x, ph_i16 y, ph_u8 fg, ph_u8 prio)
{
    ph_u16 c;

    if (!IN_CLIP (x, y))
        return 0;
    c = CELL (x, y);
    if (bm_prio[c] > prio)
        return 0;
    bm_prio[c] = prio;
    BM_SCREEN[c] = (ph_u8) (fg << 4 | (BM_SCREEN[c] & 0x0F));
    return 1;
}

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
void
bm_cell_bg (ph_u8 cx, ph_u8 cy, ph_u8 bg)
{
    ph_u16 c = row_cell[cy] + cx;

    BM_SCREEN[c] = (ph_u8) ((BM_SCREEN[c] & 0xF0) | bg);
}
#endif

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
ph_u8
bm_cell_prio (ph_i16 x, ph_i16 y)
{
    if (!IN_CLIP (x, y))
        return 0;
    return bm_prio[CELL (x, y)];
}
#endif

/* the cores' arguments (bitmap64.h) */
ph_u8 bm_fgs, bm_pr;
ph_i16 bm_cx, bm_cy, bm_rx;
ph_u8 bm_frac;
ph_u8 bm_lx, bm_ly, bm_l0, bm_l1;
ph_u16 bm_gx;
ph_u8 bm_gy;
const ph_u8 *bm_gp;
ph_i16 bm_tx;
const char *bm_ts;
ph_u8 bm_dx, bm_dy;

#ifndef __CC65__
/* the host's cores: as bm_c64.s, step by step */

/* a cell's colour unless its priority is higher; 1 if set */
static ph_u8
core_cell (ph_u16 x, ph_u8 y)
{
    ph_u16 c = row_cell[y >> 3] + (x >> 3);

    if (bm_prio[c] > bm_pr)
        return 0;
    bm_prio[c] = bm_pr;
    BM_SCREEN[c] = (ph_u8) (bm_fgs | (BM_SCREEN[c] & 0x0F));
    return 1;
}

static void
core_plot (ph_u8 x, ph_u8 y)
{
    BM_BITMAP[row_bitmap[y >> 3] + (x & 0xF8) + (y & 7)] |= bit[x & 7];
}

/* an oval's point: nothing in a cell of a higher priority */
static void
oval_dot (ph_i16 x, ph_i16 y)
{
    if ((ph_u16) x >= BM_MAP_W || (ph_u16) y >= BM_MAP_H)
        return;
    if (core_cell ((ph_u16) x, (ph_u8) y))
        core_plot ((ph_u8) x, (ph_u8) y);
}

/* the midpoint circle, y scaled: sx, sy = x, y * frac / 256, kept as
 * running sums */
void
bm_oval_core (void)
{
    ph_i16 x = 0, y = bm_rx, d = (ph_i16) (1 - bm_rx), sx, sy;
    ph_u32 ax = 0, ay = (ph_u32) bm_rx * bm_frac;

    while (x <= y)
    {
        sx = (ph_i16) (ax >> 8);
        sy = (ph_i16) (ay >> 8);
        oval_dot (bm_cx + x, bm_cy + sy);
        oval_dot (bm_cx - x, bm_cy + sy);
        oval_dot (bm_cx + x, bm_cy - sy);
        oval_dot (bm_cx - x, bm_cy - sy);
        oval_dot (bm_cx + y, bm_cy + sx);
        oval_dot (bm_cx - y, bm_cy + sx);
        oval_dot (bm_cx + y, bm_cy - sx);
        oval_dot (bm_cx - y, bm_cy - sx);
        if (d < 0)
            d = (ph_i16) (d + 2 * x + 3);
        else
        {
            d = (ph_i16) (d + 2 * (x - y) + 5);
            --y;
            ay -= bm_frac;
        }
        ++x;
        ax += bm_frac;
    }
}

/* the even pixels of each cell of priority 0, x bm_l0..bm_l1 */
void
bm_hline_core (void)
{
    ph_u16 x = bm_l0;
    ph_u8 hi, y = bm_ly;

    while (x <= bm_l1)
    {
        hi = (x | 7) > bm_l1 ? (ph_u8) (bm_l1 & 7) : 7;
        if (!bm_prio[row_cell[y >> 3] + (x >> 3)])
            BM_BITMAP[row_bitmap[y >> 3] + (x & 0xF8) + (y & 7)] |=
                (ph_u8) (0xAA & (0xFF >> (x & 7)) & (0xFF << (7 - hi)));
        x = (x | 7) + 1;
    }
}

void
bm_vline_core (void)
{
    ph_u16 y;

    for (y = bm_l0; y <= bm_l1; y += 2)
        if (!bm_prio[row_cell[y >> 3] + (bm_lx >> 3)])
            core_plot (bm_lx, (ph_u8) y);
}

/* the glyph bm_gp's pixels at bm_gx, bm_gy */
static void
glyph_rows (void)
{
    ph_u8 r, sh = (ph_u8) (bm_gx & 7), y;
    ph_u8 *p;
    ph_u16 v;

    for (r = 0; r < TINY_HEIGHT; ++r)
    {
        if (!bm_gp[1 + r])
            continue;
        y = (ph_u8) (bm_gy + r);
        p = BM_BITMAP + row_bitmap[y >> 3] + (bm_gx & 0x1F8) + (y & 7);
        v = (ph_u16) ((ph_u16) bm_gp[1 + r] << 8) >> sh;
        p[0] |= (ph_u8) (v >> 8);
        if (v & 0xFF)
            p[8] |= (ph_u8) v;
    }
}

/* the string bm_ts from bm_tx on row bm_gy: each glyph wholly in the
 * clip rectangle drawn, then the cells of what was drawn coloured;
 * bm_tx is left after the last glyph and its space */
void
bm_text_core (void)
{
    ph_u8 c, w, r, r1, drawn = 0;
    const ph_u8 *g;
    ph_i16 x = bm_tx, xs = 0, xe = 0;
    ph_u16 col, c1;

    while ((c = (ph_u8) *bm_ts++) != 0)
    {
        if (c < TINY_FIRST || c > TINY_LAST)
            c = 0x3F;               /* '?' */
        g = tiny64[c - TINY_FIRST];
        w = g[0];
        if (w && x >= bm_x0 && x + w <= bm_x1)
        {
            bm_gx = (ph_u16) x;
            bm_gp = g;
            glyph_rows ();
            if (!drawn)
                xs = x;
            drawn = 1;
            xe = x + w;
        }
        x += w + TINY_SPACE;
    }
    bm_tx = x;
    if (!drawn)
        return;
    r1 = (ph_u8) ((bm_gy + TINY_HEIGHT - 1) >> 3);
    c1 = (ph_u16) (xe - 1) >> 3;
    for (r = (ph_u8) (bm_gy >> 3); r <= r1; ++r)
        for (col = (ph_u16) xs >> 3; col <= c1; ++col)
            core_cell ((ph_u16) (col << 3), (ph_u8) (r << 3));
}

void
bm_star_dot_core (void)
{
    core_cell (bm_dx, bm_dy);
    core_plot (bm_dx, bm_dy);
}

void
bm_odot_core (void)
{
    if (core_cell (bm_dx, bm_dy))
        core_plot (bm_dx, bm_dy);
}
#endif /* !__CC65__ */

void
bm_oval (ph_i16 cx, ph_i16 cy, ph_i16 rx, ph_u8 ry_frac, ph_u8 fg,
        ph_u8 prio)
{
    ph_i16 sy;

    if (rx < 0)
        rx = 0;
    else if (rx > 8000)
        rx = 8000;
    /* nothing to draw if the whole oval is off the map */
    sy = (ph_i16) (((ph_u16) rx >> 8) * ry_frac
            + (((ph_u16) rx & 0xFF) * ry_frac >> 8));
    if (cx + rx < 0 || cx - rx >= BM_MAP_W || cy + sy < 0
            || cy - sy >= BM_MAP_H)
        return;
    if (rx == 0)
    {
        if ((ph_u16) cx < BM_MAP_W && (ph_u16) cy < BM_MAP_H
                && bm_cell (cx, cy, fg, prio))
            bm_plot (cx, cy);
        return;
    }
    bm_fgs = (ph_u8) (fg << 4);
    bm_pr = prio;
    bm_cx = cx;
    bm_cy = cy;
    bm_rx = rx;
    bm_frac = ry_frac;
    bm_oval_core ();
}

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
void
bm_hline_free (ph_i16 x0, ph_i16 x1, ph_i16 y)
{
    if (y < bm_y0 || y >= bm_y1 || (ph_u16) y >= BM_MAP_H)
        return;
    if (x0 < bm_x0)
        x0 = bm_x0;
    if (x0 < 0)
        x0 = 0;
    if (x1 > bm_x1 - 1)
        x1 = bm_x1 - 1;
    if (x1 > BM_MAP_W - 1)
        x1 = BM_MAP_W - 1;
    if (x0 > x1)
        return;
    bm_ly = (ph_u8) y;
    bm_l0 = (ph_u8) x0;
    bm_l1 = (ph_u8) x1;
    bm_hline_core ();
}
#endif

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
void
bm_vline_free (ph_i16 x, ph_i16 y0, ph_i16 y1)
{
    if (x < bm_x0 || x >= bm_x1 || (ph_u16) x >= BM_MAP_W)
        return;
    if (y0 < bm_y0)
        y0 = bm_y0;
    if (y0 < 0)
        y0 = 0;
    if (y1 > bm_y1 - 1)
        y1 = bm_y1 - 1;
    if (y1 > BM_MAP_H - 1)
        y1 = BM_MAP_H - 1;
    y0 += y0 & 1;
    if (y0 > y1)
        return;
    bm_lx = (ph_u8) x;
    bm_l0 = (ph_u8) y0;
    bm_l1 = (ph_u8) y1;
    bm_vline_core ();
}
#endif

ph_i16
bm_text_width (const char *s)
{
    ph_i16 w = 0;
    ph_u8 c;

    while ((c = (ph_u8) *s++) != 0)
    {
        if (c < TINY_FIRST || c > TINY_LAST)
            c = 0x3F;               /* '?' */
        w += tiny64[c - TINY_FIRST][0] + TINY_SPACE;
    }
    return w ? w - TINY_SPACE : 0;
}

ph_i16
bm_text (ph_i16 x, ph_i16 y, const char *s, ph_u8 fg, ph_u8 prio)
{
    if (y < bm_y0 || y + TINY_HEIGHT > bm_y1 || y < 0
            || y > BM_HEIGHT - TINY_HEIGHT)
        return x + bm_text_width (s);
    bm_fgs = (ph_u8) (fg << 4);
    bm_pr = prio;
    bm_gy = (ph_u8) y;
    bm_tx = x;
    bm_ts = s;
    bm_text_core ();
    return bm_tx - TINY_SPACE;
}

#if !defined (PRG_SOLARSYS)  /* (SOLARSYS: unused) */
void
bm_clear_rows (ph_u8 cx, ph_u8 w, ph_u8 y, ph_u8 h)
{
    ph_u8 *p, c;

    for (; h; --h, ++y)
    {
        p = BM_BITMAP + row_bitmap[y >> 3] + (ph_u16) cx * 8 + (y & 7);
        for (c = 0; c < w; ++c, p += 8)
            *p = 0;
    }
}
#endif

#if !defined (PRG_SOLARSYS) || defined (SS_RCHK)  /* (SOLARSYS: its check) */
ph_u16
bm_hash (void)
{
    ph_u16 a = 0, b = 0, i;
    const ph_u8 *p = BM_BITMAP;

    for (i = 0; i < 8000; ++i)
    {
        a += *p++;
        if (a >= 255)
            a -= 255;
        b += a;
        if (b >= 255)
            b -= 255;
    }
    p = BM_SCREEN;
    for (i = 0; i < 1000; ++i)
    {
        a += *p++;
        if (a >= 255)
            a -= 255;
        b += a;
        if (b >= 255)
            b -= 255;
    }
    return (ph_u16) (b << 8 | a);
}
#endif
