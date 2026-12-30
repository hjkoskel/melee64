/*
 *  lnddraw64.c - the surface's characters and map (lnddraw64.h).
 *  Strict C89.
 */

#include <string.h>

#ifdef PRG_LANDER
#define PLAN64_TOPO                 /* (the topo overlay's, too) */
#endif
#include "lnddraw64.h"
#include "data/lander64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifndef LD_MAP_AT
ph_u8 ld_map[LD_ROWS * LD_COLS];
#endif
ph_u8 ld_col[3];
/* (the nodes': ld_nodes's, after the start) */
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma bss-name (push, "LTOPBSS")  /* (prg.cfg LTOPRAM: after the start) */
#endif
ph_u8 ld_ncol[LD_NODE_N];
ph_u8 ld_node_ch[LND_MAX_NODES];
ph_u8 ld_n_ch;
/* each node character's ground (the character it took the place of) */
static ph_u8 ld_ground[LD_NODE_N];
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma bss-name (pop)
#endif

/* the categories' colours (ORBIT's scan, game/orbr64.c, in the colour
 * RAM's eight): light blue, orange, light grey, cyan, purple, yellow,
 * light green, light red */
const ph_u8 ld_cat_col[8] = { 6, 2, 1, 3, 4, 7, 5, 2 };

/* a cell's elevation (-128..127) to its level (the C64's ld_row:
 * game/lnd_c64.s) */
#ifdef __CC65__
#define level ld_lev
/* (in the low RAM, $0200..: ld_begin fills it all; a load saves that
 * RAM and puts it back, game/disk_c64.s) */
#pragma bss-name (push, "LOWBSS")
ph_u8 ld_lev[256];
#pragma bss-name (pop)
#else
static ph_u8 level[256];
#endif

#if defined (__CC65__) && defined (PRG_LANDER)
/* (the start's: ld_begin before the map is made, prg.cfg ENTCODE; ld_chars,
 * ld_nodes after the files are in, LNDLATE: game/main_lander.c) */
#define LND_START_SEGS
#pragma code-name (push, "ENTCODE")
#endif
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
}
#ifdef LND_START_SEGS
#pragma code-name (pop)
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

#ifdef LND_START_SEGS
#pragma code-name (push, "LNDLATE")
#pragma rodata-name (push, "LNDLATERO")
#endif
void
ld_nodes (ph_u8 *set)
{
    const lnd_node *n;
    ph_u8 k, j, ch, scan;
    ph_u8 *m;

    ld_n_ch = 0;
    for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
    {
        ld_node_ch[k] = 0;
        scan = LND_SCAN (n);
        if (scan == BIOLOGICAL_SCAN || lnd.node_gone[k])
            continue;
        m = ld_map + (ph_u16) (n->y >> 1) * LD_COLS + (n->x >> 1);
        ch = *m;
        if (ch < LD_NODE)
        {
            /* a new character: the ground's, then the dot */
            if (ld_n_ch == LD_NODE_N)
                continue;           /* (none left: not drawn) */
            j = ld_n_ch++;
            ld_ground[j] = ch;
            memcpy (set + (ph_u16) (LD_NODE + j) * 8, set + (ph_u16) ch * 8,
                    8);
            ch = (ph_u8) (LD_NODE + j);
            *m = ch;
        }
        ld_ncol[ch - LD_NODE] = scan == MINERAL_SCAN
                ? ld_cat_col[plan_elem_cat[n->type] & 7] : LD_ENERGY_COL;
        dot (set + (ph_u16) ch * 8, (ph_u8) (n->x & 1), (ph_u8) (n->y & 1),
                scan == MINERAL_SCAN ? (n->size > 2 ? 2 : n->size) : 1);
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
