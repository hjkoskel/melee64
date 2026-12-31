/*
 *  ss64.c - interplanetary flight (ss64.h): planets/solarsys.c and
 *  ipdisp.c's flagship, in UQM's order.  Strict C89.
 */

#include <string.h>
#ifdef __CC65__
#include <cc65.h>
#endif

#include "ss64.h"
#include "ipdraw64.h"
#include "grp64.h"
#include "ipgrp64.h"
/* the battles (campcall64.h): SOLARSYS but the trip's */
#if defined (__CC65__) && defined (PRG_SOLARSYS) && !defined (SS_TRIP)
#define SS_CAMP
#include "campcall64.h"
#endif

/* (the C64: in LOWBSS, after bitmap64.c's bm_prio) */
#ifdef __CC65__
#pragma bss-name (push, "LOWBSS")
#endif
ss_state g_ss;
#ifdef __CC65__
#pragma bss-name (pop)
#endif

#define NO_WAIT 0xFFFFu             /* WaitIntersect (COUNT)~0         */
#define THRUST_WAIT 1
#define INNER_ENTRY_DISTANCE (MIN_MOON_RADIUS + ((MAX_MOONS - 1) \
        * MOON_DELTA) + (MOON_DELTA / 4))
#ifndef MAX_MOONS
#define MAX_MOONS 4
#endif

#define autopilot_off() (g_uqm.autopilot_x == NO_AUTOPILOT \
        && g_uqm.autopilot_y == NO_AUTOPILOT)

/* --- coordinates ------------------------------------------------------ */

/* v * DISPLAY_TO_LOC / 2^(s + 3), truncated as C's division: the
 * radius is a power of two and DISPLAY_TO_LOC is 7 * 8, so this is
 * sign * ((|v| * 7) >> s), without a 32-bit multiplication or division
 * (the same for every v: test_ssscale.c) */
#if !defined (__CC65__) || !defined (PH_SINE_ASM)
/* (SOLARSYS: in assembler, game/scale_c64.s; ss64.h) */
ph_i16
ss_scale (ph_i16 v, ph_u8 s)
{
    ph_u16 u = v < 0 ? (ph_u16) (0u - (ph_u16) v) : (ph_u16) v;
    ph_u16 q = u >> 7, r = u & 127, a;

    /* (7 u) >> s in 16 bits (s is 7..10): (7 u) >> 7 is 7 q + (7 r) >> 7
     * for u = 128 q + r, then the rest of the shift (floors nest) */
    a = (ph_u16) (((q << 3) - q) + (((r << 3) - r) >> 7));
    a >>= (ph_u8) (s - 7);
    return v < 0 ? (ph_i16) (0u - a) : (ph_i16) a;
}
#endif

ph_u8
ss_rshift (ph_i16 radius)
{
    switch (radius)
    {
        case MIN_ZOOM_RADIUS:       return 7;
        case MIN_ZOOM_RADIUS << 1:  return 8;
        case MIN_ZOOM_RADIUS << 2:  return 9;
        case MAX_ZOOM_RADIUS:       return 10;
    }
    return 0;
}

void
ss_to_display (ph_i16 lx, ph_i16 ly, ph_i16 radius, ph_i16 *dx, ph_i16 *dy)
{
    ph_u8 s = ss_rshift (radius);

    if (!s)
    {
        *dx = (ph_i16) (SS_CX + (ph_i32) lx * DISPLAY_TO_LOC / radius);
        *dy = (ph_i16) (SS_CY + (ph_i32) ly * DISPLAY_TO_LOC / radius);
        return;
    }
    *dx = (ph_i16) (SS_CX + ss_scale (lx, s));
    *dy = (ph_i16) (SS_CY + ss_scale (ly, s));
}

void
ss_to_location (ph_i16 dx, ph_i16 dy, ph_i16 radius, ph_i16 *lx, ph_i16 *ly)
{
    *lx = (ph_i16) (((ph_i32) dx - SS_CX) * radius / DISPLAY_TO_LOC);
    *ly = (ph_i16) (((ph_i32) dy - SS_CY) * radius / DISPLAY_TO_LOC);
}

/* the planet of a world (a moon's: its planet), as UQM's planetIndex:
 * pOrbitalDesc is the moon while in its orbit */
#define planet_no(world) planetIndex (world)

/* GetOrbitRect */
static void
orbit_rect (ph_i16 dx, ph_i16 dy, ph_i16 radius, ph_i16 xnumer,
        ph_i16 ynumer, ph_i16 denom, ph_i16 *x, ph_i16 *y, ph_i16 *w,
        ph_i16 *h)
{
    *x = (ph_i16) (SS_CX + (ph_i32) -dx * xnumer / denom);
    *y = (ph_i16) (SS_CY + (ph_i32) -dy * ynumer / denom);
    *w = (ph_i16) ((ph_i32) radius * (xnumer << 1) / denom);
    *h = (ph_i16) (*w >> 1);
}

/* GetPlanetOrbitRect */
static void
planet_orbit_rect (const sys_desc *planet, ph_i16 size_numer,
        ph_i16 dy_numer, ph_i16 denom, ph_i16 *x, ph_i16 *y, ph_i16 *w,
        ph_i16 *h)
{
    ph_i16 dx, dy;

    dx = planet->radius;
    dy = planet->radius;
    if (size_numer > DISPLAY_FACTOR)
    {
        dx = (ph_i16) (dx + planet->x);
        dy = (ph_i16) ((dy + planet->y) << 1);
    }
    orbit_rect (dx, dy, planet->radius, size_numer, dy_numer, denom,
            x, y, w, h);
}

void
ss_orbit_rect (const sys_desc *world, ph_i16 *x, ph_i16 *y, ph_i16 *w,
        ph_i16 *h)
{
    if (worldIsMoon (world))
        planet_orbit_rect (world, 2, 1, 2, x, y, w, h);
    else if (g_ss.inner)
        planet_orbit_rect (world, DISPLAY_FACTOR * 4, DISPLAY_FACTOR,
                world->radius, x, y, w, h);
    else
        planet_orbit_rect (world, DISPLAY_FACTOR, DISPLAY_FACTOR / 4,
                g_ss.radius, x, y, w, h);
}

static ph_u8
within (ph_i16 rx, ph_i16 ry, ph_i16 rw, ph_i16 rh, ph_i16 px, ph_i16 py)
{
    return px >= rx && py >= ry && px < rx + rw && py < ry + rh;
}

/* --- the images ------------------------------------------------------- */

/* planetOuterLocation's results (each a 32-bit product and quotient),
 * kept until a planet's display point or the zoom changes: bit i for
 * planet i, at radius ploc_r */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "SSBSS")    /* ($CB00, prg.cfg) */
#endif
static ph_i16 ploc_x[MAX_PLANETS], ploc_y[MAX_PLANETS], ploc_r;
static ph_u16 ploc_ok;
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif

/* ValidateOrbit */
static void
validate_orbit (sys_desc *world, ss_image *img, ph_i16 size_numer,
        ph_i16 dy_numer, ph_i16 denom)
{
    ph_u8 index;

    if (size_numer <= DISPLAY_FACTOR)
    {
        ph_i16 x, y, w, h;

        planet_orbit_rect (world, size_numer, dy_numer, denom,
                &x, &y, &w, &h);
        x = (ph_i16) (x + (w >> 1));
        y = (ph_i16) (y + (h >> 1));
        x = (ph_i16) (x + (ph_i32) world->x * size_numer / denom);
        y = (ph_i16) (y + (ph_i32) world->y * (size_numer / 2) / denom);
        img->x = x;
        img->y = y;
        ploc_ok = 0;                /* (planetOuterLocation's) */
    }

    index = (ph_u8) (world->data_index & ~WORLD_TYPE_SPECIAL);
    if (index < NUMBER_OF_PLANET_TYPES)
    {
        ph_u8 size, angle;

        size = PLANSIZE (PLAN_TYPE (index));
        if (size_numer > DISPLAY_FACTOR)
            size += 3;
        else if (worldIsMoon (world))
            size += 2;
        else if (denom <= (MAX_ZOOM_RADIUS >> 2))
        {
            ++size;
            if (denom == MIN_ZOOM_RADIUS)
                ++size;
        }
        if (worldIsPlanet (world))
            angle = ARCTAN (world->x, world->y);
        else
            angle = ARCTAN (world->prev->x, world->prev->y);
        img->frame = ip_planet_frame[(size << 4)
                + NORMALIZE_FACING (ANGLE_TO_FACING (angle))];
    }
    else if (world->data_index == HIERARCHY_STARBASE)
        img->frame = IPF_JUNK + 16;
    else if (world->data_index == SA_MATRA)
        img->frame = IPF_JUNK + 19;
}

/* ValidateOrbits */
static void
validate_orbits (void)
{
    ph_u8 i;

    for (i = 0; i < g_sys.sun.NumPlanets; ++i)
        validate_orbit (&g_sys.planet[i], &g_ss.planet[i], DISPLAY_FACTOR,
                DISPLAY_FACTOR / 4, g_ss.radius);
}

/* ValidateInnerOrbits */
static void
validate_inner_orbits (void)
{
    sys_desc *planet = g_ss.orbital;
    ph_u8 i;

    validate_orbit (planet, &g_ss.planet[planet_no (planet)],
            DISPLAY_FACTOR * 4, DISPLAY_FACTOR, planet->radius);
    for (i = 0; i < planet->NumPlanets; ++i)
        validate_orbit (&g_sys.moon[i], &g_ss.moon[i], 2, 1, 2);
}

/* CalcSunSize */
static void
calc_sun_size (void)
{
    ph_u8 index = 0;

    if (g_ss.radius <= (MAX_ZOOM_RADIUS >> 1))
    {
        ++index;
        if (g_ss.radius <= (MAX_ZOOM_RADIUS >> 2))
            ++index;
    }
    g_ss.sun.x = SS_CX;
    g_ss.sun.y = SS_CY;
    /* SetRelFrameIndex (SunFrame, index): the star's size's frame on */
    g_ss.sun.frame = (ph_u8) (IPF_SUN + g_sys.sun.data_index
            + index);
}

/* --- collisions ------------------------------------------------------- */

#ifdef SS_INT_CHECK
/* (the check: frame f's pixel, as UQM's masks are read) */
static ph_u8
mask_bit (ph_u8 f, ph_u8 x, ph_u8 y)
{
    return (ph_u8) (ip_mask_byte ((ph_u16) (ip_frame_off[f]
            + (ph_u16) y * ((ip_frame_w[f] + 7) >> 3) + (x >> 3)))
            & (0x80 >> (x & 7)));
}
#endif

/* a mask row's 16 pixels from pixel rb_a on, the first in bit 15 (the
 * row: rb_b bytes at rb_r; those past it 0) */
static const ph_u8 *rb_r;
static ph_u8 rb_a, rb_b;

static ph_u16
row_bits (void)
{
    static ph_u8 i, s;
    static ph_u16 v;

    i = (ph_u8) (rb_a >> 3);
    s = (ph_u8) (rb_a & 7);
    v = (ph_u16) (rb_r[i] << 8);
    if ((ph_u8) (i + 1) < rb_b)
        v |= rb_r[i + 1];
    if (s)
    {
        v = (ph_u16) (v << s);
        if ((ph_u8) (i + 2) < rb_b)
            v |= (ph_u16) (rb_r[i + 2] >> (8 - s));
    }
    return v;
}

/* ss_intersect's frames and their hot spots' places (its arguments), then
 * the frames' top left corners and the boxes' overlap: l <= x < r, t <= y
 * < b (ss_box's) */
#ifdef __CC65__
/* (game/ssr_c64.s: in TOPBSS, no room in BSS; each set before it is
 * used, TOPBSS is not zeroed) */
extern ph_u8 si_f0, si_f1;
extern ph_i16 si_x0, si_y0, si_x1, si_y1, si_l, si_t, si_r, si_b;
ph_u8 ss_box (void);
#else
static ph_u8 si_f0, si_f1;
static ph_i16 si_x0, si_y0, si_x1, si_y1, si_l, si_t, si_r, si_b;

/* hot spots too far apart for any two frames to overlap (the widest is
 * 53 pixels, the ship's 15) */
#define FAR 80

/* the frames' boxes: 0 if they do not overlap (too far first); else the
 * corners in si_x0 .. si_y1 and the overlap in si_l .. si_b */
static ph_u8
ss_box (void)
{
    ph_i16 e;

    e = (ph_i16) (si_x0 - si_x1);
    if ((ph_u16) (e + FAR) > 2 * FAR)
        return 0;
    e = (ph_i16) (si_y0 - si_y1);
    if ((ph_u16) (e + FAR) > 2 * FAR)
        return 0;
    si_x0 = (ph_i16) (si_x0 - ip_frame_hx[si_f0]);
    si_y0 = (ph_i16) (si_y0 - ip_frame_hy[si_f0]);
    si_x1 = (ph_i16) (si_x1 - ip_frame_hx[si_f1]);
    si_y1 = (ph_i16) (si_y1 - ip_frame_hy[si_f1]);
    si_l = si_x0 > si_x1 ? si_x0 : si_x1;
    si_r = (ph_i16) (si_x0 + ip_frame_w[si_f0]);
    e = (ph_i16) (si_x1 + ip_frame_w[si_f1]);
    if (e < si_r)
        si_r = e;
    if (si_l >= si_r)
        return 0;
    si_t = si_y0 > si_y1 ? si_y0 : si_y1;
    si_b = (ph_i16) (si_y0 + ip_frame_h[si_f0]);
    e = (ph_i16) (si_y1 + ip_frame_h[si_f1]);
    if (e < si_b)
        si_b = e;
    return si_t < si_b;
}
#endif

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "TOPBSS")
#endif
#ifdef __CC65__
#pragma static-locals (push, on)    /* (often; not recursive) */
#endif
/* frame si_f0 at si_x0, si_y0 and si_f1 at si_x1, si_y1 overlap: their
 * masks touch (DrawablesIntersect, still images).  A row of the boxes'
 * overlap at a time: its pixels of each mask as 16 bits (row_bits; the
 * overlap is at most si_f0's width, a ship's: 15), ANDed (UQM's pixel
 * by pixel: make ssintcheck) */
static ph_u8
ss_intersect (void)
{
    ph_u16 o0, o1, wm, v;
    ph_u8 a0, a1, b0, b1, n;

    if (!ss_box ())
        return 0;
    b0 = (ph_u8) ((ip_frame_w[si_f0] + 7) >> 3);
    b1 = (ph_u8) ((ip_frame_w[si_f1] + 7) >> 3);
    o0 = (ph_u16) (ip_frame_off[si_f0] + (ph_u8) (si_t - si_y0) * b0);
    o1 = (ph_u16) (ip_frame_off[si_f1] + (ph_u8) (si_t - si_y1) * b1);
    a0 = (ph_u8) (si_l - si_x0);
    a1 = (ph_u8) (si_l - si_x1);
    wm = (ph_u16) (0xFFFF << (16 - (ph_u8) (si_r - si_l)));
    for (n = (ph_u8) (si_b - si_t); n; --n, o0 += b0, o1 += b1)
    {
        rb_r = ip_mask_row (o0);
        rb_a = a0;
        rb_b = b0;
        v = (ph_u16) (row_bits () & wm);
        if (v)
        {
            rb_r = ip_mask_row (o1);    /* (its buffer: v kept) */
            rb_a = a1;
            rb_b = b1;
            if (row_bits () & v)
                return 1;
        }
    }
    return 0;
}

#ifdef SS_INT_CHECK
/* (make ssintcheck) ss_intersect against UQM's pixels for each ship
 * frame, each frame and each place where their boxes overlap, and each
 * row's windows against its pixels; the differences (0) */
static ph_u8
pixels (void)
{
    ph_i16 x, y;

    for (y = si_t; y < si_b; ++y)
        for (x = si_l; x < si_r; ++x)
            if (mask_bit (si_f0, (ph_u8) (x - si_x0), (ph_u8) (y - si_y0))
                    && mask_bit (si_f1, (ph_u8) (x - si_x1),
                    (ph_u8) (y - si_y1)))
                return 1;
    return 0;
}

long
ss_int_check (long *cases, long *touch)
{
    int f0, f1, dx, dy, k, x;
    long bad = 0;
    ph_u8 f, a, b, n, y, w, got;
    ph_i16 x0, y0;
    ph_u16 v, p;

    *cases = *touch = 0;
    for (f0 = IPF_SHIP; f0 < IPF_SHIP + 16; ++f0)
        for (f1 = 0; f1 < IPF_COUNT; ++f1)
            for (dy = -70; dy <= 70; ++dy)
                for (dx = -70; dx <= 70; ++dx)
                {
                    si_f0 = (ph_u8) f0;
                    si_f1 = (ph_u8) f1;
                    si_x0 = si_y0 = 100;
                    si_x1 = (ph_i16) (100 + dx);
                    si_y1 = (ph_i16) (100 + dy);
                    got = ss_intersect ();
                    si_x0 = si_y0 = 100;
                    si_x1 = (ph_i16) (100 + dx);
                    si_y1 = (ph_i16) (100 + dy);
                    if (!ss_box ())
                    {
                        bad += got;
                        continue;
                    }
                    ++*cases;
                    *touch += pixels ();
                    bad += got != pixels ();
                    w = (ph_u8) (si_r - si_l);
                    for (k = 0; k < 2; ++k)
                    {
                        f = k ? si_f1 : si_f0;
                        x0 = k ? si_x1 : si_x0;
                        y0 = k ? si_y1 : si_y0;
                        rb_b = b = (ph_u8) ((ip_frame_w[f] + 7) >> 3);
                        rb_a = a = (ph_u8) (si_l - x0);
                        for (n = 0; n < (ph_u8) (si_b - si_t); ++n)
                        {
                            y = (ph_u8) (si_t - y0 + n);
                            rb_r = ip_mask_row ((ph_u16) (ip_frame_off[f]
                                    + y * b));
                            v = (ph_u16) (row_bits ()
                                    & (ph_u16) (0xFFFF << (16 - w)));
                            for (p = 0, x = 0; x < w; ++x)
                                if (mask_bit (f, (ph_u8) (a + x), y))
                                    p |= (ph_u16) (0x8000 >> x);
                            bad += p != v;
                        }
                    }
                }
    return bad;
}
#endif

/* the flagship's frame at its place and si_f1 at si_x1, si_y1 */
static ph_u8
ship_intersect (void)
{
    si_f0 = (ph_u8) (IPF_SHIP + g_ss.facing);
    si_x0 = g_uqm.ship_x;
    si_y0 = g_uqm.ship_y;
    return ss_intersect ();
}
#ifdef __CC65__
#pragma static-locals (pop)
#endif

/* getCollisionFrame */
#define collision_frame(frame, wait_planet) ((ph_u8) (g_ss.wait != NO_WAIT \
        && g_ss.wait != (wait_planet) ? IPF_POINT : (frame)))

/* CheckIntersect (the worlds in order: the planets, or the inner
 * view's planet then its moons; w the WaitIntersect of each) */
#ifdef __CC65__
#pragma static-locals (push, on)
#endif
static sys_desc *
check_intersect (ph_u8 just_checking)
{
    sys_desc *cur;
    ss_image *img;
    ph_u16 new_wait, w, step;
    ph_u8 i, n, p;

    new_wait = 0;

    /* the centre: the planet in the inner view (not the sun) */
    if (g_ss.inner)
    {
        cur = g_ss.orbital;
        p = planet_no (cur);
        w = MAKE_WORD (p + 1, 1);
        si_f1 = collision_frame (g_ss.planet[p].frame, w);
        si_x1 = SS_CX;
        si_y1 = SS_CY;
        if (ship_intersect ())
        {
            new_wait = w;
            if (g_ss.wait != NO_WAIT && g_ss.wait != new_wait)
            {
                g_ss.wait = new_wait;
                return cur;
            }
        }
        n = cur->NumPlanets;
        cur = g_sys.moon;
        img = g_ss.moon;
        w = MAKE_WORD (p + 1, 2);   /* the moons' */
        step = MAKE_WORD (0, 1);
    }
    else
    {
        n = g_sys.sun.NumPlanets;
        cur = g_sys.planet;
        img = g_ss.planet;
        w = MAKE_WORD (1, 0);
        step = 1;
    }

    for (i = 0; i < n; ++i, ++cur, ++img, w += step)
    {
        si_f1 = collision_frame (img->frame, w);
        si_x1 = img->x;
        si_y1 = img->y;
        if (ship_intersect ())
        {
            new_wait = w;
            if (g_ss.wait == NO_WAIT)
                break;
            else if (g_ss.wait == new_wait)
                continue;
            if (g_ss.inner)
                g_ss.wait = new_wait;
            else if (!just_checking)
                g_ss.wait = 0;
            return cur;
        }
    }

    if (g_ss.wait != NO_WAIT || new_wait == 0)
        g_ss.wait = new_wait;
    return 0;
}
#ifdef __CC65__
#pragma static-locals (pop)
#endif
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif

/* --- the system ------------------------------------------------------- */

/* FindRadius */
static ph_i16
find_radius (ph_i16 lx, ph_i16 ly, ph_i16 from)
{
    ph_i16 next, dx, dy;

    do
    {
        from >>= 1;
        if (from > MIN_ZOOM_RADIUS)
            next = (ph_i16) (from >> 1);
        else
            next = 0;
        orbit_rect (next, next, next, DISPLAY_FACTOR, DISPLAY_FACTOR >> 2,
                from, &g_ss.sr_x, &g_ss.sr_y, &g_ss.sr_w, &g_ss.sr_h);
        ss_to_display (lx, ly, from, &dx, &dy);
    }
    while (within (g_ss.sr_x, g_ss.sr_y, g_ss.sr_w, g_ss.sr_h, dx, dy));
    return from;
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif

/* CheckZoomLevel */
static void
check_zoom_level (void)
{
    if (g_ss.inner)
        g_ss.radius = find_radius (g_ss.sun_x, g_ss.sun_y,
                (ph_i16) (MAX_ZOOM_RADIUS << 1));
    else
    {
        g_ss.radius = find_radius (g_uqm.ip_x, g_uqm.ip_y,
                (ph_i16) (MAX_ZOOM_RADIUS << 1));
        ss_to_display (g_uqm.ip_x, g_uqm.ip_y, g_ss.radius,
                &g_uqm.ship_x, &g_uqm.ship_y);
    }
}

/* sortPlanetPositions: on the locations (image.origin is the location
 * when it runs; the sun's is 0, 0) */
static void
sort_planets (void)
{
    ph_s8 sort[MAX_PLANETS + 1];
    ph_u8 i, j, n = g_sys.sun.NumPlanets;

    for (i = 0; i <= n; ++i)
        sort[i] = (ph_s8) (i - 1);
    for (i = 0; i <= n; ++i)
        for (j = n; j > i; --j)
        {
            ph_i16 yi = sort[i] < 0 ? 0 : g_sys.planet[sort[i]].y;
            ph_i16 yj = sort[j] < 0 ? 0 : g_sys.planet[sort[j]].y;
            if (yi > yj)
            {
                ph_s8 t = sort[i];
                sort[i] = sort[j];
                sort[j] = t;
            }
        }
    for (i = 0; i <= n; ++i)
        g_ss.order[i] = (ph_u8) (sort[i] + 1);
}

/* LoadSolarSys (but the load of a game into orbit) */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "LOWBSS")   /* (no room in BSS) */
#endif
static void
load_solar_sys (void)
{
    static sys_info si;
    ph_u32 seed;
    ph_u8 i, n;
    ph_i16 index;

    sys_load ((ph_u16) (g_uqm.cur_star - 1));
    g_ss.sun_x = g_ss.sun_y = 0;

    /* the orbits' colours: the outer analysis (LoadSolarSys runs it
     * before it restores the seed) */
    seed = g_uqm.seed;
    for (i = 0; i < g_sys.sun.NumPlanets; ++i)
    {
        DoPlanetaryAnalysis (&si, &g_sys.planet[i]);
        index = (ph_i16) ((si.SurfaceTemperature + 250) / 100);
        if (index < 0 || index >= 5)
            index = 4;              /* (COUNT: a negative one wraps) */
        g_ss.temp[i] = (ph_u8) index;
    }
    g_uqm.seed = seed;
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif

    sort_planets ();

    if (!g_uqm.ip_planet)
    {
        g_ss.inner = 0;
        g_ss.orbital = 0;
    }
    else
    {
        g_ss.sun_x = g_uqm.ip_x;
        g_ss.sun_y = g_uqm.ip_y;
        ss_to_location (g_uqm.ship_x, g_uqm.ship_y, MAX_ZOOM_RADIUS,
                &g_uqm.ip_x, &g_uqm.ip_y);
        g_ss.orbital = &g_sys.planet[g_uqm.ip_planet - 1];
        sys_moons (g_ss.orbital);
        g_ss.inner = 1;
        SET_GAME_STATE (PLANETARY_LANDING, 0);
    }

    /* initSolarSysSISCharacteristics */
    for (i = 0, n = 0; i < NUM_DRIVE_SLOTS; ++i)
        if (g_uqm.drive_slots[i] == FUSION_THRUSTER)
            ++n;
    g_ss.max_speed = (ph_u8) ((n + 5) * IP_SHIP_THRUST_INCREMENT);
    g_ss.turn_wait = IP_SHIP_TURN_WAIT;
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        if (g_uqm.jet_slots[i] == TURNING_JETS)
            g_ss.turn_wait -= IP_SHIP_TURN_DECREMENT;

    i = g_uqm.ship_facing;
    if (i == 0)
        ++i;
    g_ss.facing = (ph_u8) (i - 1);
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

/* the flagship appears (ResetSolarSys: spawn_flag_ship, CheckIntersect;
 * also after an encounter) */
static void
reset_solar_sys (void)
{
    /* DoMissions: the flagship's element, the groups' */
    g_ss.sys_loc = ss_flagship_loc ();
    g_ss.nonsolid = GET_GAME_STATE (ESCAPE_COUNTER) != 0;
    ipg_spawn ();
    check_intersect (1);
    /* the view's first RedrawQueue: the groups move (the flagship's
     * element is APPEARING: no preprocess) */
    ipg_pass ();
}

#ifndef SS_TRIP
ph_u8
ss_meet (void)
{
    /* UninitSolarSys: GetGroupInfo (BattleGroupRef, EncounterGroup) */
    if (!g_sys.enc_group
            || !grp_get (g_uqm.grp_ref, g_sys.enc_group))
        return 0;
    ss_keep ();
    return 1;
}
#endif

/* back in the flight after an encounter with no ships (UQM's
 * reinitNpcs gives the queue back as it was) */
void
ss_encounter_end (void)
{
    g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
    reset_solar_sys ();
}

/* group g's point (IPF_POINT) on the flagship's mask */
ph_u8
ss_ship_hit (ph_u8 g)
{
    si_f1 = IPF_POINT;
    si_x1 = IPG_X (g);
    si_y1 = IPG_Y (g);
    return ship_intersect ();
}

ph_u8
ss_flagship_loc (void)
{
    return g_ss.inner ? (ph_u8) (planet_no (g_ss.orbital) + 1) : 0;
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif

void
ss_enter (void)
{
    ph_u8 reentry = g_uqm.ship_facing != 0;

    memset (&g_ss, 0, sizeof g_ss);
    ploc_ok = 0;
    ipg_tables ();
    /* starcon.c's main loop: START_INTERPLANETARY (the same bit as
     * END_INTERPLANETARY) and the rest go */
    g_uqm.activity = MAKE_WORD (IN_INTERPLANETARY, 0);
    SetGameClockRate (INTERPLANETARY_CLOCK_RATE);
    if (!reentry)
    {
        g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
        g_uqm.ship_x = SS_W >> 1;
        g_uqm.ship_y = SS_H - 2;
        ss_to_location (g_uqm.ship_x, g_uqm.ship_y, MAX_ZOOM_RADIUS,
                &g_uqm.ip_x, &g_uqm.ip_y);
    }
    load_solar_sys ();
    check_zoom_level ();
    validate_orbits ();
    calc_sun_size ();
    if (g_ss.inner)
        validate_inner_orbits ();
    /* the IP groups: reinitNpcs on a reentry (after an encounter, a
     * game loaded), initNpcs on a system's entry; after the ORBIT
     * program the flight goes on with them (UQM's queue stays) */
    if (!reentry)
        grp_init_npcs ();
    else if (g_uqm.grp_list == GRP_LIST_PARKED)
        grp_unpark ();
    else
    {
#ifdef SS_CAMP
        camp_to_npcs ();            /* after a battle: the ships left */
#endif
        grp_reinit_npcs ();
    }
    reset_solar_sys ();
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

void
planetOuterLocation (ph_u8 i, ph_i16 *x, ph_i16 *y)
{
    ph_u16 b = (ph_u16) 1 << i;

    if (ploc_r != g_ss.radius)
    {
        ploc_r = g_ss.radius;
        ploc_ok = 0;
    }
    if (!(ploc_ok & b))
    {
        ss_to_location (g_ss.planet[i].x, g_ss.planet[i].y, g_ss.radius,
                &ploc_x[i], &ploc_y[i]);
        ploc_ok |= b;
    }
    *x = ploc_x[i];
    *y = ploc_y[i];
}

void
grp_ship_moved (void)
{
    ss_to_display (g_uqm.ip_x, g_uqm.ip_y, g_ss.radius,
            &g_uqm.ship_x, &g_uqm.ship_y);
}

void
ss_save (void)
{
    grp_park ();
    ss_keep ();
}

void
ss_keep (void)
{
    g_uqm.ship_facing = (ph_u8) (g_ss.facing + 1);
    g_uqm.in_orbit = 0;
    if (!g_ss.inner)
        g_uqm.ip_planet = 0;
    else
    {
        g_uqm.ip_planet = (ph_u8) (planet_no (g_ss.orbital) + 1);
        g_uqm.ip_x = g_ss.sun_x;
        g_uqm.ip_y = g_ss.sun_y;
    }
}

/* enterInnerSystem */
static void
enter_inner_system (sys_desc *planet)
{
    ph_u8 angle;
    ph_u8 i = planet_no (planet);

    angle = (ph_u8) (FACING_TO_ANGLE (g_ss.facing) + HALF_CIRCLE);
    g_uqm.ship_x = (ph_i16) (SS_CX + COSINE (angle, INNER_ENTRY_DISTANCE));
    g_uqm.ship_y = (ph_i16) (SS_CY + SINE (angle, INNER_ENTRY_DISTANCE));
    if (g_uqm.ship_y < 0)
        g_uqm.ship_y = 1;
    else if (g_uqm.ship_y >= SS_H)
        g_uqm.ship_y = (SS_H - 1) - 1;
    ss_to_location (g_uqm.ship_x, g_uqm.ship_y, MAX_ZOOM_RADIUS,
            &g_uqm.ip_x, &g_uqm.ip_y);
    ss_to_location (g_ss.planet[i].x, g_ss.planet[i].y, g_ss.radius,
            &g_ss.sun_x, &g_ss.sun_y);
    ph_velocity_zero (&g_uqm.velocity);
    sys_moons (planet);
    g_ss.inner = 1;
    g_ss.orbital = planet;
}

/* leaveInnerSystem */
static void
leave_inner_system (sys_desc *planet)
{
    ph_u16 outer_wait;

    g_ss.inner = 0;
    g_ss.orbital = 0;
    outer_wait = MAKE_WORD (planet_no (planet) + 1, 0);
    g_uqm.ip_x = g_ss.sun_x;
    g_uqm.ip_y = g_ss.sun_y;
    ss_to_display (g_uqm.ip_x, g_uqm.ip_y, g_ss.radius,
            &g_uqm.ship_x, &g_uqm.ship_y);
    ph_velocity_zero (&g_uqm.velocity);
    g_ss.wait = outer_wait;
    check_intersect (1);
    if (g_ss.wait != outer_wait)
        g_ss.wait = NO_WAIT;
}

/* enterOrbital */
static void
enter_orbital (sys_desc *world)
{
    ph_velocity_zero (&g_uqm.velocity);
    g_ss.orbital = world;
    g_ss.in_orbit = 1;
}

/* CheckShipLocation: 1 when the view changes */
static ph_u8
check_ship_location (ph_i16 *new_radius)
{
    ph_i16 radius = g_ss.radius;

    *new_radius = radius;
    if (g_uqm.ship_x < 0 || g_uqm.ship_x >= SS_W
            || g_uqm.ship_y < 0 || g_uqm.ship_y >= SS_H)
    {
        if (!g_ss.inner)
        {
            if (radius == MAX_ZOOM_RADIUS)
            {
                g_uqm.activity |= END_INTERPLANETARY;
                return 0;
            }
            *new_radius = find_radius (g_uqm.ip_x, g_uqm.ip_y,
                    (ph_i16) (MAX_ZOOM_RADIUS << 1));
        }
        else
            leave_inner_system (g_ss.orbital);
        return 1;
    }

    if (!g_ss.inner && within (g_ss.sr_x, g_ss.sr_y, g_ss.sr_w, g_ss.sr_h,
            g_uqm.ship_x, g_uqm.ship_y))
    {
        *new_radius = find_radius (g_uqm.ip_x, g_uqm.ip_y, radius);
        return 1;
    }

    if (autopilot_off ())
    {
        sys_desc *world = check_intersect (0);
        if (world)
        {
            if (g_ss.inner)
            {
                enter_orbital (world);
                return 0;
            }
            enter_inner_system (world);
            return 1;
        }
    }
    return 0;
}

/* --- the flagship ----------------------------------------------------- */

/* v * v (a byte product below 256: cc65's 32-bit one is slow) */
static ph_u32
sq32 (ph_i16 v)
{
    ph_u16 a = (ph_u16) (v < 0 ? -v : v);

    if (a < 256)
        return (ph_u16) ((ph_u16) (ph_u8) a * (ph_u8) a);
#ifdef __CC65__
    return umul16x16r32 (a, a);     /* (not the 32-bit product's) */
#else
    return (ph_u32) a * a;
#endif
}

/* inertial_thrust's values for one angle and top speed (they change
 * only when the ship turns): the top speed's square and components, the
 * thrust's and half the thrust's components */
static ph_u8 th_ok, th_angle;
static ph_i16 th_max, th_mx, th_my, th_tx, th_ty, th_hx, th_hy;
static ph_u32 th_sq;

/* flagship_inertial_thrust */
static void
inertial_thrust (ph_u8 cur_angle)
{
    ph_velocity *v = &g_uqm.velocity;
    ph_i16 max = g_ss.max_speed;
    ph_i16 cdx, cdy, dx, dy;
    ph_u8 travel;
    ph_u32 desired;

    if (!th_ok || th_angle != cur_angle || th_max != max)
    {
        th_ok = 1;
        th_angle = cur_angle;
        th_max = max;
        th_sq = (ph_u32) ((ph_u16) max * (ph_u16) max);
        th_mx = COSINE (cur_angle, max);
        th_my = SINE (cur_angle, max);
        th_tx = COSINE (cur_angle, IP_SHIP_THRUST_INCREMENT);
        th_ty = SINE (cur_angle, IP_SHIP_THRUST_INCREMENT);
        th_hx = COSINE (cur_angle, IP_SHIP_THRUST_INCREMENT >> 1);
        th_hy = SINE (cur_angle, IP_SHIP_THRUST_INCREMENT >> 1);
    }
    ph_velocity_get_current (v, &cdx, &cdy);
    travel = ph_velocity_travel_angle (v);
    if (travel == cur_angle && cdx == th_mx && cdy == th_my)
        return;                     /* SHIP_AT_MAX_SPEED */

    dx = (ph_i16) (cdx + th_tx);
    dy = (ph_i16) (cdy + th_ty);
    desired = sq32 (dx) + sq32 (dy);
    if (desired <= th_sq)
        ph_velocity_set_components (v, dx, dy);
    else if (travel == cur_angle)
        ph_velocity_set_components (v, th_mx, th_my);
    else
    {
        ph_velocity t;

        t = *v;                     /* (cc65: no struct initializers) */
        ph_velocity_delta (&t,
                (ph_i16) (th_hx - COSINE (travel, IP_SHIP_THRUST_INCREMENT)),
                (ph_i16) (th_hy - SINE (travel, IP_SHIP_THRUST_INCREMENT)));
        ph_velocity_get_current (&t, &cdx, &cdy);
        desired = sq32 (cdx) + sq32 (cdy);
        if (desired > th_sq)
            ph_velocity_set_components (v, th_mx, th_my);
        else
            *v = t;
    }
}

/* ProcessShipControls */
static void
ship_controls (ph_u8 input)
{
    ph_s8 dx = 0, dy = 0;

    if (input & SS_THRUST)
        dy = -1;
    if (input & SS_LEFT)
        --dx;
    if (input & SS_RIGHT)
        ++dx;
    if (dx || dy < 0)
        g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
    else if (!autopilot_off ())
        dy = -1;
    else
        dy = 0;

    if (g_ss.turn_counter)
        --g_ss.turn_counter;
    else if (dx)
    {
        g_ss.facing = (ph_u8) NORMALIZE_FACING (g_ss.facing + dx);
        g_ss.turn_counter = g_ss.turn_wait;
    }
    if (g_ss.thrust_counter)
        --g_ss.thrust_counter;
    else if (dy < 0)
    {
        inertial_thrust ((ph_u8) FACING_TO_ANGLE (g_ss.facing));
        g_ss.thrust_counter = THRUST_WAIT;
    }
}

/* flag_ship_preprocess (the display list's part: the groups' later) */
static void
flag_ship_preprocess (void)
{
    ph_i16 vdx, vdy, radius;
    ph_u8 loc, ec;

    ipg_flip ();
    ph_velocity_get_current (&g_uqm.velocity, &vdx, &vdy);
    loc = g_ss.inner ? (ph_u8) (planet_no (g_ss.orbital) + 1) : 0;
    radius = loc ? MAX_ZOOM_RADIUS : g_ss.radius;
    if (radius == MIN_ZOOM_RADIUS)
    {
        vdx >>= 2;
        vdy >>= 2;
    }
    else if (radius < MAX_ZOOM_RADIUS)
    {
        vdx >>= 1;
        vdy >>= 1;
    }
    g_uqm.ip_x = (ph_i16) (g_uqm.ip_x + vdx);
    g_uqm.ip_y = (ph_i16) (g_uqm.ip_y + vdy);
    if ((ec = ss_rshift (radius)) != 0)
    {   /* (ss_to_display's, without its pointers) */
        g_uqm.ship_x = (ph_i16) (SS_CX + ss_scale (g_uqm.ip_x, ec));
        g_uqm.ship_y = (ph_i16) (SS_CY + ss_scale (g_uqm.ip_y, ec));
    }
    else
        ss_to_display (g_uqm.ip_x, g_uqm.ip_y, radius,
                &g_uqm.ship_x, &g_uqm.ship_y);

    if (g_ss.sys_loc == loc)
        g_ss.nonsolid = 0;
    else
    {
        g_ss.nonsolid = 1;
        g_ss.sys_loc = loc;
    }
    if ((ec = GET_GS2 (ESCAPE_COUNTER)) != 0
            && !(g_uqm.activity & START_ENCOUNTER))
    {
        g_ss.nonsolid = 1;
        SET_GAME_STATE (ESCAPE_COUNTER, ec - 1);
    }
}

ph_u8
ss_step (ph_u8 input)
{
    ph_i16 new_radius;
    ph_u8 ev = 0;

    GameClockTick ();
    ship_controls (input);
    if (check_ship_location (&new_radius))
    {
        ev |= SE_VIEW;
        if (g_ss.inner)
            validate_inner_orbits ();
        else
        {
            if (g_ss.radius != new_radius)
            {
                /* ScaleSystem */
                g_ss.radius = new_radius;
                ss_to_display (g_uqm.ip_x, g_uqm.ip_y, g_ss.radius,
                        &g_uqm.ship_x, &g_uqm.ship_y);
            }
            validate_orbits ();
            calc_sun_size ();
        }
    }
    flag_ship_preprocess ();
#if defined (SS_RCHK) && defined (__CC65__)
    rchk_grp_t0 ();
    ipg_pass ();
    rchk_grp_t1 (ipg_n);
#else
    ipg_pass ();
#endif
    if (ipg_collide ())
        ev |= SE_MEET;

    if (g_ss.in_orbit)
    {
        /* EnterPlanetOrbit's start (FreeSolarSys); the world for the
         * ORBIT program in GLOBAL (in_orbit), as a saved game has it */
        ss_save ();
        if (worldIsMoon (g_ss.orbital))
        {
            ph_u8 m = (ph_u8) (g_ss.orbital - g_sys.moon);
            g_uqm.ship_x = g_ss.moon[m].x;
            g_uqm.ship_y = g_ss.moon[m].y;
            g_uqm.in_orbit = (ph_u8) (m + 2);
        }
        else
        {
            g_uqm.ship_x = SS_W >> 1;
            g_uqm.ship_y = SS_H >> 1;
            g_uqm.in_orbit = 1;
        }
        ev |= SE_ORBIT;
    }
    if (g_uqm.activity & END_INTERPLANETARY)
        ev |= SE_LEAVE;
    return ev;
}

/* --- the checks ------------------------------------------------------- */

#if !defined (__CC65__) || defined (SS_RCHK)
static ph_u16 sum;
#endif

#if !defined (__CC65__) || defined (SS_RCHK)
static void
sum8 (ph_u8 v)
{
    sum = (ph_u16) ((sum << 1 | sum >> 15) ^ v);
}
#endif

#if !defined (__CC65__) || defined (SS_RCHK)
static void
sum16 (ph_u16 v)
{
    sum8 ((ph_u8) v);
    sum8 ((ph_u8) (v >> 8));
}
#endif

void
ss_end (void)
{
    g_uqm.activity &= (ph_u16) ~END_INTERPLANETARY;
    grp_uninit_npcs ();
    SET_GAME_STATE (USED_BROADCASTER, 0);
    g_uqm.hyper_entry = HYPER_APPEAR;
}

#if !defined (__CC65__) || defined (SS_RCHK)  /* (the C64: its check) */
ph_u16
ss_checksum (void)
{
    ph_i16 dx, dy;
    ph_u8 i;

    sum = 0x5353;
    sum16 ((ph_u16) g_ss.radius);
    sum16 ((ph_u16) g_ss.sun_x);
    sum16 ((ph_u16) g_ss.sun_y);
    sum8 (g_ss.orbital ? (ph_u8) (g_ss.orbital - g_sys.planet) : 0xFF);
    sum8 (g_ss.inner);
    sum8 (g_ss.in_orbit);
    sum16 (g_ss.wait);
    sum8 (g_ss.turn_counter);
    sum8 (g_ss.thrust_counter);
    sum8 (g_ss.facing);
    sum8 (g_ss.nonsolid);
    sum16 ((ph_u16) g_ss.sr_x);
    sum16 ((ph_u16) g_ss.sr_y);
    sum16 ((ph_u16) g_ss.sr_w);
    for (i = 0; i < g_sys.sun.NumPlanets; ++i)
    {
        sum16 ((ph_u16) g_ss.planet[i].x);
        sum16 ((ph_u16) g_ss.planet[i].y);
        sum8 (g_ss.planet[i].frame);
        sum8 (g_ss.order[i]);
    }
    sum16 ((ph_u16) g_uqm.ip_x);
    sum16 ((ph_u16) g_uqm.ip_y);
    sum16 ((ph_u16) g_uqm.ship_x);
    sum16 ((ph_u16) g_uqm.ship_y);
    ph_velocity_get_current (&g_uqm.velocity, &dx, &dy);
    sum16 ((ph_u16) dx);
    sum16 ((ph_u16) dy);
    sum16 (g_uqm.activity);
    sum8 (g_uqm.day_index);

    /* the IP groups, the pool's state */
    sum8 (grp_n);
    for (i = 0; i < grp_n; ++i)
    {
        ph_u8 k;

        sum8 (grp_race[i]);
        for (k = 0; k < GRP_FIELDS; ++k)
            sum8 (grp_b[k][i]);
    }
    sum16 (g_uqm.grp_ref);
    sum16 (g_uqm.grp_def_len);
    sum16 (g_uqm.grp_used);
    sum8 (g_uqm.grp_list);

    /* their elements: the order, the places on the view, the flags */
    sum8 (ipg_n);
    for (i = 0; i < ipg_n; ++i)
    {
        ph_u8 g = ipg_order[i];

        sum8 (g);
        sum8 (ipg_flags[g]);
        sum16 ((ph_u16) IPG_X (g));
        sum16 ((ph_u16) IPG_Y (g));
    }
    return sum;
}
#endif
