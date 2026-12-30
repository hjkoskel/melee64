/*
 *  ssr64.c - the interplanetary view on the C64 (ssr64.h).
 *
 *  DrawSystem: the star background (CreateStarBackGround: 40 dim and
 *  240 bright junk pieces where seedRandomForSolarSys puts them), the
 *  orbits (DrawOval in the planets' temperature colours), the sun and
 *  planets (outer) or the planet and moons (inner) from their masks in
 *  their colours (ipdraw64.c).  A cell has one colour: the stars give
 *  way to the orbits, the orbits to the worlds (bitmap64's priorities).
 *
 *  Strict C89.
 */

#include <string.h>

#include "ssr64.h"
#include "bitmap64.h"
#include "text64.h"
#include "ipgrp64.h"
#include "data/ipicon64.h"

/* SOLARSYS: the variables in SSBSS ($CB00, zeroed as it starts: no
 * room in BSS) */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "SSBSS")
#endif

ph_i16 ssr_spr_x, ssr_spr_y;
ph_u8 ssr_spr_frame, ssr_spr_on;

#define WIN_X1 (SSR_X0 + SS_W)

#ifdef __CC65__
#define VIC ((volatile ph_u8 *) 0xD000)
#define SPR_PTRS ((ph_u8 *) 0xC3F8)
/* the flagship's sprites: $C400, blocks 16..31 ($C800-$CBFF: the
 * special generators' flight parts, sysspec64.c; the check (SS_RCHK)
 * has its record there instead and shows no sprite) */
#define SPR_DATA ((ph_u8 *) 0xC400)
#define SPR_BLOCK 16
#endif

/* the view drawn: what it showed (redrawn when it changes) */
static ph_i16 view_radius;
static ph_u16 view_star;
static ph_u8 view_inner, view_planet, view_valid;

/* the IP groups drawn (by group): race + 1 (0: none), where */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "SSBSS")    /* ($CB00, prg.cfg) */
#endif
static ph_u8 icon_race[MAX_BATTLE_GROUPS];
static ph_u8 icon_n;                /* (none drawn from it on) */
static ph_u8 icon_xl[MAX_BATTLE_GROUPS], icon_xh[MAX_BATTLE_GROUPS];
static ph_u8 icon_yl[MAX_BATTLE_GROUPS], icon_yh[MAX_BATTLE_GROUPS];
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif

#ifdef __CC65__
#pragma static-locals (push, on)    /* (the icons: often, not recursive) */
#endif

/* race ic_race's icon at (ic_x, ic_y) of the SIS window, XORed in
 * (again: gone): its rows at ic_p XORed in at x ic_x, rows SSR_Y (ic_y
 * + r), those that the 7/8 scaling puts on one screen row ORed first.
 * (In groups' clip: the window.  The C64's: game/ssr_c64.s.) */
static ph_u8 ic_race;
ph_wu ic_x, ic_y;
const ph_u8 *ic_p;

#ifdef __CC65__
void ssr_icon_xor (void);
#else
static void
ssr_icon_xor (void)
{
    const ph_u8 *p = ic_p;
    ph_u16 acc = 0;
    ph_i16 sy, ly = 0, y7;
    ph_u8 r;

    /* (unsigned: y may be negative) */
    y7 = (ph_i16) ((ph_u16) ((ph_u16) ic_y.w << 3) - (ph_u16) ic_y.w);
    for (r = 0; r < 8; ++r, p += 2, y7 = (ph_i16) (y7 + 7))
    {
        sy = (ph_i16) (y7 >> 3);
        if (r && sy != ly)
        {
            bm_xor_row (ic_x.w, ly, acc);
            acc = 0;
        }
        acc |= (ph_u16) ((ph_u16) p[0] << 8 | p[1]);
        ly = sy;
    }
    bm_xor_row (ic_x.w, ly, acc);
}
#endif

static void
icon (void)
{
    const ph_u8 *h = ip_icon_hot + (ph_u8) (ic_race << 1);

    ic_p = ip_icon + ((ph_u16) ic_race << 4);
    ic_x.w = (ph_i16) (ic_x.w - h[0] + SSR_X0);
    ic_y.w = (ph_i16) (ic_y.w - h[1]);
    ssr_icon_xor ();
}

/* the groups shown (ipgrp64.h EL_SHOWN) where they are now */
static void
groups (void)
{
    ph_u8 i, r, n = grp_n > icon_n ? grp_n : icon_n;

    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
    for (i = 0; i < n; ++i)
    {
        r = (ph_u8) (i < grp_n && (ipg_flags[i] & EL_SHOWN)
                ? grp_race[i] + 1 : 0);
        if (icon_race[i] == r && (!r || (icon_xl[i] == ipg_xl[i]
                && icon_yl[i] == ipg_yl[i] && icon_xh[i] == ipg_xh[i]
                && icon_yh[i] == ipg_yh[i])))
            continue;
        if (icon_race[i])
        {
            ic_race = (ph_u8) (icon_race[i] - 1);
            PH_WGET (ic_x, icon_xl, icon_xh, i);
            PH_WGET (ic_y, icon_yl, icon_yh, i);
            icon ();
        }
        icon_race[i] = r;
        if (r)
        {
            ic_race = (ph_u8) (r - 1);
            PH_WGET (ic_x, ipg_xl, ipg_xh, i);
            PH_WGET (ic_y, ipg_yl, ipg_yh, i);
            icon_xl[i] = ipg_xl[i];
            icon_xh[i] = ipg_xh[i];
            icon_yl[i] = ipg_yl[i];
            icon_yh[i] = ipg_yh[i];
            icon ();
        }
    }
    icon_n = grp_n;
}

#ifdef __CC65__
#pragma static-locals (pop)
#endif

/* the C64: star_background's pieces in game/ssr_c64.s */
#ifdef __CC65__
void ssr_stars (void);
#else
#define MOD(v, d) ((ph_u16) (v) % (d))
#endif

/* CreateStarBackGround */
static void
star_background (void)
{
    ph_u32 old_seed;

    old_seed = TFB_SeedRandom (MAKE_DWORD (g_sys.star->x, g_sys.star->y));
#ifdef __CC65__
    ssr_stars ();                   /* (the loop below: game/ssr_c64.s) */
#else
    {
        ph_u32 v;
        ph_u8 i, j, n;

        for (i = 0; i < 16; ++i)
        {
            n = i < 8 ? 5 : 30;
            for (j = 0; j < n; ++j)
            {
                v = TFB_Random ();
                /* (a piece's pixels always, the cell's colour when
                 * nothing else has it: PRIO_STAR) */
                ip_stamp ((ph_u8) (IPF_JUNK + i),
                        (ph_i16) MOD (LOWORD (v), SS_W),
                        (ph_i16) MOD ((ph_u16) (v >> 16), SS_H),
                        i < 8 ? C_DGREY : C_GREY, PRIO_STAR);
            }
        }
    }
#endif
    TFB_SeedRandom (old_seed);
}

/* DrawOrbit: the rectangle's oval, in the world's temperature colour */
static void
orbit (const sys_desc *world, ph_u8 fg)
{
    ph_i16 x, y, w, h, rx;

    ss_orbit_rect (world, &x, &y, &w, &h);
    rx = (ph_i16) (w >> 1);
    if (rx <= 0)
        return;
    /* the height is half the width: ry = rx / 2 * 7/8 */
    bm_oval ((ph_i16) (SSR_X0 + x + rx), SSR_Y (y + (h >> 1)), rx, 112,
            fg, PRIO_ORBIT);
}

static void
draw_view (void)
{
    ph_u8 i, k;
    const sys_desc *planet;

    bm_clear (C_GREY, C_BLACK);
    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
    star_background ();

    if (g_ss.inner)
    {
        planet = &g_sys.planet[planetIndex (g_ss.orbital)];
        k = (ph_u8) (planet - g_sys.planet);
        orbit (planet, ip_temp_color[g_ss.temp[k]]);
        for (i = 0; i < planet->NumPlanets; ++i)
            orbit (&g_sys.moon[i], ip_temp_color[g_ss.temp[k]]);
        /* DrawInnerPlanets: the planet at the centre (shielded: the
         * shield's frame) */
        i = (ph_u8) (planet->data_index & ~WORLD_TYPE_SPECIAL);
        ip_stamp (i < NUMBER_OF_PLANET_TYPES
                && (planet->data_index & PLANET_SHIELDED)
                ? (ph_u8) (IPF_JUNK + 17) : g_ss.planet[k].frame,
                SS_W >> 1, SS_H >> 1, ip_world_color (planet), PRIO_WORLD);
        for (i = 0; i < planet->NumPlanets; ++i)
            ip_stamp (g_ss.moon[i].frame, g_ss.moon[i].x, g_ss.moon[i].y,
                    ip_world_color (&g_sys.moon[i]), PRIO_WORLD);
    }
    else
    {
        for (i = 0; i < g_sys.sun.NumPlanets; ++i)
            orbit (&g_sys.planet[i], ip_temp_color[g_ss.temp[i]]);
        for (i = 0; i <= g_sys.sun.NumPlanets; ++i)
        {
            k = g_ss.order[i];
            if (!k)
                ip_stamp (g_ss.sun.frame, g_ss.sun.x, g_ss.sun.y,
                        ip_sun_color[STAR_COLOR (g_sys.star->type)],
                        PRIO_WORLD);
            else
                ip_stamp (g_ss.planet[k - 1].frame, g_ss.planet[k - 1].x,
                        g_ss.planet[k - 1].y,
                        ip_world_color (&g_sys.planet[k - 1]), PRIO_WORLD);
        }
    }

    view_radius = g_ss.radius;
    view_star = g_uqm.cur_star;
    view_inner = g_ss.inner;
    view_planet = g_ss.inner ? planetIndex (g_ss.orbital) : 0;
    view_valid = 1;
}

static void
sprite (void)
{
    ssr_spr_x = (ph_i16) (SSR_X0 + g_uqm.ship_x);
    ssr_spr_y = SSR_Y (g_uqm.ship_y);
    ssr_spr_frame = g_ss.facing;
    ssr_spr_on = 1;
#if defined (__CC65__) && !defined (SS_RCHK)
    VIC[0x15] = 1;
    {
        ph_i16 x = (ph_i16) (ssr_spr_x + 24 - IP_SPR_HX);
        VIC[0x00] = (ph_u8) x;
        VIC[0x10] = (ph_u8) (x >> 8 ? 1 : 0);
        VIC[0x01] = (ph_u8) (ssr_spr_y + 50 - IP_SPR_HY);
        SPR_PTRS[0] = (ph_u8) (SPR_BLOCK + ssr_spr_frame);
    }
#endif
}

/* the flagship's 16 sprites (64 bytes each, hires) at d: its frames'
 * masks 0..15, the hot spot at sprite pixel (IP_SPR_HX, IP_SPR_HY)
 * (tools/mkip.py checks that they fit; the C64's check shows none) */
#if !defined (__CC65__) || !defined (SS_RCHK)
void
ssr_ship_sprites (ph_u8 *d)
{
    const ph_u8 *m;
    ph_u16 off;
    ph_u8 f, r, c, w, bpr, sx;
    ph_u8 *row;

    memset (d, 0, 16 * 64);
    for (f = 0; f < 16; ++f, d += 64)
    {
        off = ip_frame_off[f];
        w = ip_frame_w[f];
        bpr = (ph_u8) ((w + 7) >> 3);
        row = d + (IP_SPR_HY - ip_frame_hy[f]) * 3;
        for (r = 0; r < ip_frame_h[f]; ++r, off += bpr, row += 3)
            for (m = ip_mask_row (off), c = 0; c < w; ++c)
                if (m[c >> 3] & (0x80 >> (c & 7)))
                {
                    sx = (ph_u8) (IP_SPR_HX - ip_frame_hx[f] + c);
                    row[sx >> 3] |= (ph_u8) (0x80 >> (sx & 7));
                }
    }
}
#endif

static void
redraw (void)
{
    draw_view ();
    memset (icon_race, 0, sizeof icon_race);    /* (all cleared) */
    icon_n = 0;
    ip_panel (g_ss.inner ? (ph_u8) (planetIndex (g_ss.orbital) + 1) : 0);
}

void
ssr_init (void)
{
    bm_init ();
#if defined (__CC65__) && !defined (SS_RCHK)
    ssr_ship_sprites (SPR_DATA);
    VIC[0x27] = C_WHITE;
    VIC[0x17] = 0;                  /* not stretched */
    VIC[0x1D] = 0;
    VIC[0x1C] = 0;                  /* hires */
    VIC[0x1B] = 0;                  /* in front */
#endif
    redraw ();
    groups ();
    sprite ();
}

void
ssr_invalidate (void)
{
    view_valid = 0;
}

void
ssr_frame (void)
{
    if (!view_valid || view_star != g_uqm.cur_star
            || view_radius != g_ss.radius
            || view_inner != g_ss.inner || (g_ss.inner && view_planet
            != planetIndex (g_ss.orbital)))
        redraw ();                  /* (bm_clear took the panel) */
    groups ();
    sprite ();
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif
