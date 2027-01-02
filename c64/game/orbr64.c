/*
 *  orbr64.c - the ORBIT program's screen (orbr64.h).
 *
 *  Strict C89.
 */

#include <string.h>

/* the text is ASCII (the tiny font's) */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "orbr64.h"
#include "bitmap64.h"
#include "text64.h"
#include "elemcol64.h"
#include "side64.h"

#define WIN_X1 (SSR_X0 + SSR_W)

#ifdef OR_GLOW
/* the shield glow (UQM plangen.c CreateShieldMask, SetShieldThrobEffect):
 * red around the turning planet in the bitmap's cells no text took
 * (data/halo64.h, tools/mkhalo.py); orbtick_c64.s throbs their colour
 * (the screen's cells: orb_glow_lo/hi, orb_glow_n of them) */
#define HALO64_DATA
#include "data/halo64.h"
ph_u8 orb_glow_n;
ph_u8 orb_glow_lo[HALO_N], orb_glow_hi[HALO_N];

static void
orbr_halo (void)
{
    const ph_u8 *b = halo_bits;
    ph_u8 k, i, n = 0;
    ph_u16 c;
    ph_u8 *p;

    for (k = 0; k < HALO_N; ++k, b += 8)
    {
        c = halo_cell[k];
        if (bm_prio[c])
            continue;
        p = BM_BITMAP + (c << 3);
        for (i = 0; i < 8; ++i)
            p[i] |= b[i];
        p = BM_SCREEN + c;
        *p = C_RED << 4 | C_BLACK;
        orb_glow_lo[n] = (ph_u8) (ph_u16) p;
        orb_glow_hi[n++] = (ph_u8) ((ph_u16) p >> 8);
    }
    orb_glow_n = n;
}
#endif

static char *
put_u32 (char *p, ph_u32 v)
{
    char d[10];
    ph_u8 n = 0;

    do
    {
        d[n++] = (char) ('0' + (ph_u8) (v % 10));
        v /= 10;
    } while (v);
    while (n)
        *p++ = d[--n];
    *p = 0;
    return p;
}

/* MakeScanValue: val / 100 with 1 or 2 decimals, then extra */
static void
scan_value (char *p, ph_u32 val, const char *extra)
{
    p = put_u32 (p, val / 100);
    *p++ = '.';
    if (val >= 10 * 100)
        *p++ = (char) ('0' + (ph_u8) (val / 10 % 10));
    else
    {
        *p++ = (char) ('0' + (ph_u8) (val % 100 / 10));
        *p++ = (char) ('0' + (ph_u8) (val % 10));
    }
    strcpy (p, extra);
}

static void
class_value (char *p, ph_u16 v)
{
    strcpy (p, "Class ");
    put_u32 (p + 6, (ph_u32) v + 1);
}

/* the report: two columns of 5 beside the planet (x 90 .. 159, y 2 ..
 * 67: orbsph64.h ORB_SPR_X), its name under it; the counts under the
 * scan menu (the map's room) */
#define REP_L   (SSR_X0 + 5)
#define REP_R   (SSR_X0 + 163)
#define REP_Y   8
#define REP_DY  12
#define REP_NAME_Y 72
#define REP_CNT_Y  133
#define REP_CNT_DY 11

static void
rep_line (ph_i16 x, ph_u8 y, const char *title, const char *value)
{
    ph_i16 tx;

    tx = bm_text (x, y, title, C_LTGREEN, PRIO_WORLD);
    bm_text (tx, y, value, C_WHITE, PRIO_WORLD);
}
#define REP_ROW(r) ((ph_u8) (REP_Y + (r) * REP_DY))

static void
window_clear (void)
{
    bm_clear_cells (0, 0, SSR_PANEL_X >> 3, BM_HEIGHT >> 3, C_WHITE,
            C_BLACK);
    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
#ifdef OR_GLOW
    orb_glow_n = 0;
#endif
}

void
orbr_init (ph_u8 planet)
{
    bm_init ();
    ip_panel (planet);
}

static ph_u8 counts[3];

void
orbr_count (sys_desc *world)
{
    /* (TFB_Random's seed kept, as the report changes nothing) */
    ph_u32 seed = g_uqm.seed;

    if (!g_sys.info.plan)
        return;                     /* not a world (orbr_report: none) */
    counts[0] = g_sys.gen->minerals (world, 0xFF);
    counts[1] = g_sys.gen->energy (world, 0xFF);
    counts[2] = g_sys.gen->life (world, 0xFF);
    g_uqm.seed = seed;
}

void
orbr_report (sys_desc *world)
{
    const sys_info *si = &g_sys.info;
    char buf[24];
    ph_u32 val;
    ph_u8 t = (ph_u8) (world->data_index & ~PLANET_SHIELDED);
    ph_i16 w;

    window_clear ();
    /* GetPlanetTitle (the named bodies: later) */
    if (t < NUMBER_OF_PLANET_TYPES)
    {
        const char *name = ip_world_names + ip_world_name_off[t];
        w = bm_text_width (name);
        bm_text (SSR_X0 + ((SSR_W - w) >> 1), REP_NAME_Y, name, C_YELLOW,
                PRIO_WORLD);
    }

    if (!si->plan)
        return;                     /* not a world: no scan */
    val = ((ph_u32) si->PlanetToSunDist * 100 + (EARTH_RADIUS >> 1))
            / EARTH_RADIUS;
    scan_value (buf, val, " a.u.");
    rep_line (REP_L, REP_ROW (0), "Orbit: ", buf);
    if (si->AtmoDensity == GAS_GIANT_ATMOSPHERE)
        strcpy (buf, "Super Thick");
    else if (si->AtmoDensity == 0)
        strcpy (buf, "Vacuum");
    else
        scan_value (buf, ((ph_u32) si->AtmoDensity * 100
                + (EARTH_ATMOSPHERE >> 1)) / EARTH_ATMOSPHERE, " atm");
    rep_line (REP_L, REP_ROW (1), "Atmo: ", buf);
    if (si->SurfaceTemperature < 0)
    {
        buf[0] = '-';
        put_u32 (buf + 1, (ph_u32) -si->SurfaceTemperature);
    }
    else
        put_u32 (buf, (ph_u32) si->SurfaceTemperature);
    strcat (buf, " c");
    rep_line (REP_L, REP_ROW (2), "Temp: ", buf);
    if (si->AtmoDensity == 0)
        strcpy (buf, "None");
    else
        class_value (buf, si->Weather);
    rep_line (REP_L, REP_ROW (3), "Weather: ", buf);
    if (PLANSIZE (si->plan->type) == GAS_GIANT)
        strcpy (buf, "None");
    else
        class_value (buf, si->Tectonics);
    rep_line (REP_L, REP_ROW (4), "Tectonics: ", buf);

    val = (ph_u32) si->PlanetRadius * si->PlanetRadius * si->PlanetRadius
            / 100 * si->PlanetDensity;
    val = (val + ((100uL * 100) >> 1)) / (100uL * 100);
    scan_value (buf, val ? val : 1, " e.s.");
    rep_line (REP_R, REP_ROW (0), "Mass: ", buf);
    scan_value (buf, si->PlanetRadius, " e.s.");
    rep_line (REP_R, REP_ROW (1), "Radius: ", buf);
    scan_value (buf, si->SurfaceGravity ? si->SurfaceGravity : 1, " g.");
    rep_line (REP_R, REP_ROW (2), "Gravity: ", buf);
    scan_value (buf, (ph_u32) si->RotationPeriod * 10 / 24, " days");
    rep_line (REP_R, REP_ROW (3), "Day: ", buf);
    put_u32 (buf, (ph_u32) (si->AxialTilt < 0 ? -si->AxialTilt
            : si->AxialTilt));
    rep_line (REP_R, REP_ROW (4), "Tilt: ", buf);

    /* the scans: how many nodes of each kind (orbr_count's; the maps:
     * the lander) */
    put_u32 (buf, counts[0]);
    rep_line (REP_L, REP_CNT_Y, "Minerals: ", buf);
    put_u32 (buf, counts[1]);
    rep_line (REP_L, REP_CNT_Y + REP_CNT_DY, "Energy: ", buf);
    put_u32 (buf, counts[2]);
    rep_line (REP_L, REP_CNT_Y + 2 * REP_CNT_DY, "Life: ", buf);
#ifdef OR_GLOW
    if (world->data_index & PLANET_SHIELDED)
        orbr_halo ();               /* (after the text: its cells kept) */
#endif
}

/* --- the scans ---------------------------------------------------------- */

#define MENU_Y  112                 /* the menu's text: cell row 14    */
#define MAP_X0  SSR_X0              /* the map: MAP_WIDTH (the window's */
#define MAP_Y0  (BM_HEIGHT - MAP_HEIGHT)    /* width) x MAP_HEIGHT     */
#define MAP_ROW ((MAP_Y0 - 1) >> 3) /* the first cell row it clears    */

static const char *const menu_item[ORBR_ITEMS] =
{
    "Mineral", "Energy", "Bio", "Land", "Leave"
};

/* the tints of the sweep and the empty map (scan.c's tintColors) */
static const ph_u8 scan_tint[NUM_SCAN_TYPES] =
{
    C_BROWN, C_RED, C_GREEN
};

/* the mineral nodes' colours by the element's category (COMMON ..
 * EXOTIC: elemcol64.h, the cargo menu's and the lander's) */
static const ph_u8 cat_color[NUM_ELEMENT_CATEGORIES] = ELEMENT_COLORS;

void
orbr_menu (ph_u8 lit)
{
    ph_u8 i;
    ph_i16 x = MAP_X0 + 12;

    bm_clear_cells (0, MENU_Y >> 3, SSR_PANEL_X >> 3, 1, C_WHITE, C_BLACK);
    for (i = 0; i < ORBR_ITEMS; ++i)
        x = (ph_i16) (bm_text (x, MENU_Y, menu_item[i],
                i == lit ? C_YELLOW : C_DGREY, PRIO_WORLD) + 16);
}

/* map row y's pixels XORed (the sweep's line; -2: the map's top edge) */
static void
map_row_xor (ph_s8 y)
{
    ph_u16 sy = (ph_u16) (MAP_Y0 + y);
    ph_u8 *p = BM_BITMAP + (sy >> 3) * 320 + (sy & 7);
    ph_u8 c;

    /* x 3..244: cell 0's 5 right pixels, cells 1..29, cell 30's 5 left */
    *p ^= 0x1F;
    for (c = 1, p += 8; c < 30; ++c, p += 8)
        *p ^= 0xFF;
    *p ^= 0xF8;
}

/* node k on the map, as its scan's dot (a deposit by its size) */
static void
node (ph_u8 k)
{
    ph_i16 x = (ph_i16) (MAP_X0 + side_x[k]), y = (ph_i16) (MAP_Y0 + side_y[k]);
    ph_u8 scan = SIDE_SCAN (k), fg, r, i, j;

    if (scan == MINERAL_SCAN)
    {
        fg = cat_color[plan_elem_cat[side_type[k]] & 7];
        r = (ph_u8) (side_size[k] + 1);     /* 1..3: 2x2 .. 4x4 */
        for (j = 0; j <= r; ++j)
            for (i = 0; i <= r; ++i)
                bm_plot ((ph_i16) (x + i - (r >> 1)),
                        (ph_i16) (y + j - (r >> 1)));
    }
    else
    {
        /* energy, life: a plus */
        fg = scan == ENERGY_SCAN ? C_LTRED : C_LTGREEN;
        bm_plot (x, y);
        bm_plot ((ph_i16) (x - 1), y);
        bm_plot ((ph_i16) (x + 1), y);
        bm_plot (x, (ph_i16) (y - 1));
        bm_plot (x, (ph_i16) (y + 1));
    }
    bm_cell (x, y, fg, PRIO_STAR);
}

void
orbr_scan (const sys_desc *world, ph_u8 scan, ph_u8 (*wait) (void))
{
    ph_u8 y, k, at_once = (ph_u8) (wait ? 0 : 1);

    bm_clear_cells (0, MAP_ROW, SSR_PANEL_X >> 3,
            (ph_u8) (BM_ROWS - MAP_ROW), scan_tint[scan], C_BLACK);
    map_row_xor (-2);               /* (the map's edge, in the tint) */
    bm_clip (MAP_X0, MAP_Y0, MAP_X0 + MAP_WIDTH, BM_HEIGHT);
    if (world->data_index & PLANET_SHIELDED)
    {
        bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
        bm_text (MAP_X0 + 60, MAP_Y0 + 30, "Shielded: no scan", C_WHITE,
                PRIO_WORLD);
        return;
    }
    /* the sweep: line y, and the nodes on it come */
    for (y = 0; y < MAP_HEIGHT; ++y)
    {
        for (k = 0; k < side_n; ++k)
            if (side_y[k] == y && SIDE_SCAN (k) == scan)
                node (k);
        if (!at_once)
        {
            map_row_xor ((ph_s8) y);
            at_once = wait ();
            map_row_xor ((ph_s8) y);
        }
    }
    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
}

#ifndef OR_RCHK                     /* (the check: no landing) */
void
orbr_land_map (const sys_desc *world)
{
    ph_u8 k;

    bm_clear_cells (0, MAP_ROW, SSR_PANEL_X >> 3,
            (ph_u8) (BM_ROWS - MAP_ROW), C_DGREY, C_BLACK);
    map_row_xor (-2);
    (void) world;
    bm_clip (MAP_X0, MAP_Y0, MAP_X0 + MAP_WIDTH, BM_HEIGHT);
    for (k = 0; k < side_n; ++k)
        node (k);
    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
}

void
orbr_cursor (ph_u8 x, ph_u8 y)
{
    ph_i16 px = (ph_i16) (MAP_X0 + x), py = (ph_i16) (MAP_Y0 + y);

    bm_clip (MAP_X0, MAP_Y0, MAP_X0 + MAP_WIDTH, BM_HEIGHT);
    bm_xor_row ((ph_i16) (px - 3), py, 0xEE00);     /* 3, a gap, 3 */
    bm_xor_row (px, (ph_i16) (py - 3), 0x8000);
    bm_xor_row (px, (ph_i16) (py - 2), 0x8000);
    bm_xor_row (px, (ph_i16) (py + 2), 0x8000);
    bm_xor_row (px, (ph_i16) (py + 3), 0x8000);
    bm_clip (SSR_X0, 0, WIN_X1, BM_HEIGHT);
}
#endif

void
orbr_message (const char *l1, const char *l2, const char *l3)
{
    window_clear ();
    if (l1)
        bm_text (SSR_X0 + 20, 80, l1, C_YELLOW, PRIO_WORLD);
    if (l2)
        bm_text (SSR_X0 + 20, 94, l2, C_WHITE, PRIO_WORLD);
    if (l3)
        bm_text (SSR_X0 + 20, 108, l3, C_WHITE, PRIO_WORLD);
}
