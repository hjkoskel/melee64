/*
 *  lnddraw64.c - the surface's characters and map (lnddraw64.h).
 *  Strict C89.
 */

#include <string.h>

#ifdef PRG_LANDER
#define PLAN64_TOPO                 /* (the topo overlay's, too) */
#endif
#include "lnddraw64.h"
#include "elemcol64.h"
#include "data/lander64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifndef LD_MAP_AT
ph_u8 ld_map[LD_ROWS * LD_COLS];
#endif
ph_u8 ld_col[3];
/* the nodes' boxes (ld_begin, ld_nodes, ld_finds): by the dot's colour
 * (a category's, then the finds' symbols': ld_fbox) and the ground's
 * level at the node,
 * the level whose colour is furthest in brightness from both (the least
 * of the two the most), as its pattern */
ph_u8 ld_box[9 * 3];            /* (game/lndfind_c64.s's too) */
/* (game/lnd_c64.s ld_ring's) the dot's size, the box's pattern, the
 * dot's ("11": its element's colour, the colour RAM's) */
#ifdef __CC65__
extern ph_u8 ld_rsz, ld_rpat, ld_rdot;
void __fastcall__ ld_ring (ph_u8 *p);
#else
static ph_u8 ld_rsz, ld_rpat, ld_rdot;
static void ld_ring (ph_u8 *p);
#endif
/* the world's find's symbol (ld_begin, ld_finds, game/lnd_c64.s
 * ld_fput): its pixels' bytes, its box's, in its four characters'
 * order; its colour's category */
#ifdef __CC65__
extern ph_u8 ld_fs[64];
void __fastcall__ ld_fput (ph_u8 *p);
#else
static ph_u8 ld_fs[64];
static void ld_fput (ph_u8 *p);
#endif
/* (game/lndfind_c64.s's too) its colour: of the colour RAM's eight, the
 * one furthest in brightness from the ground's three (the nearest the
 * most; white first); its box's pattern on each level (ld_box's) */
ph_u8 ld_fcol;
#define ld_fbox (ld_box + 8 * 3)
#ifdef __CC65__
void __fastcall__ ld_finds (ph_u8 *set);
ph_u8 * __fastcall__ ld_fcell (ph_u8 i);
#define sym_cell ld_fcell
#endif
/* (the nodes': ld_nodes's, after the start) */
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma bss-name (push, "LTOPBSS")  /* (prg.cfg LTOPRAM: after the start) */
#endif
ph_u8 ld_ncol[LD_NODE_N];
ph_u8 ld_node_ch[LND_MAX_NODES];
ph_u8 ld_n_ch;
/* the first of the special finds' symbols' characters (ld_finds: from
 * the top down, four each) */
ph_u8 ld_sym;
/* each node character's ground (the character it took the place of;
 * game/lndfind_c64.s's too) */
ph_u8 ld_ground[LD_NODE_N];
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma bss-name (pop)
#endif

/* the categories' colours (elemcol64.h: the cargo menu's, ORBIT's scan's) */
const ph_u8 ld_cat_col[8] = { ELEMENT_COLOR_LIST };

/* a cell's elevation (-128..127) to its level (the C64's ld_row:
 * game/lnd_c64.s) */
#ifdef __CC65__
#define level ld_lev
/* (main_lander.c's, in the low RAM, $0200..: ld_begin fills it all; a
 * load saves that RAM and puts it back, game/disk_c64.s) */
extern ph_u8 ld_lev[256];
#else
static ph_u8 level[256];
#endif

/* the C64's colours' brightness (0 black .. 8 white) */
static const ph_u8 luma[16] = {
    0, 8, 2, 6, 3, 5, 1, 7, 3, 1, 5, 2, 4, 7, 4, 6
};

#if defined (__CC65__) && defined (PRG_LANDER)
/* (the start's: ld_begin before the map is made, prg.cfg ENTCODE; ld_chars,
 * ld_nodes after the files are in, LNDLATE: game/main_lander.c) */
#define LND_START_SEGS
#pragma code-name (push, "ENTCODE")
#pragma rodata-name (push, "ENTDATA")
#endif
/* (the symbols' rows and colours: ld_begin's) */
#define FINDS64_DATA
#include "data/finds64.h"
/* a nibble's four pixels, each "11" */
static const ph_u8 spread[16] = {
    0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F,
    0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF
};

void
ld_begin (ph_i16 base)
{
    const ph_u8 *t;
    ph_i16 v;
    ph_u16 i;

    t = lnd_terrain[lnd_w.type][lnd_w.temperature > HOT_THRESHOLD ? 2
            : lnd_w.temperature > COLD_THRESHOLD ? 1 : 0];
    for (i = 0; i < 256; ++i)
    {
        v = (ph_i16) ((ph_i16) (ph_s8) (ph_u8) i + base);
        if (v < 0)
            v = 0;
        else if (v > 255)
            v = 255;
        level[i] = (ph_u8) (v < t[0] ? 0 : v < t[1] ? 1 : 2);
    }
    ld_col[0] = t[2];
    ld_col[1] = t[3];
    ld_col[2] = t[4];
    /* the nodes' boxes (the colours' brightness, 0 black .. 8 white);
     * the finds' colour first */
    {
        ph_u8 k, g, l, c, s, best, *o = ld_box;
        ph_s8 e;

        for (k = 1, best = 0; k < 9; ++k)
        {
            c = luma[k & 7];
            s = 8;
            for (l = 0; l < 3; ++l)
            {
                e = (ph_s8) (luma[t[2 + l]] - c);
                if (e < 0)
                    e = (ph_s8) -e;
                if ((ph_u8) e < s)
                    s = (ph_u8) e;
            }
            if (s > best)
            {
                best = s;
                ld_fcol = (ph_u8) (k & 7);
            }
        }
        for (k = 0; k < 9; ++k)
        {
            c = luma[k < 8 ? ld_cat_col[k] : ld_fcol];
            for (g = 0; g < 3; ++g, ++o)
            {
                best = 0;
                for (l = 0; l < 3; ++l)
                {
                    e = (ph_s8) (luma[t[2 + l]] - c);
                    s = (ph_u8) (e < 0 ? -e : e);
                    e = (ph_s8) (luma[t[2 + l]] - luma[t[2 + g]]);
                    if (e < 0)
                        e = (ph_s8) -e;
                    if ((ph_u8) e < s)
                        s = (ph_u8) e;
                    if (s > best || !l)
                    {
                        best = s;
                        *o = (ph_u8) (l * 0x55);
                    }
                }
            }
        }
        ld_rdot = 0xFF;
    }
    /* the world's find's symbol (data/finds64.h), its 2 x 2 characters'
     * 32 bytes in ld_fs: its pixels ("11"), then its box's (its pixels
     * a pixel wider each way, two rows higher and lower) */
    {
        const ph_u8 *rows;
        ph_u8 y, r, d, j;

        y = lnd_find_sym ();
        rows = find_rows[y];
        for (j = 0; j < 32; ++j)
        {
            y = (ph_u8) ((j & 7) | (j & 16) >> 1);
            for (d = 0, r = (ph_u8) (y < 2 ? 0 : y - 2); r <= y + 2 && r < 16;
                    ++r)
                d |= rows[r];
            d = (ph_u8) (d | d << 1 | d >> 1);
            r = rows[y];
            if (j & 8)
            {
                r &= 15;
                d &= 15;
            }
            else
            {
                r >>= 4;
                d >>= 4;
            }
            ld_fs[j] = spread[r];
            ld_fs[j + 32] = spread[d];
        }
    }
}
#ifdef LND_START_SEGS
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif

#ifndef __CC65__
void
ld_row (ph_u8 y, const ph_s8 *cells)
{
    ph_u8 *m = ld_map + (ph_u16) (y >> 1) * LD_COLS;
    ph_u8 x, l, r;

    if (!(y & 1))
    {
        /* the top cells */
        for (x = 0; x < LD_COLS; ++x, cells += 2)
        {
            l = level[(ph_u8) cells[0]];
            r = level[(ph_u8) cells[1]];
            m[x] = (ph_u8) (l * 27 + r * 9);
        }
        if (y == MAP_HEIGHT - 1)
            for (x = 0; x < LD_COLS; ++x)       /* (no row below) */
                m[x] = (ph_u8) (m[x] + m[x] / 9);
    }
    else
        for (x = 0; x < LD_COLS; ++x, cells += 2)
        {
            l = level[(ph_u8) cells[0]];
            r = level[(ph_u8) cells[1]];
            m[x] = (ph_u8) (m[x] + l * 3 + r);
        }
}
#endif

#ifdef LND_START_SEGS
#pragma code-name (push, "LNDLATE")
#pragma rodata-name (push, "LNDLATERO")
#endif
/* a level's two-pixel pattern in all four of a byte's pixels */
static const ph_u8 fill[3] = { 0x00, 0x55, 0xAA };

void
ld_chars (ph_u8 *set)
{
    ph_u8 c, a, b, i, f, l;
    ph_u8 *p = set;

    for (c = 0; c < 81; ++c, p += 8)
    {
        /* the top line's: TL TR; the bottom's: BL BR */
        a = (ph_u8) ((fill[c / 27] & 0xF0) | (fill[c / 9 % 3] & 0x0F));
        b = (ph_u8) ((fill[c / 3 % 3] & 0xF0) | (fill[c % 3] & 0x0F));
        for (i = 0; i < 4; ++i)
        {
            p[i] = a;
            p[i + 4] = b;
        }
    }
    for (f = 0; f < LND_LAVA_N; ++f)
        for (l = 0; l < 3; ++l, p += 8)
            for (i = 0; i < 8; ++i)
                p[i] = (ph_u8) (fill[l] | lnd_lava[f][i]);
}

#ifdef LND_START_SEGS
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif

/* a node's dot in its cell (qx, qy: the cell in the character): "11"
 * pixels; by size (a deposit's 0..2; the energy's 1) */
static void
dot (ph_u8 *p, ph_u8 qx, ph_u8 qy, ph_u8 size)
{
    ph_u8 m, y0, y1, y;

    /* the cell's two pixels, or its left one */
    m = (ph_u8) (size ? 0xF0 : 0xC0);
    if (qx)
        m >>= 4;
    y0 = (ph_u8) ((qy << 2) + (size < 2 ? 1 : 0));
    y1 = (ph_u8) ((qy << 2) + (size ? 3 : 2));
    for (y = y0; y <= y1; ++y)
        p[y] |= m;
}

#ifndef __CC65__
/* (the C64's: game/lndfind_c64.s) */
ph_u8 ld_fx, ld_fy;

void
ld_sym_xy (const lnd_node *n)
{
    ph_u8 y;

    /* the characters' corner nearest the node's cell (x: around) */
    ld_fx = (ph_u8) (((n->x + 1) >> 1) - 1);
    if (ld_fx >= LD_COLS)
        ld_fx = (ph_u8) (ld_fx + LD_COLS);
    y = (ph_u8) ((n->y + 1) >> 1);
    if (y)
        --y;
    if (y > LD_ROWS - 2)
        y = LD_ROWS - 2;
    ld_fy = y;
}

/* the map's place of a symbol's character i (0 top left, 1 top right,
 * 2 bottom left, 3 bottom right), at ld_fx, ld_fy */
static ph_u8 *
sym_cell (ph_u8 i)
{
    ph_u8 c = (ph_u8) (ld_fx + (i & 1));

    if (c == LD_COLS)
        c = 0;
    return ld_map + (ph_u16) (ld_fy + (i >> 1)) * LD_COLS + c;
}

/* the node characters none (ld_nodes), then the energy nodes, before
 * the deposits: the world's find's symbol (ld_fs: 2 x 2 new characters,
 * from the top down, the node at most a cell's half from their middle),
 * where the four are the ground's (else under another's: it shows it;
 * or none left: not drawn) */
static void
ld_finds (ph_u8 *set)
{
    const lnd_node *n;
    ph_u8 k, i, b;
    ph_u8 *m;

    ld_n_ch = 0;
    ld_sym = LD_NODE_N;
    memset (ld_node_ch, 0, sizeof ld_node_ch);
    for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
    {
        if (LND_SCAN (n) != ENERGY_SCAN || lnd.node_gone[k]
                || ld_sym < 4)
            continue;
        ld_sym_xy (n);
        for (i = 0; i < 4 && *sym_cell (i) < LD_NODE; ++i)
            ;
        if (i < 4)
            continue;
        ld_rpat = ld_fbox[ld_level ((ph_i16) (n->x << 2),
                (ph_i16) (n->y << 2))];
        b = ld_sym = (ph_u8) (ld_sym - 4);
        ld_node_ch[k] = (ph_u8) (LD_NODE + b);
        for (i = 0; i < 4; ++i, ++b)
        {
            m = sym_cell (i);
            ld_ground[b] = *m;
            memcpy (set + (ph_u16) (LD_NODE + b) * 8,
                    set + (ph_u16) *m * 8, 8);
            *m = (ph_u8) (LD_NODE + b);
            ld_ncol[b] = ld_fcol;
        }
        ld_fput (set + (ph_u16) (LD_NODE + ld_sym) * 8);
    }
}
#endif

#ifdef LND_START_SEGS
#pragma code-name (push, "LNDLATE")
#pragma rodata-name (push, "LNDLATERO")
#endif
#ifndef __CC65__
/* (the C64's: game/lnd_c64.s, tools/lndcheck.py) a node's character p
 * alone in it: a box of ld_rpat's pixels, its dot of ld_rdot's in the
 * middle */
static void
ld_ring (ph_u8 *p)
{
    ph_u8 b = (ph_u8) (ld_rsz ? 0xFF : 0xFC), y;
    ph_u8 y0 = (ph_u8) (ld_rsz ? 1 : 2), y1 = (ph_u8) (ld_rsz == 2 ? 6 : 5);

    for (y = y0; y <= y1; ++y)
        p[y] = (ph_u8) ((p[y] & (ph_u8) ~b) | (ld_rpat & b));
    b = (ph_u8) (ld_rsz ? 0x3C : 0x30);
    for (y = (ph_u8) (y0 + 1); y < y1; ++y)
        p[y] = (ph_u8) ((p[y] & (ph_u8) ~b) | (ld_rdot & b));
}

/* (the C64's: game/lnd_c64.s, tools/lndcheck.py) a find's symbol into
 * its four characters' 32 bytes at p: ld_fs's box of ld_rpat's pixels,
 * its pixels "11" */
static void
ld_fput (ph_u8 *p)
{
    ph_u8 i;

    for (i = 0; i < 32; ++i)
        p[i] = (ph_u8) ((p[i] & (ph_u8) ~ld_fs[i + 32])
                | (ld_rpat & ld_fs[i + 32]) | ld_fs[i]);
}
#endif

void
ld_nodes (ph_u8 *set)
{
    const lnd_node *n;
    ph_u8 k, j, ch, c;
    ph_u8 *m;

    ld_finds (set);
    for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
    {
        if (LND_SCAN (n) != MINERAL_SCAN || lnd.node_gone[k])
            continue;
        m = ld_map + (ph_u16) (n->y >> 1) * LD_COLS + (n->x >> 1);
        ch = *m;
        c = (ph_u8) (plan_elem_cat[n->type] & 7);
        j = (ph_u8) (n->size > 2 ? 2 : n->size);
        if (ch < LD_NODE)
        {
            /* a new character: the ground's, then the dot in its middle
             * (at most a cell's half from its place) in a box a pixel
             * wider each way: the level that stands out most from both
             * the dot and the ground under it (ld_box) */
            if (ld_n_ch == ld_sym)
                continue;           /* (none left: not drawn) */
            ld_ground[ld_n_ch] = ch;
            *m = (ph_u8) (LD_NODE + ld_n_ch);
            m = set + (ph_u16) (LD_NODE + ld_n_ch) * 8;
            memcpy (m, set + (ph_u16) ch * 8, 8);
            ch = (ph_u8) (LD_NODE + ld_n_ch++);
            ld_rsz = j;
            ld_rpat = ld_box[c * 3 + ld_level ((ph_i16) (n->x << 2),
                    (ph_i16) (n->y << 2))];
            ld_ring (m);
        }
        else if (ch >= (ph_u8) (LD_NODE + ld_sym))
            continue;               /* (under a find's symbol) */
        else                        /* (another's: its dot in its cell) */
            dot (set + (ph_u16) ch * 8, (ph_u8) (n->x & 1),
                    (ph_u8) (n->y & 1), j);
        ld_ncol[ch - LD_NODE] = ld_cat_col[c];
        ld_node_ch[k] = ch;
    }
}
#ifdef LND_START_SEGS
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif

ph_u8
ld_take (ph_u8 k)
{
    ph_u8 ch = ld_node_ch[k], j;
    const lnd_node *n = &lnd_w.node[k];
    ph_u8 *m;

    if (!ch)
        return 0;
    ld_node_ch[k] = 0;
    if (ch >= (ph_u8) (LD_NODE + ld_sym))
    {
        /* a symbol: its four characters' ground back */
        ld_sym_xy (n);
        for (j = 0; j < 4; ++j)
            *sym_cell (j) = ld_ground[ch - LD_NODE + j];
        return 1;
    }
    for (j = 0; j < lnd_w.n_nodes; ++j)
        if (ld_node_ch[j] == ch && !lnd.node_gone[j])
            return 0;               /* (another's dot: it stays) */
    m = ld_map + (ph_u16) (n->y >> 1) * LD_COLS + (n->x >> 1);
    *m = ld_ground[ch - LD_NODE];
    return 1;
}

ph_u8
ld_level (ph_i16 x, ph_i16 y)
{
    ph_u8 c;

    if (y < 0 || y >= LND_H)
        return 0;
    c = ld_map[(ph_u16) (y >> 3) * LD_COLS + (ph_u8) (x >> 3)];
    if (c >= LD_NODE)
        c = ld_ground[c - LD_NODE];
    /* the cell's digit (27 TL, 9 TR, 3 BL, 1 BR) */
    if (y & 4)
        c = (ph_u8) (c % 9);
    else
        c = (ph_u8) (c / 9);
    return (ph_u8) (x & 4 ? c % 3 : c / 3);
}
