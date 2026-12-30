/*
 *  hyper64.c - hyperspace and QuasiSpace, the simulation (hyper64.h).
 *
 *  A port of UQM's hyper.c, the flagship's parts of sis_ship.c and
 *  ship.c, MoveSIS and the view of process.c, and starcon.c's battle
 *  frame callback (GPL, see ../uqm/COPYING).  The names of UQM's
 *  functions are kept on their ports.
 *
 *  Strict C89.
 */

#ifdef __CC65__
#pragma static-locals (on)
/* the variables in $0200-$06FF (HYPER: hyper.cfg LOWBSS; main_hyper.c
 * zeroes it) */
#pragma bss-name ("LOWBSS")
#endif

#include <string.h>
#ifdef __CC65__
#include <cc65.h>
#else
#include <stdlib.h>
#endif

#include "hyper64.h"

#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"
#include "data/stars64.h"
#define HYPER64_SIM_DATA
#include "data/hyper64.h"

/* the flagship: absolute addresses, not a pointer (cc65: shorter) */
#define SHIP g_hy.ship

hy_state g_hy;

/* --- UQM's tables ------------------------------------------------------- */

/* (the C64: in the RAM under the KERNAL, hyhi.bin's, hyper.cfg) */
#if defined (__CC65__) && defined (PRG_HYPER)
#pragma rodata-name (push, "HIRODATA")
#endif

/* races.h RACE_HYPER_SPEED (LOG_TO_HYPER (s) = s * 16) */
static const ph_u8 race_hyper_speed[NUM_AVAILABLE_RACES] =
{
    40, 27, 24, 40, 40, 35, 48, 40, 50, 30, 21, 30,
    40, 20, 25, 27, 60, 18, 30, 40, 36, 30, 30, 0
};
#define LOG_TO_HYPER(s) ((ph_i16) (s) << 4)

/* races.h RACE_HYPERSPACE_PERCENT */
static const ph_u8 race_hyperspace_percent[NUM_AVAILABLE_RACES] =
{
    20, 0, 0, 20, 40, 0, 20, 40, 60, 40, 40, 60,
    0, 30, 60, 40, 2, 30, 70, 0, 0, 70, 60, 0
};

/* races.h RACE_ENCOUNTER_MAKEUP: MAKE_BYTE (lo, hi) = hi << 4 | lo */
#define MAKE_BYTE(lo, hi) ((ph_u8) (((hi) << 4) | (lo)))
#define LONIBBLE(b) ((ph_u8) ((b) & 0x0F))
#define HINIBBLE(b) ((ph_u8) ((b) >> 4))
static const ph_u8 race_encounter_makeup[NUM_AVAILABLE_RACES] =
{
    MAKE_BYTE (1, 5), 0, 0, MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), 0,
    MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), MAKE_BYTE (1, 5),
    MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), MAKE_BYTE (1, 1), MAKE_BYTE (1, 5),
    MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), MAKE_BYTE (1, 1), MAKE_BYTE (1, 5),
    MAKE_BYTE (1, 5), MAKE_BYTE (1, 5), 0, MAKE_BYTE (1, 5),
    MAKE_BYTE (1, 5), 0
};

/* hyper.h QUASISPACE_PORTALS_HYPERSPACE_ENDPOINTS */
static const ph_i16 portal_end[NUM_QUASI - 1][2] =
{
    { 4091, 7748 }, { 3184, 4906 }, { 9211, 6104 }, { 5673, 1207 },
    { 1910,  926 }, { 8607,  151 }, {   50, 1647 }, { 6117, 4131 },
    { 5658, 9712 }, { 2302, 3988 }, {  112, 9409 }, { 7752, 8906 },
    {  368, 6332 }, { 9735, 3153 }, { 5850, 6213 }
};
#if defined (__CC65__) && defined (PRG_HYPER)
#pragma rodata-name (pop)
#endif

/* sis_ship.c: the SIS's characteristics */
#define SIS_MAX_THRUST 10
#define SIS_THRUST_INCREMENT 4
#define SIS_TURN_WAIT 17
#define SIS_THRUST_WAIT 6
#define MENU_DELAY 10

/* process.c CalcView: ORG_JUMP_X, ORG_JUMP_Y (DISPLAY_ALIGN (8192 / 75),
 * DISPLAY_ALIGN (7680 / 75)) */
#define ORG_JUMP_X 108
#define ORG_JUMP_Y 100
#define DISPLAY_ALIGN(x) ((ph_i16) ((x) & ~3))

/* ship.c inertial_thrust */
#define MAX_ALLOWED_SPEED WORLD_TO_VELOCITY (DISPLAY_TO_WORLD (18))

#define GRID_OFFSET 200
#define SPHERE_RADIUS_INC SPHERE_RADIUS_INCREMENT

/* hy_flags (the frame elements' state kept over the menu) */
#define HF_CUR_WAS    0x01
#define HF_CUR_HIT    0x02
#define HF_PORTAL_WAS 0x04
#define HF_PORTAL_HIT 0x08

/* --- helpers ------------------------------------------------------------ */

static ph_u8 side;              /* ARILOU_SPACE_SIDE this frame */

/* floor (v / 4) */
static ph_i16 fl4 (ph_i32 v)
{
    if (v >= 0)
        return (ph_i16) (v >> 2);
    return (ph_i16) -((-v + 3) >> 2);
}

static ph_i16 iabs16 (ph_i16 v)
{
    return v < 0 ? (ph_i16) -v : v;
}

/* the flagship's universe place: LOGX_TO_UNIVERSE (g_uqm.log_x), the same
 * of y (the C64: hy_c64.s) */
#ifdef __CC65__
ph_i16 hy_ux (void);
ph_i16 hy_uy (void);
#else
#define hy_ux() ((ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x))
#define hy_uy() ((ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y))
#endif

/* fl4 (l - log) as a ph_i16 (the C64: hy_c64.s) */
#ifdef __CC65__
ph_i16 __fastcall__ hy_dlx (ph_i32 lx);
ph_i16 __fastcall__ hy_dly (ph_i32 ly);
#else
#define hy_dlx(lx) fl4 ((lx) - g_uqm.log_x)
#define hy_dly(ly) fl4 ((ly) - g_uqm.log_y)
#endif

#ifndef __CC65__                    /* (the C64: hyrender64.c hr_scrx) */
ph_i16 hy_screen_dx (ph_i32 lx)
{
    return fl4 (lx - g_uqm.log_x);
}

ph_i16 hy_screen_dy (ph_i32 ly)
{
    return fl4 (ly - g_uqm.log_y);
}
#endif

/* --- FindStar (starmap.c) ---------------------------------------------- */

/* the table searched (fs_table sets it), and radar_scan's last place
 * (hy_enter: none); the C64: in the zero page (hyper.cfg), not zeroed */
#ifdef __CC65__
#define HZ                          /* (global: for #pragma zpsym) */
#pragma bss-name (push, "ZEROPAGE")
#else
#define HZ static
#endif
HZ const star64 *fs_base;
HZ ph_i16 fs_n;
HZ ph_i16 scan_x, scan_y;
HZ const star64 *scan_base;
#ifdef __CC65__
#pragma bss-name (pop)
#pragma zpsym ("fs_base")
#pragma zpsym ("fs_n")
#pragma zpsym ("scan_x")
#pragma zpsym ("scan_y")
#pragma zpsym ("scan_base")
#endif

static void fs_table (void)
{
    if (GET_GS1 (ARILOU_SPACE_SIDE) <= 1)
    {
        fs_base = star_table;
        fs_n = NUM_STARS;
    }
    else
    {
        fs_base = quasi_table;
        fs_n = NUM_QUASI;
    }
}

/* the table's y (x) of entry i, its sentinel past the end */
#define FS_SENTINEL 19998
static ph_i16 fs_y (ph_i16 i)
{
    return i < fs_n ? (ph_i16) fs_base[i].y : FS_SENTINEL;
}
static ph_i16 fs_x (ph_i16 i)
{
    return i < fs_n ? (ph_i16) fs_base[i].x : FS_SENTINEL;
}

/* FindStar: the index after last (-1: from the start) of a star within
 * xb, yb of x, y, in the order of y; -1 if none */
static ph_i16 fs_find (ph_i16 last, ph_i16 x, ph_i16 y, ph_i16 xb, ph_i16 yb)
{
    ph_i16 lo, hi, min_y, max_y, min_x, max_x;

    hi = (ph_i16) (fs_n - 1);
    if (last < 0)
        lo = 0;
    else if ((lo = (ph_i16) (last + 1)) > hi)
        return -1;
    else
        hi = lo;

    if (yb <= 0)
        min_y = max_y = y;
    else
    {
        min_y = (ph_i16) (y - yb);
        max_y = (ph_i16) (y + yb);
    }

    while (lo < hi)
    {
        ph_i16 mid = (ph_i16) ((lo + hi) >> 1);
        if (fs_y (mid) >= min_y)
            hi = (ph_i16) (mid - 1);
        else
            lo = (ph_i16) (mid + 1);
    }

    if (yb < 0 || fs_y (lo) <= max_y)
    {
        if (xb <= 0)
            min_x = max_x = x;
        else
        {
            min_x = (ph_i16) (x - xb);
            max_x = (ph_i16) (x + xb);
        }
        do
        {
            if ((yb < 0 || fs_y (lo) >= min_y)
                    && (xb < 0 || (fs_x (lo) >= min_x && fs_x (lo) <= max_x)))
                return lo;
        } while (fs_y (++lo) <= max_y);
    }
    return -1;
}

/* the radar's stars: what FindStar (k, x, y, XOFFS, YOFFS) gives over
 * and over (SeedUniverse), from k = -1, in one pass: its search, then
 * the stars of y in range, those of x in range (the C64: that in
 * hy_c64.s).  The same again when x, y and the table are. */
#ifdef __CC65__
extern const star64 *rs_base;      /* (zero page) */
extern ph_i16 rs_n, rs_lo, rs_min_y, rs_max_y, rs_min_x, rs_max_x;
extern ph_u16 *rs_out;
#pragma zpsym ("rs_base")
#pragma zpsym ("rs_n")
#pragma zpsym ("rs_lo")
#pragma zpsym ("rs_min_y")
#pragma zpsym ("rs_max_y")
#pragma zpsym ("rs_min_x")
#pragma zpsym ("rs_max_x")
#pragma zpsym ("rs_out")
ph_u8 rs_scan (void);
#endif

/* The list holds the stars of a window wider by SCAN_M on each side, so
 * it holds FindStar's until x or y moves further from where it was made
 * (then it is made again).  Anywhere on the map such a window has at most
 * 20 stars of the HY_MAX_RADAR (checked over star_table once; the host
 * aborts if one would be left out).  SeedUniverse takes those on the
 * screen alone, and the radar draws none of the rest (all off it). */
#define SCAN_M 64

/* the radar list's stars that may come on the screen before it is made
 * again: within the screen's window wider by SCAN_M (seed_universe); at
 * most 20, as in any window of the radar's size (mkstars.py) */
#define NEAR_MAX 20
#ifdef __CC65__
#pragma bss-name (push, "CEBSS")    /* (hyper.cfg: written before read) */
#endif
static ph_u16 near_list[NEAR_MAX];
static ph_u8 near_n;                /* (radar_scan runs first) */
#ifdef __CC65__
#pragma bss-name (pop)
#endif

static void radar_scan (ph_i16 x, ph_i16 y)
{
    ph_i16 lo = 0, hi = (ph_i16) (fs_n - 1), mid;
    ph_i16 min_y = (ph_i16) (y - YOFFS - SCAN_M);
    ph_i16 max_y = (ph_i16) (y + YOFFS + SCAN_M);
    ph_i16 min_x = (ph_i16) (x - XOFFS - SCAN_M);
    ph_i16 max_x = (ph_i16) (x + XOFFS + SCAN_M);
#ifndef __CC65__
    const star64 *p;
    ph_i16 v;
    ph_u8 n = 0;
#endif

    if (fs_base == scan_base
            && (ph_u16) (x - scan_x + SCAN_M) <= 2 * SCAN_M
            && (ph_u16) (y - scan_y + SCAN_M) <= 2 * SCAN_M)
        return;
    scan_x = x;
    scan_y = y;
    scan_base = fs_base;

    while (lo < hi)
    {
        mid = (ph_i16) ((lo + hi) >> 1);
        if ((ph_i16) fs_base[mid].y >= min_y)
            hi = (ph_i16) (mid - 1);
        else
            lo = (ph_i16) (mid + 1);
    }
#ifdef __CC65__
    rs_base = fs_base;
    rs_n = fs_n;
    rs_lo = lo;
    rs_min_y = min_y;
    rs_max_y = max_y;
    rs_min_x = min_x;
    rs_max_x = max_x;
    rs_out = g_hy.radar;
    g_hy.n_radar = rs_scan ();
#else
    for (p = fs_base + lo; lo < fs_n; ++lo, ++p)
    {
        v = (ph_i16) p->y;
        if (v > max_y)
            break;
        if (v < min_y)
            continue;
        v = (ph_i16) p->x;
        if (v >= min_x && v <= max_x)
        {
            if (n == HY_MAX_RADAR)
                abort ();           /* (it would be left out) */
            g_hy.radar[n++] = (ph_u16) lo;
        }
    }
    g_hy.n_radar = n;
#endif
    {
        const star64 *sd;
        ph_u8 i, m = 0;
        for (i = 0; i < g_hy.n_radar; ++i)
        {
            sd = fs_base + g_hy.radar[i];
            if ((ph_u16) (sd->x - x + XOFFS / NUM_RADAR_SCREENS + SCAN_M)
                        <= 2 * (XOFFS / NUM_RADAR_SCREENS + SCAN_M)
                    && (ph_u16) (sd->y - y + YOFFS / NUM_RADAR_SCREENS
                        + SCAN_M) <= 2 * (YOFFS / NUM_RADAR_SCREENS + SCAN_M))
            {
#ifndef __CC65__
                if (m == NEAR_MAX)
                    abort ();
#endif
                near_list[m++] = g_hy.radar[i];
            }
        }
        near_n = m;
    }
}

/* a table index as CurStarDescPtr */
static ph_u16 fs_cur (ph_i16 i)
{
    if (i < 0)
        return CUR_NONE;
    return (ph_u16) (fs_base == star_table ? i + 1 : i + CUR_QUASI);
}

ph_u16 hy_find_star (ph_i16 x, ph_i16 y, ph_i16 xb, ph_i16 yb)
{
    fs_table ();
    return fs_cur (fs_find (-1, x, y, xb, yb));
}

#if !defined (__CC65__) || defined (HY_RCHK)  /* (the C64: the check's) */
void hy_star_at (ph_u16 cur, ph_i16 *x, ph_i16 *y, ph_u8 *type)
{
    const star64 *sd = cur >= CUR_QUASI ? &quasi_table[cur - CUR_QUASI]
            : &star_table[cur - 1];
    *x = (ph_i16) sd->x;
    *y = (ph_i16) sd->y;
    *type = sd->type;
}
#endif

/* --- the flagship's mask ----------------------------------------------- */

/* the mask of facing frame f has pixel (x, y) from its hot spot */
static ph_u8 mask_point (ph_u8 f, ph_i16 x, ph_i16 y)
{
    ph_u8 w;
    x = (ph_i16) (x + hy_mask_hx[f]);
    y = (ph_i16) (y + hy_mask_hy[f]);
    w = hy_mask_w[f];
    if (x < 0 || y < 0 || x >= w || y >= hy_mask_h[f])
        return 0;
    return (ph_u8) (hy_mask[hy_mask_off[f] + (ph_u16) y * ((w + 7) >> 3)
            + (x >> 3)] & (0x80 >> (x & 7)));
}

/* the mask of frame f touches the circle of radius r at x, y from its
 * hot spot (its rows as spans) */
static ph_u8 mask_circle (ph_u8 f, ph_i16 x, ph_i16 y, ph_u8 r)
{
    ph_u8 bpr = (ph_u8) ((hy_mask_w[f] + 7) >> 3), hy = hy_mask_hy[f];
    ph_u8 hx = hy_mask_hx[f], i, b;
    ph_i16 k, k1, dx, dy, lx, rx;
    const ph_u8 *p;
    ph_u16 rr = (ph_u16) r * r;

    /* the mask's rows within r of y (k: from its top), each its leftmost
     * to its rightmost pixel (none is empty) */
    k = (ph_i16) (y - r + hy);
    if (k < 0)
        k = 0;
    k1 = (ph_i16) (y + r + hy);
    if (k1 >= hy_mask_h[f])
        k1 = (ph_i16) (hy_mask_h[f] - 1);
    for (; k <= k1; ++k)
    {
        p = hy_mask + hy_mask_off[f] + (ph_u16) k * bpr;
        for (i = 0; !p[i]; ++i)
            ;
        for (b = p[i], lx = (ph_i16) (i * 8 - hx); !(b & 0x80); b <<= 1)
            ++lx;
        for (i = bpr; !p[i - 1]; --i)
            ;
        for (b = p[i - 1], rx = (ph_i16) (i * 8 - 1 - hx); !(b & 1); b >>= 1)
            --rx;
        dy = iabs16 ((ph_i16) (k - hy - y));
        if (x < lx)
            dx = (ph_i16) (lx - x);
        else if (x > rx)
            dx = (ph_i16) (x - rx);
        else
            dx = 0;
        if (dx <= r && (ph_u16) (dx * dx + dy * dy) <= rr)
            return 1;
    }
    return 0;
}

/* --- the flagship ------------------------------------------------------- */

/* sis_ship.c init_sis, InitDriveSlots, InitJetSlots (in hyperspace) */
static void init_sis (void)
{
    ph_u8 i, tw;
    ph_u8 maxt = SIS_MAX_THRUST - 4;

    SHIP.thrust_inc = SIS_THRUST_INCREMENT;
    tw = 0;
    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        if (g_uqm.drive_slots[i] == FUSION_THRUSTER)
        {
            maxt += 2;
            ++tw;
        }
    SHIP.c_thrust_wait = (ph_u8) (SIS_THRUST_WAIT - (tw >> 1));
    SHIP.max_thrust = (ph_u8) ((maxt / SHIP.thrust_inc + 1) * SHIP.thrust_inc);
    SHIP.c_turn_wait = SIS_TURN_WAIT;
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        if (g_uqm.jet_slots[i] == TURNING_JETS)
            SHIP.c_turn_wait -= 2;
}

/* ship.c inertial_thrust */
static ph_u8 inertial_thrust (void)
{
    ph_velocity *v = &SHIP.vel;
    ph_u8 cur = FACING_TO_ANGLE (SHIP.facing);
    ph_u8 travel = ph_velocity_travel_angle (v);
    ph_i16 inc = SHIP.thrust_inc;
    ph_i16 maxt = SHIP.max_thrust;
    ph_i16 cdx, cdy, dx, dy;
    ph_u32 desired, maxs, current;

    if (inc == maxt)
    {
        ph_velocity_set_vector (v, maxt, SHIP.facing);
        return SS_AT_MAX;
    }
    if (travel == cur && (SHIP.status & (SS_AT_MAX | SS_BEYOND_MAX))
            && !(SHIP.status & SS_IN_GRAVITY))
        return (ph_u8) (SHIP.status & (SS_AT_MAX | SS_BEYOND_MAX));

    inc = (ph_i16) WORLD_TO_VELOCITY (inc);
    ph_velocity_get_current (v, &cdx, &cdy);
    current = ph_velocity_squared (cdx, cdy);
    dx = (ph_i16) (cdx + ph_cosine (cur, inc));
    dy = (ph_i16) (cdy + ph_sine (cur, inc));
    desired = ph_velocity_squared (dx, dy);
    maxs = ph_velocity_squared ((ph_i16) WORLD_TO_VELOCITY (maxt), 0);

    if (desired <= maxs)
    {
        ph_velocity_set_components (v, dx, dy);
        return 0;
    }
    if (((SHIP.status & SS_IN_GRAVITY)
            && desired <= (ph_u32) MAX_ALLOWED_SPEED * MAX_ALLOWED_SPEED)
            || desired < current)
    {
        ph_velocity_set_components (v, dx, dy);
        return SS_AT_MAX | SS_BEYOND_MAX;
    }
    if (travel == cur)
    {
        if (current <= maxs)
            ph_velocity_set_vector (v, maxt, SHIP.facing);
        return SS_AT_MAX;
    }
    {
        ph_velocity nv;
        nv = *v;
        ph_velocity_delta (&nv,
                (ph_i16) (ph_cosine (cur, (ph_i16) (inc >> 1))
                    - ph_cosine (travel, inc)),
                (ph_i16) (ph_sine (cur, (ph_i16) (inc >> 1))
                    - ph_sine (travel, inc)));
        ph_velocity_get_current (&nv, &cdx, &cdy);
        desired = ph_velocity_squared (cdx, cdy);
        if (desired > maxs)
        {
            if (desired < current)
                *v = nv;
            return SS_AT_MAX | SS_BEYOND_MAX;
        }
        *v = nv;
    }
    return 0;
}

/* v * v (cc65: a 16 x 16 multiply) */
static ph_u32 sq16 (ph_i16 v)
{
#ifdef __CC65__
    ph_u16 a = (ph_u16) (v < 0 ? 0u - (ph_u16) v : (ph_u16) v);
    return umul16x16r32 (a, a);
#else
    return (ph_u32) ((ph_i32) v * v);
#endif
}

/* (ph_i32) a * b / (ph_i32) d of b >= 0, |a| <= d (the quotient is 16
 * bits): unsigned on the C64, the sign of a */
static ph_i16 muldiv16 (ph_i16 a, ph_i16 b, ph_u16 d)
{
#ifdef __CC65__
    ph_u16 q;
    if (a < 0)
    {
        q = (ph_u16) udiv32by16r16 (umul16x16r32 (0u - (ph_u16) a,
                (ph_u16) b), d);
        return (ph_i16) (0u - q);
    }
    return (ph_i16) (ph_u16) udiv32by16r16 (umul16x16r32 ((ph_u16) a,
            (ph_u16) b), d);
#else
    if (b < 0 || (ph_u16) (a < 0 ? -a : a) > d)
        abort ();                   /* the C64's unsigned 16 bits */
    return (ph_i16) ((ph_i32) a * b / (ph_i32) d);
#endif
}

/* sis_ship.c sis_hyper_preprocess */
/* sis_hyper_preprocess's facing to the autopilot's target, of udx, udy:
 * the last (the same again most frames) */
#ifdef __CC65__
#pragma bss-name (push, "BSS")      /* (LOWBSS is full) */
#endif
static ph_i16 at_x, at_y;
static ph_u8 at_f, at_ok;
#ifdef __CC65__
#pragma bss-name (pop)
#endif

static void sis_hyper_preprocess (void)
{
    ph_i16 udx = 0, udy = 0, dx = 0, dy = 0;
    signed char accel = 0;

    if (SHIP.appearing)
        SHIP.vel = g_uqm.velocity;

    if (g_uqm.autopilot_x == NO_AUTOPILOT || g_uqm.autopilot_y == NO_AUTOPILOT
            || (SHIP.status & (SS_LEFT | SS_RIGHT | SS_THRUST)))
    {
leave_autopilot:
        g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
        if (!(SHIP.status & SS_THRUST)
                || (g_uqm.fuel == 0 && side <= 1))
        {
            accel = -1;
            ph_velocity_get_current (&SHIP.vel, &dx, &dy);
            udx = (ph_i16) (dx << 4);
            udy = (ph_i16) (dy << 4);
            SHIP.status &= (ph_u8) ~SS_THRUST;
        }
    }
    else
    {
        ph_u8 facing;
        ph_i16 ux = hy_ux ();
        ph_i16 uy = hy_uy ();

        udx = (ph_i16) (g_uqm.autopilot_x - ux);
        udy = (ph_i16) -(g_uqm.autopilot_y - uy);
        dx = iabs16 (udx);
        dy = iabs16 (udy);
        if (dx <= 1 && dy <= 1)
            goto leave_autopilot;

        if (!at_ok || udx != at_x || udy != at_y)
        {
            at_x = udx;
            at_y = udy;
            at_f = (ph_u8) NORMALIZE_FACING (ANGLE_TO_FACING (
                    ph_arctan (udx, udy)));
            at_ok = 1;
        }
        facing = at_f;

        if (SHIP.status & SS_AT_MAX)
        {
            if (NORMALIZE_FACING (SHIP.facing + ANGLE_TO_FACING (QUADRANT)
                    - facing) > ANGLE_TO_FACING (HALF_CIRCLE))
                goto leave_autopilot;
            facing = SHIP.facing;
        }
        else if (facing != SHIP.facing && SHIP.turn_wait == 0)
        {
            if (NORMALIZE_FACING (SHIP.facing - facing)
                    >= ANGLE_TO_FACING (HALF_CIRCLE))
            {
                facing = NORMALIZE_FACING (facing - 1);
                SHIP.status |= SS_RIGHT;
            }
            else if (SHIP.facing != facing)
            {
                facing = NORMALIZE_FACING (facing + 1);
                SHIP.status |= SS_LEFT;
            }
            if (facing == SHIP.facing)
                ph_velocity_zero (&SHIP.vel);
        }

        ph_velocity_get_current (&SHIP.vel, &dx, &dy);
        if ((g_uqm.fuel || side > 1) && facing == SHIP.facing)
        {
            SHIP.status |= SS_AT_MAX;
            accel = 1;
        }
        else
        {
            accel = -1;
            udx = (ph_i16) (dx << 4);
            udy = (ph_i16) (dy << 4);
        }
    }

    if (SHIP.thrust_wait == 0 && accel)
    {
        ph_u16 dist;
        ph_i16 speed, vinc;

        vinc = (ph_i16) WORLD_TO_VELOCITY (SHIP.thrust_inc);
        if ((dist = ph_square_root (sq16 (udx) + sq16 (udy))) == 0)
            dist = 1;
        speed = (ph_i16) ph_square_root (sq16 (dx) + sq16 (dy));
        if (accel < 0)
        {
            dy = (ph_i16) ((speed / vinc - 1) * vinc);
            if (dy < speed - vinc)
                dy = (ph_i16) (speed - vinc);
            if ((speed = dy) < 0)
                speed = 0;
            SHIP.status &= (ph_u8) ~SS_AT_MAX;
        }
        else
        {
            ph_i16 maxv = (ph_i16) WORLD_TO_VELOCITY (SHIP.max_thrust);
            dy = (ph_i16) ((speed / vinc + 1) * vinc);
            if (dy < speed + vinc)
                dy = (ph_i16) (speed + vinc);
            if ((speed = dy) > maxv)
            {
                speed = maxv;
                SHIP.status |= SS_AT_MAX;
            }
        }
        dx = muldiv16 (udx, speed, dist);
        dy = muldiv16 (udy, speed, dist);
        ph_velocity_set_components (&SHIP.vel, dx, dy);
        SHIP.thrust_wait = SHIP.c_thrust_wait;
    }
}

/* hyper.c hyper_transition: 1 when it took the frame */
static ph_u8 hyper_transition (void)
{

    if (SHIP.appearing)
    {
        SHIP.mode = HM_APPEAR;
        SHIP.nonsolid = 1;
        SHIP.frame = HY_SHIP_FRAMES - 1;
    }
    else
    {
        ph_u8 f = SHIP.frame;
        if (f-- <= HY_FACINGS)
        {
            if (f == HY_FACINGS - 1)
                f = 0;
            else
                f = NORMALIZE_FACING (f);
            if (f == SHIP.facing)
            {
                SHIP.mode = HM_FLY;
                SHIP.nonsolid = 0;
            }
        }
        SHIP.frame = f;
        if (!SHIP.nonsolid)
            SHIP.defy = 1;
    }
    return 1;
}

static void leave_hyperspace (void);

/* hyper.c unhyper_transition */
static void unhyper_transition (void)
{
    ph_u8 f = SHIP.frame;

    if (f == 0)
        f = HY_FACINGS;
    else if (f < HY_FACINGS)
        f = NORMALIZE_FACING (f + 1);
    else if (++f == HY_SHIP_FRAMES)
    {
        leave_hyperspace ();
        ph_velocity_zero (&SHIP.vel);
        SHIP.mode = HM_GONE;
        return;
    }
    SHIP.frame = f;
}

/* hyper.c init_transition: rx, ry the other element's place from the
 * flagship's (logical) */
static void init_transition (ph_i16 rx, ph_i16 ry, ph_u8 which)
{
    ph_i16 n;

    SHIP.nonsolid = 1;
    SHIP.mode = HM_LEAVE;
    SHIP.leave = which;
    n = (ph_i16) (HY_SHIP_FRAMES - HY_FACINGS
            + NORMALIZE_FACING (HY_FACINGS - SHIP.facing));
    ph_velocity_set_components (&SHIP.vel,
            (ph_i16) (WORLD_TO_VELOCITY (rx) / n),
            (ph_i16) (WORLD_TO_VELOCITY (ry) / n));
}

/* ship.c ship_preprocess (and the flagship's preprocess_func) */
static void ship_preprocess (void)
{
    ph_u8 st;

    st = (ph_u8) (SHIP.status
            & ~(SS_LEFT | SS_RIGHT | SS_THRUST | SS_WEAPON | SS_SPECIAL));
    if (!SHIP.appearing)
        st |= (ph_u8) (SHIP.input
                & (SS_LEFT | SS_RIGHT | SS_THRUST | SS_WEAPON | SS_SPECIAL));
    else
    {
        SHIP.rx = SHIP.ry = 0;
        if (hyper_transition ())
            return;
    }
    SHIP.status = st;

    sis_hyper_preprocess ();
    st = SHIP.status;

    if (SHIP.turn_wait)
        --SHIP.turn_wait;
    else if (st & (SS_LEFT | SS_RIGHT))
    {
        if (st & SS_LEFT)
            SHIP.facing = NORMALIZE_FACING (SHIP.facing - 1);
        else
            SHIP.facing = NORMALIZE_FACING (SHIP.facing + 1);
        SHIP.frame = SHIP.facing;
        SHIP.turn_wait = SHIP.c_turn_wait;
    }

    if (SHIP.thrust_wait)
        --SHIP.thrust_wait;
    else if (st & SS_THRUST)
    {
        ph_u8 ts = inertial_thrust ();
        SHIP.status = (ph_u8) ((SHIP.status
                & ~(SS_AT_MAX | SS_BEYOND_MAX | SS_IN_GRAVITY)) | ts);
        SHIP.thrust_wait = SHIP.c_thrust_wait;
    }
}

/* process.c PreProcess of the flagship */
static void ship_pre (void)
{
    ph_i16 dx, dy;

    switch (SHIP.mode)
    {
        case HM_FLY:
            ship_preprocess ();
            break;
        case HM_APPEAR:
            hyper_transition ();
            break;
        case HM_LEAVE:
            unhyper_transition ();
            break;
        default:
            return;
    }
    ph_velocity_get_next (&SHIP.vel, &dx, &dy);
    SHIP.rx = (ph_i16) (SHIP.rx + dx);
    SHIP.ry = (ph_i16) (SHIP.ry + dy);
}

/* ship_postprocess, sis_hyper_postprocess */
static void ship_post (void)
{

    if (SHIP.mode != HM_FLY)
        return;
    if (SHIP.special_counter)
        --SHIP.special_counter;
    g_uqm.velocity = SHIP.vel;
    if ((SHIP.status & SS_WEAPON) && SHIP.special_counter == 0)
    {
        /* HyperspaceMenu (): the program leaves for it */
        g_hy.events |= HE_MENU;
        SHIP.status &= (ph_u8) ~SS_AT_MAX;
        SHIP.special_counter = MENU_DELAY;
    }
}

/* --- the move of the view (process.c CalcView, hyper.c MoveSIS) ------- */

/* move_sis's quotients, (hyper_dx + 312) / 624 and (hyper_dy + 2) / 6,
 * kept from the last frame's (hd_x, hd_y): the hyper_* only grow, by a
 * frame's move, until a reset; else (smaller, or far on) divided afresh */
#ifdef __CC65__
#pragma bss-name (push, "BSS")      /* (LOWBSS is full) */
#endif
static ph_u16 hd_x, hd_qx, hd_rx, hd_y, hd_qy, hd_ry;
static ph_u8 hd_ok;
#ifdef __CC65__
#pragma bss-name (pop)
#endif

static void hd_quot (void)
{
    ph_u16 d;

    d = (ph_u16) (g_uqm.hyper_dx - hd_x);
    if (!hd_ok || g_uqm.hyper_dx < hd_x || d > 624)
    {
        hd_qx = (ph_u16) ((ph_u16) (g_uqm.hyper_dx + 312) / 624);
        hd_rx = (ph_u16) ((ph_u16) (g_uqm.hyper_dx + 312) % 624);
    }
    else
    {
        hd_rx = (ph_u16) (hd_rx + d);
        if (hd_rx >= 624)
        {
            hd_rx = (ph_u16) (hd_rx - 624);
            ++hd_qx;
        }
    }
    d = (ph_u16) (g_uqm.hyper_dy - hd_y);
    if (!hd_ok || g_uqm.hyper_dy < hd_y || d > 60)
    {
        hd_qy = (ph_u16) ((ph_u16) (g_uqm.hyper_dy + 2) / 6);
        hd_ry = (ph_u16) ((ph_u16) (g_uqm.hyper_dy + 2) % 6);
    }
    else
        for (hd_ry = (ph_u16) (hd_ry + d); hd_ry >= 6; hd_ry -= 6)
            ++hd_qy;
    hd_x = g_uqm.hyper_dx;
    hd_y = g_uqm.hyper_dy;
    hd_ok = 1;
}

static void move_sis (ph_i16 *pdx, ph_i16 *pdy)
{
    ph_i16 new_dx, new_dy;

    new_dx = *pdx;
    g_uqm.log_x -= new_dx;
    if (g_uqm.log_x < 0)
    {
        new_dx = (ph_i16) (new_dx + g_uqm.log_x);
        g_uqm.log_x = 0;
    }
    else if (g_uqm.log_x > MAX_X_LOGICAL)
    {
        new_dx = (ph_i16) (new_dx + (g_uqm.log_x - MAX_X_LOGICAL));
        g_uqm.log_x = MAX_X_LOGICAL;
    }

    new_dy = *pdy;
    g_uqm.log_y -= new_dy;
    if (g_uqm.log_y < 0)
    {
        new_dy = (ph_i16) (new_dy + g_uqm.log_y);
        g_uqm.log_y = 0;
    }
    else if (g_uqm.log_y > MAX_Y_LOGICAL)
    {
        new_dy = (ph_i16) (new_dy + (g_uqm.log_y - MAX_Y_LOGICAL));
        g_uqm.log_y = MAX_Y_LOGICAL;
    }

    if (new_dx != *pdx || new_dy != *pdy)
    {
        /* the flagship to the centre */
        *pdx = new_dx;
        *pdy = new_dy;
        g_hy.ship.rx = (ph_i16) -new_dx;
        g_hy.ship.ry = (ph_i16) -new_dy;
    }

    if (g_uqm.fuel && side <= 1)
    {
        ph_u16 cur_fuel_ticks, hyper_dist, k;
        ph_u32 adj_dx, adj_dy, ss;

        g_uqm.hyper_dx += (ph_u16) iabs16 (new_dx);
        g_uqm.hyper_dy += (ph_u16) iabs16 (new_dy);

        /* LOGX_TO_UNIVERSE (16 h) = h + (h + 312) / 624 and MAX_Y_UNIVERSE
         * - LOGY_TO_UNIVERSE (16 h) = (5 h + 3) / 6 = h - (h + 2) / 6,
         * exactly (10000 h = 9984 h + 16 h; / 2000) while their ph_i16
         * does not overflow: h under 32716, 51321 (checked over all h;
         * the hyper_* stay under about 4100, reset at the 256th tick) */
        if (g_uqm.hyper_dx < 32716u && g_uqm.hyper_dy < 51321u)
        {
            hd_quot ();
            adj_dx = (ph_u16) (g_uqm.hyper_dx + hd_qx);
            adj_dy = (ph_u16) (g_uqm.hyper_dy - hd_qy);
        }
        else
        {
            adj_dx = (ph_u32) LOGX_TO_UNIVERSE (16L * g_uqm.hyper_dx);
            adj_dy = (ph_u32) (MAX_Y_UNIVERSE
                    - LOGY_TO_UNIVERSE (16L * g_uqm.hyper_dy));
        }
        /* hyper_dist = sqrt (ss) + hyper_extra, and a fuel tick is due
         * when hyper_dist >> 4 > fuel_ticks: hyper_dist >= 16 (fuel_ticks
         * + 1), floor (sqrt (ss)) >= k (k > 0: hyper_extra < 16) */
        k = (ph_u16) (((ph_u16) g_uqm.fuel_ticks + 1) * 16
                - g_uqm.hyper_extra);
        /* sqrt (a^2 + b^2) <= max + min / 2 (a, b >= 0): if that is under
         * k, so is the root; the squares only near a tick */
        if (adj_dx <= 0xFFFFu && adj_dy <= 0xFFFFu)
        {
            /* (hyper_dist: max, cur_fuel_ticks: min, then the bound;
             * both set below) */
            hyper_dist = (ph_u16) adj_dx;
            cur_fuel_ticks = (ph_u16) adj_dy;
            if (hyper_dist < cur_fuel_ticks)
            {
                hyper_dist = cur_fuel_ticks;
                cur_fuel_ticks = (ph_u16) adj_dx;
            }
            cur_fuel_ticks = (ph_u16) (hyper_dist + (cur_fuel_ticks >> 1));
            if (cur_fuel_ticks >= hyper_dist && cur_fuel_ticks < k)
                return;
        }
#ifdef __CC65__
        /* (both under 2^16: hyper_dx, hyper_dy start again at the 256th
         * fuel tick, a distance of 4096) */
        ss = umul16x16r32 ((ph_u16) adj_dx, (ph_u16) adj_dx)
                + umul16x16r32 ((ph_u16) adj_dy, (ph_u16) adj_dy);
#else
        if (adj_dx > 0xFFFFu || adj_dy > 0xFFFFu)
            abort ();               /* the C64's 16 x 16 multiplies */
        ss = adj_dx * adj_dx + adj_dy * adj_dy;
#endif
        hyper_dist = (ph_u16) (ph_square_root (ss) + g_uqm.hyper_extra);
        cur_fuel_ticks = hyper_dist >> 4;

        if (cur_fuel_ticks > g_uqm.fuel_ticks)
        {
            /* DeltaSISGauges (0, fuel_ticks - cur_fuel_ticks, 0) */
            ph_u16 d = (ph_u16) (cur_fuel_ticks - g_uqm.fuel_ticks);
            if (g_uqm.fuel <= d)
                g_uqm.fuel = 0;
            else
                g_uqm.fuel -= d;
            g_hy.events |= HE_FUEL;
            if (cur_fuel_ticks > 0x00FF)
            {
                g_uqm.hyper_dx = 0;
                g_uqm.hyper_extra = hyper_dist & ((1 << 4) - 1);
                g_uqm.hyper_dy = 0;
                cur_fuel_ticks = 0;
            }
            g_uqm.fuel_ticks = (ph_u8) cur_fuel_ticks;
        }
    }
}

/* CalcView with the flagship alone: the view follows it */
static void calc_view (void)
{
    ph_i16 dx, dy;

    dx = (ph_i16) -DISPLAY_ALIGN (SHIP.rx);
    dy = (ph_i16) -DISPLAY_ALIGN (SHIP.ry);
    if (dx > ORG_JUMP_X)
        dx = ORG_JUMP_X;
    else if (dx < -ORG_JUMP_X)
        dx = -ORG_JUMP_X;
    if (dy > ORG_JUMP_Y)
        dy = ORG_JUMP_Y;
    else if (dy < -ORG_JUMP_Y)
        dy = -ORG_JUMP_Y;
    if (dx || dy)
        move_sis (&dx, &dy);
    /* PostProcessQueue moves every element by the view's move */
    SHIP.rx = (ph_i16) (SHIP.rx + dx);
    SHIP.ry = (ph_i16) (SHIP.ry + dy);
    g_hy.move_x = dx;
    g_hy.move_y = dy;
}

/* --- the encounters ----------------------------------------------------- */

/* hyper.c check_hyperspace_encounter */
static void check_hyperspace_encounter (void)
{
    ph_u8 type;
    ph_i16 ux = hy_ux ();
    ph_i16 uy = hy_uy ();

    for (type = 0; type < NUM_AVAILABLE_RACES
            && (g_uqm.activity & IN_BATTLE); ++type)
    {
        const fleet64 *f = &g_uqm.fleet[type];
        ph_u16 radius = f->actual_strength;
        ph_u8 flags, k;
        ph_u16 percent, dx, dy;

        if (!radius)
            continue;
        flags = 0;
        percent = race_hyperspace_percent[type];
        if (radius != INFINITE_RADIUS)
            radius = (ph_u16) ((radius * SPHERE_RADIUS_INC) >> 1);
        else
        {
            radius = (MAX_X_UNIVERSE + 1) << 1;
            if (type == SLYLANDRO_SHIP)
            {
                flags = ONE_SHOT_ENCOUNTER;
                if (!GET_GAME_STATE (STARBASE_AVAILABLE))
                    percent = 100;
                else
                    percent *= GET_GAME_STATE (SLYLANDRO_MULTIPLIER);
            }
            else if (type == MELNORME_SHIP
                    && (g_uqm.fuel == 0 || GET_GAME_STATE (USED_BROADCASTER))
                    && GET_GAME_STATE (MELNORME_ANGER) < 3)
            {
                if (!GET_GAME_STATE (USED_BROADCASTER))
                    percent = 30;
                else
                    percent = 100;
                flags = ONE_SHOT_ENCOUNTER;
            }

            for (k = 0; k < g_uqm.n_enc; ++k)
                if (g_uqm.enc[k].type == type)
                {
                    percent = 0;
                    break;
                }

            if (percent == 100 && type == MELNORME_SHIP)
                SET_GAME_STATE (BROADCASTER_RESPONSE, 1);
        }

        dx = (ph_u16) iabs16 ((ph_i16) (ux - f->loc_x));
        dy = (ph_u16) iabs16 ((ph_i16) (uy - f->loc_y));
        if (dx < radius && dy < radius
                && (ph_u32) dx * dx + (ph_u32) dy * dy
                    < (ph_u32) radius * radius
                && (ph_u16) TFB_Random () % 100 < percent)
        {
            /* AllocEncounter, PutEncounter */
            if (g_uqm.n_enc < MAX_ENCOUNTERS)
            {
                enc64 *e = &g_uqm.enc[g_uqm.n_enc];
                memset (e, 0, sizeof *e);
                memset (&g_hy.globe[g_uqm.n_enc], 0, sizeof (hy_globe));
                e->origin_x = f->loc_x;
                e->origin_y = f->loc_y;
                e->radius = radius;
                e->index = flags;
                e->type = type;
                ++g_uqm.n_enc;
            }
        }
    }

    SET_GAME_STATE (USED_BROADCASTER, 0);
}

/* hyper.c AddEncounterElement: 0 when there is none */
static ph_u8 add_encounter_element (ph_u8 k)
{
    enc64 *e = &g_uqm.enc[k];
    hy_globe *g = &g_hy.globe[k];
    ph_u8 new_enc;
    ph_i16 i;

    if (side >= 2)
        return 0;

    if (e->index & ENCOUNTER_REFORMING)
    {
        e->index &= (ph_u8) ~ENCOUNTER_REFORMING;
        e->transition_state = 100;
        if ((e->index & ONE_SHOT_ENCOUNTER) || LONIBBLE (e->index) == 0)
            return 0;
    }

    if (LONIBBLE (e->index))
        new_enc = 0;
    else
    {
        ph_u8 type = e->type, n, j;
        ph_u32 radius_squared = (ph_u32) e->radius * e->radius;
        ph_i16 x, y;
        ph_i32 dx, dy;

        new_enc = 1;
        n = LONIBBLE (race_encounter_makeup[type]);
        for (j = (ph_u8) (HINIBBLE (race_encounter_makeup[type]) - n); j; --j)
            if ((ph_u16) TFB_Random () % 100 < 50)
                ++n;
        if (n > MAX_HYPER_SHIPS)
            n = MAX_HYPER_SHIPS;
        e->index = MAKE_BYTE (n, HINIBBLE (e->index));
        for (j = 0; j < n; ++j)
            e->crew[j] = fleet_crew[type][0];

        do
        {
            ph_u32 r = TFB_Random ();
            x = (ph_i16) (g_hy.ux + (ph_i16) ((ph_u16) r % (XOFFS << 1))
                    - XOFFS);
            if (x < 0)
                x = 0;
            else if (x > MAX_X_UNIVERSE)
                x = MAX_X_UNIVERSE;
            y = (ph_i16) (g_hy.uy + (ph_i16) ((ph_u16) (r >> 16)
                    % (YOFFS << 1)) - YOFFS);
            if (y < 0)
                y = 0;
            else if (y > MAX_Y_UNIVERSE)
                y = MAX_Y_UNIVERSE;
            dx = x - e->origin_x;
            dy = y - e->origin_y;
        } while ((ph_u32) (dx * dx + dy * dy) > radius_squared);

        e->star_x = x;
        e->star_y = y;
        e->log_x = UNIVERSE_TO_LOGX (x);
        e->log_y = UNIVERSE_TO_LOGY (y);
    }

    /* AllocHyperElement and the rest */
    memset (g, 0, sizeof *g);
    g->alive = 1;
    g->life_span = 1;
    i = e->transition_state;
    if (i || new_enc)
    {
        if (i < 0)
        {
            i = (ph_i16) -i;
            g->hit_points = 1;
        }
        if (i == 0 || i > NUM_VORTEX_TRANSITIONS)
            i = NUM_VORTEX_TRANSITIONS;
        g->frame = (ph_u8) (HY_GLOBE_FRAME + 1 - i);
        g->death = 1;
    }
    else
        g->frame = HY_GLOBE_FRAME;
    g->turn_wait = VORTEX_WAIT;
    g->nonsolid = 1;
    return 1;
}

/* hyper.c ProcessEncounter: 0 when the encounter is gone */
static ph_u8 process_encounter (ph_u8 k)
{
    enc64 *e = &g_uqm.enc[k];
    hy_globe *g = &g_hy.globe[k];
    ph_i16 ex, ey;

    if (!g->alive && !add_encounter_element (k))
        return 0;

    if (g->death)
    {
        if (e->transition_state && g->turn_wait == 0)
        {
            --e->transition_state;
            if (e->transition_state >= NUM_VORTEX_TRANSITIONS)
                ++g->turn_wait;
            else if (e->transition_state == -NUM_VORTEX_TRANSITIONS)
                return 0;
            else
                g->shown = 1;
        }
    }
    else
    {
        ph_i16 dx, dy;
        ph_u16 r, adx, ady;

        g->life_span = 1;
        ph_velocity_get_next (&g->vel, &dx, &dy);
        if (g->thrust_wait)
            --g->thrust_wait;
        else if (!g->target)
        {
            ph_u8 cur_facing, delta_facing, a;

            cur_facing = ANGLE_TO_FACING (ph_velocity_travel_angle (&g->vel));
            delta_facing = NORMALIZE_FACING (cur_facing - ANGLE_TO_FACING (
                    ph_arctan ((ph_i16) (g_hy.ux - e->star_x),
                    (ph_i16) (g_hy.uy - e->star_y))));
            if (delta_facing || (dx == 0 && dy == 0))
            {
                ph_i16 speed = LOG_TO_HYPER (race_hyper_speed[e->type]);
                if (delta_facing < ANGLE_TO_FACING (HALF_CIRCLE))
                    --cur_facing;
                else
                    ++cur_facing;
                if (NORMALIZE_FACING (delta_facing + ANGLE_TO_FACING (OCTANT))
                        > ANGLE_TO_FACING (QUADRANT))
                {
                    if (delta_facing < ANGLE_TO_FACING (HALF_CIRCLE))
                        --cur_facing;
                    else
                        ++cur_facing;
                    speed >>= 1;
                }
                a = FACING_TO_ANGLE (cur_facing);
                ph_velocity_set_components (&g->vel, ph_cosine (a, speed),
                        ph_sine (a, speed));
                ph_velocity_get_next (&g->vel, &dx, &dy);
                g->thrust_wait = ENCOUNTER_TRACK_WAIT;
            }
        }
        e->log_x += dx;
        e->log_y -= dy;
        e->star_x = (ph_i16) LOGX_TO_UNIVERSE (e->log_x);
        e->star_y = (ph_i16) LOGY_TO_UNIVERSE (e->log_y);

        r = (ph_u16) (e->radius + (GRID_OFFSET >> 1));
        adx = (ph_u16) iabs16 ((ph_i16) (e->star_x - e->origin_x));
        ady = (ph_u16) iabs16 ((ph_i16) (e->star_y - e->origin_y));
        if (adx >= r || ady >= r
                || (ph_u32) adx * adx + (ph_u32) ady * ady
                    >= (ph_u32) r * r)
        {
            g->nonsolid = 1;
            g->life_span = 0;
            if (e->transition_state == 0)
            {
                g->death = 1;
                e->transition_state = -1;
                g->hit_points = 1;
            }
            else
                return 0;
        }
    }

    ex = (ph_i16) (e->star_x - g_hy.ux);
    ey = (ph_i16) (e->star_y - g_hy.uy);
    if (ex >= -UNIT_SCREEN_WIDTH && ex <= UNIT_SCREEN_WIDTH
            && ey >= -UNIT_SCREEN_HEIGHT && ey <= UNIT_SCREEN_HEIGHT)
    {
        if (g->nonsolid && e->transition_state == 0)
        {
            g->shown = 1;
            if (!g->death)
                g->nonsolid = 0;
        }
    }
    else
    {
        g->nonsolid = 1;
        if (ex < -XOFFS || ex > XOFFS || ey < -YOFFS || ey > YOFFS)
            return 0;
        g->shown = 0;
    }
    return 1;
}

/* take encounter k out of the queue (RemoveEncounter, FreeEncounter) */
static void remove_encounter (ph_u8 k)
{
    ph_u8 n = (ph_u8) (g_uqm.n_enc - 1 - k);
    memmove (&g_uqm.enc[k], &g_uqm.enc[k + 1], n * sizeof (enc64));
    memmove (&g_hy.globe[k], &g_hy.globe[k + 1], n * sizeof (hy_globe));
    --g_uqm.n_enc;
    memset (&g_hy.globe[g_uqm.n_enc], 0, sizeof (hy_globe));
}

/* hyper.c ProcessEncounters */
static void process_encounters (void)
{
    ph_u8 k = 0;
    while (k < g_uqm.n_enc)
    {
        if (!process_encounter (k))
            remove_encounter (k);
        else
            ++k;
    }
}

/* hyper.c encounter_transition (the globe's death_func), with the rest
 * of PreProcess for a globe */
static void globes_pre (void)
{
    ph_u8 k;
    for (k = 0; k < g_uqm.n_enc; ++k)
    {
        hy_globe *g = &g_hy.globe[k];
        if (!g->alive)
            continue;
        if (g->life_span == 0 && g->death)
        {
            g->life_span = 1;
            if (g->turn_wait)
                --g->turn_wait;
            else
            {
                if (g->hit_points)
                    g->frame = (ph_u8) ((g->frame - 1) & 31);
                else if (g->frame == 31)
                    g->death = 0;
                else
                    ++g->frame;
                g->turn_wait = VORTEX_WAIT;
            }
        }
        if (g->life_span)
            --g->life_span;
    }
}

/* hyper.c cleanup_hyperspace: the globe that met the flagship to the
 * head of the queue */
static void cleanup_hyperspace (void)
{
    ph_u8 k;
    for (k = 0; k < g_uqm.n_enc; ++k)
        if (g_hy.globe[k].alive && g_hy.globe[k].target)
        {
            static enc64 e;
            e = g_uqm.enc[k];
            memmove (&g_uqm.enc[1], &g_uqm.enc[0], k * sizeof (enc64));
            g_uqm.enc[0] = e;
            break;
        }
    memset (g_hy.globe, 0, sizeof g_hy.globe);
}

void hy_encounter_done (ph_u8 survivors, ph_u8 fought)
{
    enc64 *e = &g_uqm.enc[0];
    e->index = MAKE_BYTE (survivors, HINIBBLE (e->index));
    e->index |= ENCOUNTER_REFORMING;
    if (!fought)
        e->index |= ONE_SHOT_ENCOUNTER;
}

/* --- leaving ------------------------------------------------------------ */

/* hyper.c InterplanetaryTransition */
static void interplanetary_transition (void)
{
    g_uqm.ip_planet = 0;
    g_uqm.in_orbit = 0;
    g_uqm.ship_facing = 0;
    SET_GAME_STATE (USED_BROADCASTER, 0);
    if (side <= 1)
    {
        g_uqm.activity |= START_INTERPLANETARY;
        SET_GAME_STATE (ESCAPE_COUNTER, 0);
        g_hy.left_to = HT_INTERPLANETARY;
    }
    else
    {
        ph_i16 x, y;
        ph_u16 cur;

        g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
        x = (ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x + g_hy.ship.rx);
        y = (ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y + g_hy.ship.ry);
        cur = hy_find_star (x, y, 5, 5);
        g_uqm.cur_star = cur;
        if (cur == CUR_NONE)
            g_hy.left_to = HT_ARILOU;   /* (UQM would crash) */
        else if (quasi_table[cur - CUR_QUASI].x == ARILOU_HOME_X
                && quasi_table[cur - CUR_QUASI].y == ARILOU_HOME_Y)
        {
            g_uqm.activity |= START_ENCOUNTER;
            g_hy.left_to = HT_ENCOUNTER;
        }
        else
        {
            ph_u8 i = (ph_u8) (cur - CUR_QUASI);
            g_uqm.log_x = UNIVERSE_TO_LOGX (portal_end[i][0]);
            g_uqm.log_y = UNIVERSE_TO_LOGY (portal_end[i][1]);
            SET_GAME_STATE (ARILOU_SPACE_SIDE, 0);
            g_hy.left_to = HT_ARILOU;
        }
    }
}

/* hyper.c ArilouSpaceTransition */
static void arilou_space_transition (void)
{
    g_uqm.ship_facing = 0;
    SET_GAME_STATE (USED_BROADCASTER, 0);
    g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
    if (side <= 1)
    {
        g_uqm.log_x = UNIVERSE_TO_LOGX (QUASI_SPACE_X);
        g_uqm.log_y = UNIVERSE_TO_LOGY (QUASI_SPACE_Y);
        SET_GAME_STATE (PORTAL_COUNTER, 0);
        SET_GAME_STATE (ARILOU_SPACE_SIDE, 3);
    }
    else
    {
        g_uqm.log_x = UNIVERSE_TO_LOGX (ARILOU_SPACE_X);
        g_uqm.log_y = UNIVERSE_TO_LOGY (ARILOU_SPACE_Y);
        SET_GAME_STATE (ARILOU_SPACE_SIDE, 0);
    }
    g_hy.left_to = HT_ARILOU;
}

/* the end of unhyper_transition */
static void leave_hyperspace (void)
{
    cleanup_hyperspace ();
    g_uqm.activity &= (ph_u16) ~IN_BATTLE;
    switch (g_hy.ship.leave)
    {
        case HT_ENCOUNTER:
            /* SaveSisHyperState */
            g_uqm.ship_facing = (ph_u8) (g_hy.ship.facing + 1);
            g_uqm.activity |= START_ENCOUNTER;
            g_hy.left_to = HT_ENCOUNTER;
            break;
        case HT_INTERPLANETARY:
            interplanetary_transition ();
            break;
        default:
            arilou_space_transition ();
            break;
    }
    g_hy.events |= HE_LEFT;
}

/* --- the elements of a frame ------------------------------------------- */

/* starcon.c checkArilouGate */
static void check_arilou_gate (void)
{
    ph_u8 counter = (ph_u8) GET_GS1 (ARILOU_SPACE_COUNTER), was = counter;
    if (GET_GS1 (ARILOU_SPACE) == OPENING)
    {
        if (counter < 9)
            ++counter;
    }
    else if (counter > 0)
        --counter;
    if (counter != was)             /* (the same most frames) */
        SET_GAME_STATE (ARILOU_SPACE_COUNTER, counter);
}

/* hyper_collision's FindStar (x, y, 5, 5) of each object (obj_found),
 * found in the table obj_fbase (0: not yet) */
#ifdef __CC65__
#pragma bss-name (push, "BSS")      /* (LOWBSS is full) */
#endif
static ph_u16 obj_found[HY_MAX_OBJ];
static const star64 *obj_fbase[HY_MAX_OBJ];
#ifdef __CC65__
#pragma bss-name (pop)
#endif

static void add_obj (ph_u8 kind, ph_u8 frame, ph_u16 star, ph_i16 x,
        ph_i16 y, ph_u8 whole)
{
    hy_obj *o;
    if (g_hy.n_obj >= HY_MAX_OBJ)
        return;
    o = &g_hy.obj[g_hy.n_obj++];
    o->frame = frame;
    o->whole = whole;
    /* the last frame's object in this place is mostly the same one: its
     * log place is the same (a zeroed one is no star's: star CUR_NONE) */
    if (o->kind == kind && o->star == star && o->ux == x && o->uy == y)
    {
        o->hit = 0;
        return;
    }
    obj_fbase[g_hy.n_obj - 1] = 0;
    o->kind = kind;
    o->star = star;
    o->ux = x;
    o->uy = y;
    o->lx = UNIVERSE_TO_LOGX (x);
    o->ly = UNIVERSE_TO_LOGY (y);
    o->hit = 0;
}

/* hyper.c SeedUniverse (without the drawing) */
/* the radar list's stars on the screen (seed_universe): of hs_n indices
 * at hs_p, those with |x - ux| <= XOFFS / NUM_RADAR_SCREENS, as (x - ux +
 * r) <= 2 r unsigned (hs_bx: ux - r), and y the same: their places in
 * the list to hs_hit, their count returned (the C64: hy_c64.s) */
#ifdef __CC65__
extern const ph_u16 *hs_p;
extern ph_u8 hs_n;
extern ph_u16 hs_bx, hs_by;
#pragma zpsym ("hs_p")
#pragma zpsym ("hs_n")
#pragma zpsym ("hs_bx")
#pragma zpsym ("hs_by")
extern ph_u8 hs_hit[HY_MAX_RADAR];
ph_u8 hy_stars_in (void);
#else
static const ph_u16 *hs_p;
static ph_u8 hs_n;
static ph_u16 hs_bx, hs_by;
static ph_u8 hs_hit[HY_MAX_RADAR];

static ph_u8 hy_stars_in (void)
{
    ph_u8 i, k = 0;
    for (i = 0; i < hs_n; ++i)
    {
        const star64 *sd = fs_base + hs_p[i];
        if ((ph_u16) (sd->x - hs_bx) <= 2 * (XOFFS / NUM_RADAR_SCREENS)
                && (ph_u16) (sd->y - hs_by)
                    <= 2 * (YOFFS / NUM_RADAR_SCREENS))
            hs_hit[k++] = i;
    }
    return k;
}
#endif

static void seed_universe (void)
{
    ph_i16 ux, uy, ex, ey;
    ph_u8 portal_counter, arilou_counter, i, n;
    ph_i16 sx[2], sy[2];
    ph_u8 sf[2];

    ux = hy_ux ();
    uy = hy_uy ();
    if (ux != g_hy.ux || uy != g_hy.uy)
        g_hy.events |= HE_COORDS;
    g_hy.ux = ux;
    g_hy.uy = uy;

    arilou_counter = (ph_u8) GET_GS1 (ARILOU_SPACE_COUNTER);

    /* the radar's stars */
    fs_table ();
    radar_scan (ux, uy);

    g_hy.n_obj = 0;
    portal_counter = (ph_u8) GET_GS2 (PORTAL_COUNTER);
    if (portal_counter || arilou_counter)
    {
        n = 0;
        if (portal_counter)
        {
            /* a player's portal is opening */
            sf[n] = (ph_u8) (((portal_counter - 1) >> 1) + HY_PORTAL_FRAME);
            if (portal_counter == 1)
            {
                g_uqm.portal_x = ux;
                g_uqm.portal_y = uy;
            }
            sx[n] = g_uqm.portal_x;
            sy[n] = g_uqm.portal_y;
            ++n;
            if (++portal_counter == 10 + 1)
                portal_counter = 9 + 1;
            SET_GAME_STATE (PORTAL_COUNTER, portal_counter);
        }
        if (arilou_counter)
        {
            /* the periodic portal is open */
            sf[n] = (ph_u8) (arilou_counter >> 1);
            if (side <= 1)
            {
                sf[n] += HY_PORTAL_FRAME;
                sx[n] = ARILOU_SPACE_X;
                sy[n] = ARILOU_SPACE_Y;
            }
            else
            {
                sx[n] = QUASI_SPACE_X;
                sy[n] = QUASI_SPACE_Y;
            }
            ++n;
        }
        do
        {
            --n;
            ex = (ph_i16) (sx[n] - ux + XOFFS);
            ey = (ph_i16) (sy[n] - uy + YOFFS);
            if (ex < 0 || ey < 0 || ex >= (XOFFS << 1) || ey >= (YOFFS << 1))
                continue;
            if (iabs16 ((ph_i16) (sx[n] - ux)) > XOFFS / NUM_RADAR_SCREENS
                    || iabs16 ((ph_i16) (sy[n] - uy))
                        > YOFFS / NUM_RADAR_SCREENS)
                continue;
            add_obj (HO_PORTAL, sf[n], CUR_NONE, sx[n], sy[n],
                    (ph_u8) (side == 1 || side == 2));
        } while (n);
    }

    {
        /* the stars on the screen: |x - ux| <= XOFFS / NUM_RADAR_SCREENS
         * as (x - ux + r) <= 2r unsigned */
        const ph_u16 *ri;
        ph_u16 cur0 = (ph_u16) (fs_base == star_table ? 1 : CUR_QUASI);
        ph_u8 no_portal = (ph_u8) (GET_GS2 (PORTAL_COUNTER) == 0);
        hs_p = near_list;           /* (the radar list's, in its order) */
        hs_n = near_n;
        hs_bx = (ph_u16) (ux - XOFFS / NUM_RADAR_SCREENS);
        hs_by = (ph_u16) (uy - YOFFS / NUM_RADAR_SCREENS);
        for (i = 0, n = hy_stars_in (); i < n; ++i)
        {
            const star64 *sd;
            ph_i16 x, y;
            ph_u16 cur;
            ri = near_list + hs_hit[i];
            sd = fs_base + *ri;
            x = (ph_i16) sd->x;
            y = (ph_i16) sd->y;
            cur = (ph_u16) (*ri + cur0);
            add_obj (HO_STAR, (ph_u8) (STAR_TYPE (sd->type) * 6
                    + STAR_COLOR (sd->type)), cur, x, y,
                    (ph_u8) (cur == g_uqm.cur_star && no_portal));
        }
    }
    process_encounters ();
}

/* --- collisions ---------------------------------------------------------- */

/* hyper.c hyper_collision */
static void hyper_collision (hy_obj *o, ph_i16 rx, ph_i16 ry)
{
    ph_u16 sd;
    ph_i16 dx, dy;

    if (GET_GS2 (PORTAL_COUNTER) != 0)
        return;
    /* (LOGX_TO_UNIVERSE (UNIVERSE_TO_LOGX (u)) == u over 0 .. 9999, and
     * Y the same: o->lx, o->ly are those of o->ux, o->uy; the star found
     * there stays the one while the object and the table do) */
    {
        ph_u8 k = (ph_u8) (o - g_hy.obj);
        fs_table ();
        if (obj_fbase[k] != fs_base)
        {
            obj_found[k] = fs_cur (fs_find (-1, o->ux, o->uy, 5, 5));
            obj_fbase[k] = fs_base;
        }
        sd = obj_found[k];
    }
    ph_velocity_get_current (&SHIP.vel, &dx, &dy);
    if (sd == g_uqm.cur_star || SHIP.appearing
            || !(dx || dy || (SHIP.status & (SS_LEFT | SS_RIGHT | SS_THRUST
            | SS_WEAPON | SS_SPECIAL))))
    {
        g_uqm.cur_star = sd;
        o->hit = 1;
    }
    else if ((g_uqm.activity & IN_BATTLE)
            && (g_uqm.autopilot_x == NO_AUTOPILOT
            || g_uqm.autopilot_y == NO_AUTOPILOT
            || (sd != CUR_NONE
            && g_uqm.autopilot_x == (ph_i16) (sd >= CUR_QUASI
                ? quasi_table[sd - CUR_QUASI].x : star_table[sd - 1].x)
            && g_uqm.autopilot_y == (ph_i16) (sd >= CUR_QUASI
                ? quasi_table[sd - CUR_QUASI].y : star_table[sd - 1].y))))
    {
        g_uqm.cur_star = sd;
        init_transition (rx, ry, HT_INTERPLANETARY);
    }
}

/* hyper.c arilou_space_collision */
static void arilou_space_collision (hy_obj *o, ph_i16 rx, ph_i16 ry)
{
    ph_u8 which = (ph_u8) GET_GS1 (ARILOU_SPACE_SIDE);
    if (which == 0 || which == 3)
    {
        if (g_hy.ship.defy)
            SET_GAME_STATE (ARILOU_SPACE_SIDE, which ^ 1);
        else
            init_transition (rx, ry, HT_ARILOU);
    }
    o->hit = 1;
}

/* hyper.c encounter_collision */
static void encounter_collision (ph_u8 k, ph_i16 rx, ph_i16 ry)
{
    ph_u8 j;
    if (!(g_uqm.activity & IN_BATTLE))
        return;
    init_transition (rx, ry, HT_ENCOUNTER);
    for (j = 0; j < g_uqm.n_enc; ++j)
        if (g_hy.globe[j].alive)
            g_hy.globe[j].nonsolid = 1;
    g_hy.globe[k].target = 1;
    ph_velocity_zero (&g_hy.globe[k].vel);
}

/* the flagship against the frame's elements, at its end point */
#ifdef __CC65__
#pragma bss-name (push, "BSS")      /* (its locals: LOWBSS is full) */
#endif
static void collisions (void)
{
    ph_u8 k, f, hx, hy, w, h;
    ph_u16 r;
    ph_i16 shx, shy, px, py;
    const hy_obj *o;
    const hy_globe *g;
    const enc64 *e;

    if (SHIP.nonsolid || SHIP.mode == HM_GONE)
        return;
    f = SHIP.frame;
    shx = fl4 (SHIP.rx);
    shy = fl4 (SHIP.ry);
    /* (an element is skipped when it is off the mask's box, by more than
     * its radius: mask_point, mask_circle would give 0.  The sums cast to
     * 16 bits, as the C64 has them) */
    hx = hy_mask_hx[f];
    hy = hy_mask_hy[f];
    w = hy_mask_w[f];
    h = hy_mask_h[f];
    for (k = 0, o = g_hy.obj; k < g_hy.n_obj && !SHIP.nonsolid; ++k, ++o)
    {
        px = (ph_i16) (hy_dlx (o->lx) - shx);
        py = (ph_i16) (hy_dly (o->ly) - shy);
        if (o->whole)
        {
            r = side >= 2 ? hy_quasi_rad[o->frame] : hy_star_rad[o->frame];
            if ((ph_u16) ((ph_u16) px + hx + r) >= (ph_u16) (w + r + r)
                    || (ph_u16) ((ph_u16) py + hy + r) >= (ph_u16) (h + r + r)
                    || !mask_circle (f, px, py, (ph_u8) r))
                continue;
        }
        else if ((ph_u16) ((ph_u16) px + hx) >= w
                || (ph_u16) ((ph_u16) py + hy) >= h
                || !mask_point (f, px, py))
            continue;
        if (o->kind == HO_PORTAL)
            arilou_space_collision ((hy_obj *) o,
                    (ph_i16) (o->lx - g_uqm.log_x - SHIP.rx),
                    (ph_i16) (o->ly - g_uqm.log_y - SHIP.ry));
        else
            hyper_collision ((hy_obj *) o,
                    (ph_i16) (o->lx - g_uqm.log_x - SHIP.rx),
                    (ph_i16) (o->ly - g_uqm.log_y - SHIP.ry));
    }
    for (k = 0, g = g_hy.globe, e = g_uqm.enc;
            k < g_uqm.n_enc && !SHIP.nonsolid; ++k, ++g, ++e)
    {
        if (!g->alive || g->nonsolid)
            continue;
        px = (ph_i16) (hy_dlx (e->log_x) - shx);
        py = (ph_i16) (hy_dly (e->log_y) - shy);
        if ((ph_u16) ((ph_u16) px + hx) < w
                && (ph_u16) ((ph_u16) py + hy) < h
                && mask_point (f, px, py))
            encounter_collision (k, (ph_i16) (e->log_x - g_uqm.log_x - SHIP.rx),
                    (ph_i16) (e->log_y - g_uqm.log_y - SHIP.ry));
    }
}
#ifdef __CC65__
#pragma bss-name (pop)
#endif

/* --- the frame ----------------------------------------------------------- */

void hy_enter (void)
{

    memset (&g_hy, 0, sizeof g_hy);
    scan_x = 0x7FFF;                /* (radar_scan: the list is gone) */
    init_sis ();
    g_uqm.activity = IN_HYPERSPACE | IN_BATTLE;
    SetGameClockRate (HYPERSPACE_CLOCK_RATE);
    g_hy.ux = (ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x);
    g_hy.uy = (ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y);

    if (g_uqm.hyper_entry == HYPER_RESUME)
    {
        SHIP.mode = HM_FLY;
        SHIP.facing = SHIP.frame = g_uqm.hy_facing;
        SHIP.status = g_uqm.hy_status;
        SHIP.turn_wait = g_uqm.hy_turn_wait;
        SHIP.thrust_wait = g_uqm.hy_thrust_wait;
        SHIP.special_counter = g_uqm.hy_special;
        SHIP.rx = g_uqm.hy_rx;
        SHIP.ry = g_uqm.hy_ry;
        SHIP.vel = g_uqm.velocity;
        g_hy.cur_was = (ph_u8) (g_uqm.hy_flags & HF_CUR_WAS);
        g_hy.cur_hit = (ph_u8) (g_uqm.hy_flags & HF_CUR_HIT);
        g_hy.portal_was = (ph_u8) (g_uqm.hy_flags & HF_PORTAL_WAS);
        g_hy.portal_hit = (ph_u8) (g_uqm.hy_flags & HF_PORTAL_HIT);
    }
    else
    {
        /* LoadHyperspace */
        g_uqm.hyper_dx = g_uqm.hyper_dy = g_uqm.hyper_extra = 0;
        g_uqm.fuel_ticks = 1;
        if (GET_GS1 (ARILOU_SPACE_SIDE) > 1)
        {
            SET_GAME_STATE (USED_BROADCASTER, 0);
            SET_GAME_STATE (BROADCASTER_RESPONSE, 0);
        }
        /* the flagship's spawn (ship.c spawn_ship) */
        SHIP.facing = g_uqm.ship_facing ? (ph_u8) (g_uqm.ship_facing - 1) : 0;
        SHIP.frame = SHIP.facing;
        SHIP.mode = HM_FLY;
        SHIP.appearing = 1;
        ph_velocity_zero (&SHIP.vel);
    }
}

ph_u16 hy_return (void)
{
    ph_u16 cur = CUR_NONE;

    if (g_uqm.activity & START_ENCOUNTER)
    {
        if (g_uqm.n_enc && GET_GS1 (ARILOU_SPACE_SIDE) <= 1)
            hy_encounter_done (LONIBBLE (g_uqm.enc[0].index), 0);
    }
    else if (g_uqm.activity & START_INTERPLANETARY)
    {
        if (g_uqm.cur_star == CUR_NONE)
            g_uqm.cur_star = hy_find_star (
                    (ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x),
                    (ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y), 1, 1);
        cur = g_uqm.cur_star;
    }
    g_uqm.hyper_entry = HYPER_APPEAR;
    hy_enter ();
    return cur;
}

void hy_save (void)
{
    g_uqm.hy_facing = SHIP.facing;
    g_uqm.hy_status = SHIP.status;
    g_uqm.hy_turn_wait = SHIP.turn_wait;
    g_uqm.hy_thrust_wait = SHIP.thrust_wait;
    g_uqm.hy_special = SHIP.special_counter;
    g_uqm.hy_rx = (ph_s8) SHIP.rx;
    g_uqm.hy_ry = (ph_s8) SHIP.ry;
    g_uqm.velocity = SHIP.vel;
    g_uqm.hy_flags = (ph_u8) ((g_hy.cur_was ? HF_CUR_WAS : 0)
            | (g_hy.cur_hit ? HF_CUR_HIT : 0)
            | (g_hy.portal_was ? HF_PORTAL_WAS : 0)
            | (g_hy.portal_hit ? HF_PORTAL_HIT : 0));
    g_uqm.hyper_entry = HYPER_RESUME;
}

ph_u8 hy_step (ph_u8 input)
{
    ph_u8 day = g_uqm.day_index, k;

    g_hy.events = 0;
    SHIP.input = input;
    PROF_START ();

    /* on_battle_frame */
    GameClockTick ();
    while (g_uqm.hyper_checks)
    {
        --g_uqm.hyper_checks;
        check_hyperspace_encounter ();
    }
    if (g_uqm.day_index != day)
        g_hy.events |= HE_DAY;
    check_arilou_gate ();
    side = (ph_u8) GET_GS1 (ARILOU_SPACE_SIDE);
    PROF_LAP (0);
    seed_universe ();
    PROF_LAP (1);

    /* PreProcess: the deaths of the last frame's elements */
    if (g_hy.cur_was && !g_hy.cur_hit && (g_uqm.activity & IN_BATTLE))
        g_uqm.cur_star = CUR_NONE;                      /* hyper_death */
    if (g_hy.portal_was && (!g_hy.portal_hit
            || GET_GS1 (ARILOU_SPACE_COUNTER) == 0))
        SET_GAME_STATE (ARILOU_SPACE_SIDE,               /* arilou_space_death */
                GET_GS1 (ARILOU_SPACE_SIDE) <= 1 ? 0 : 3);
    side = (ph_u8) GET_GS1 (ARILOU_SPACE_SIDE);
    globes_pre ();
    PROF_LAP (2);
    ship_pre ();
    PROF_LAP (3);
    collisions ();
    PROF_LAP (4);
    side = (ph_u8) GET_GS1 (ARILOU_SPACE_SIDE);

    calc_view ();
    ship_post ();

    /* the elements whose deaths the next frame sees */
    g_hy.cur_was = g_hy.cur_hit = g_hy.portal_was = g_hy.portal_hit = 0;
    for (k = 0; k < g_hy.n_obj; ++k)
    {
        const hy_obj *o = &g_hy.obj[k];
        if (!o->whole)
            continue;
        if (o->kind == HO_STAR)
        {
            g_hy.cur_was = 1;
            g_hy.cur_hit = o->hit;
        }
        else
        {
            g_hy.portal_was = 1;
            g_hy.portal_hit = o->hit;
        }
    }
    SHIP.appearing = 0;
    SHIP.defy = 0;
    ++g_hy.frame;
    PROF_LAP (5);
    return g_hy.events;
}

/* --- the checksum ------------------------------------------------------- */

#if !defined(__CC65__) || defined(HY_RCHK)  /* the checks only */
static ph_u16 ck;

static void ck16 (ph_u16 v)
{
    ck = (ph_u16) (((ck << 1) | (ck >> 15)) ^ v);
}

static void ck32 (ph_u32 v)
{
    ck16 ((ph_u16) v);
    ck16 ((ph_u16) (v >> 16));
}

static void ckvel (const ph_velocity *v)
{
    ck16 ((ph_u16) v->vector_w);
    ck16 ((ph_u16) v->vector_h);
    ck16 ((ph_u16) v->fract_w);
    ck16 ((ph_u16) v->fract_h);
    ck16 (v->error_w);
    ck16 (v->error_h);
}

ph_u16 hy_checksum (void)
{
    ph_u8 k;

    ck = 0;
    ck32 ((ph_u32) g_uqm.log_x);
    ck32 ((ph_u32) g_uqm.log_y);
    ck32 (g_uqm.fuel);
    ck32 (g_uqm.seed);
    ck16 (g_uqm.cur_star);
    ck16 (g_uqm.activity);
    ck16 ((ph_u16) g_uqm.tick_count);
    ck16 ((ph_u16) (g_uqm.day_index | (g_uqm.month_index << 8)));
    ck16 ((ph_u16) (g_uqm.fuel_ticks | (g_uqm.n_enc << 8)));
    ck16 (g_uqm.hyper_dx);
    ck16 (g_uqm.hyper_dy);
    ck16 (g_uqm.hyper_extra);
    ck16 ((ph_u16) g_uqm.autopilot_x);
    ck16 ((ph_u16) g_uqm.autopilot_y);
    ck16 ((ph_u16) (GET_GS1 (ARILOU_SPACE_SIDE)
            | (GET_GS1 (ARILOU_SPACE_COUNTER) << 4)
            | (GET_GS2 (PORTAL_COUNTER) << 8)));
    ck16 ((ph_u16) (SHIP.mode | (SHIP.facing << 4) | (SHIP.frame << 8)));
    ck16 ((ph_u16) (SHIP.status | (SHIP.turn_wait << 8)));
    ck16 ((ph_u16) (SHIP.thrust_wait | (SHIP.special_counter << 8)));
    ck16 ((ph_u16) (SHIP.nonsolid | (SHIP.leave << 4)));
    ck16 ((ph_u16) SHIP.rx);
    ck16 ((ph_u16) SHIP.ry);
    ckvel (&SHIP.vel);
    for (k = 0; k < g_uqm.n_enc; ++k)
    {
        const enc64 *e = &g_uqm.enc[k];
        const hy_globe *g = &g_hy.globe[k];
        ck32 ((ph_u32) e->log_x);
        ck32 ((ph_u32) e->log_y);
        ck16 ((ph_u16) e->transition_state);
        ck16 ((ph_u16) (e->type | (e->index << 8)));
        ck16 ((ph_u16) (g->alive | (g->frame << 1) | (g->death << 6)
                | (g->nonsolid << 7) | (g->shown << 8) | (g->target << 9)
                | (g->hit_points << 10)));
        ck16 ((ph_u16) (g->turn_wait | (g->thrust_wait << 8)));
        ckvel (&g->vel);
    }
    for (k = 0; k < g_hy.n_obj; ++k)
        ck16 ((ph_u16) (g_hy.obj[k].frame | (g_hy.obj[k].hit << 8)
                | (g_hy.obj[k].whole << 9)));
    {
        /* the radar's stars of FindStar's window (the list may hold more:
         * radar_scan) */
        ph_u8 n = 0;
        for (k = 0; k < g_hy.n_radar; ++k)
        {
            const star64 *sd = fs_base + g_hy.radar[k];
            if ((ph_u16) ((ph_i16) sd->x - g_hy.ux + XOFFS) <= 2 * XOFFS
                    && (ph_u16) ((ph_i16) sd->y - g_hy.uy + YOFFS)
                        <= 2 * YOFFS)
                ++n;
        }
        ck16 (n);
    }
    return ck;
}
#endif
