/*
 *  sbovl64.c - the starbase's overlay of the COMM program (the file "sb"
 *  in COMM_SLOT, built by tools/mkcomm.py --sb): the outfit's and the
 *  shipyard's screens (outfit.c DoOutfit, DoInstallModule,
 *  ChangeFuelQuantity; shipyard.c DoShipyard, DoModifyShips) in COMM's
 *  text mode, on the rules of game/sb64.c.
 *
 *  Outfit: a menu (Fuel, Modules, Exit); the fuel bought and sold with
 *  up and down; the flagship's rows of slots (modules, drives, jets,
 *  landers) as two-letter cells, a cursor under the chosen one: fire
 *  sells the piece in it or, for an empty slot, offers the row's pieces
 *  (left and right: the modules) and fire buys.  Shipyard: the flagship
 *  and the 12 hangar places; fire on a ship: its crew hired (up) and
 *  dismissed (down), a ship left with none is sold; fire on an empty
 *  place: the allies' ships offered (left and right), fire buys one.
 *  RUN/STOP goes back a step.  The screen's small parts (sb_*):
 *  game/ovlui64.c, shared with the ship's menu's overlay "mn"
 *  (game/menuovl64.c).
 *
 *  C89 (cc65), built with game/commshim on the include path.  SB_HOST:
 *  the host's build for test_sbui.c (its screen, keys and frames).
 */

#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/sb64.h"
#include "game/res64.h"
#include "game/input64.h"
#include "game/music64.h"
#ifdef SB_HOST
#define SB_SFX(n) ((void) 0)
#else
#define SB_SFX(n) sfx_play (n)      /* (COMM's menu sounds) */
#endif

#define FLEET64_NAMES
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifdef SB_HOST
extern ph_u8 sb_host_vic[64], sb_host_screen[1000];
char *sb_ultoa (unsigned long v, char *s, int radix);
#define VIC sb_host_vic
#define SCR sb_host_screen
#define ultoa sb_ultoa
#else
extern volatile unsigned char frame_count;  /* irq_c64.s */
#endif

#define C_BLACK   0
#define C_WHITE   1
#define C_RED     2
#define C_CYAN    3
#define C_PURPLE  4
#define C_GREEN   5
#define C_YELLOW  7
#define C_ORANGE  8
#define C_LTRED  10
#define C_GREY   12
#define C_LTGREEN 13
#define C_LTBLUE 14
#define C_LTGREY 15

#ifndef SB_HOST
#define VIC ((volatile ph_u8 *) 0xD000)
#define SCR ((ph_u8 *) COMM_SCREEN)
#endif

static const char *const piece_name[EMPTY_SLOT] =
{
    "Planet Lander", "Fusion Thruster", "Turning Jets", "Crew Pod",
    "Storage Bay", "Fuel Tank", "Hi-Eff Fuel System", "Dynamo Unit",
    "Shiva Furnace", "Ion-Bolt Gun", "Fusion Blaster", "Hellbore Cannon",
    "Tracking System", "Point Defense", "Bomb Part", "Bomb Part",
    "Bomb Part", "Bomb Part", "Bomb Part", "Bomb Part"
};
static const char piece_abbr[EMPTY_SLOT * 2 + 1] =
    "LATHJTCPSBFTHFDYSFIBFBHCTSPDBMBMBMBMBMBM";
static const ph_u8 piece_color[EMPTY_SLOT] =
{
    C_LTGREEN, C_LTGREY, C_LTGREY, C_GREEN, C_ORANGE, C_RED, C_LTRED,
    C_YELLOW, C_ORANGE, C_LTRED, C_LTRED, C_LTRED, C_CYAN, C_LTBLUE,
    C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE
};
static const char *const row_name[SB_ROWS] =
{
    "Drives", "Jets", "Modules", "Landers"
};
static const ph_u8 row_y[SB_ROWS] = { 8, 10, 6, 12 };

#define INFO_Y 15
#define MSG_Y  16

static char buf[16];

/* --- the screen ---------------------------------------------------- */

void sb_frames (ph_u8 n);
void sb_num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 col);
void sb_message (const char *s);
void sb_help (const char *a, const char *b);
void sb_screen (const char *t);
ph_u8 sb_key (void);
extern ph_u8 sb_msg_y;

/* the 10 columns before x */
static void clear_span (ph_u8 x, ph_u8 y)
{
    ph_u8 i;

    for (i = 0; i < 10; ++i)
        comm_put ((ph_u8) (x - 10 + i), y, ' ', C_BLACK);
}

/* "a/b" right-aligned, its last character at x - 1 */
static void ratio (ph_u8 x, ph_u8 y, ph_u32 a, ph_u32 b, ph_u8 col)
{
    char *p;

    ultoa (a, buf, 10);
    p = buf + strlen (buf);
    *p++ = '/';
    ultoa (b, p, 10);
    clear_span (x, y);
    comm_print ((ph_u8) (x - strlen (buf)), y, buf, col);
}

static void refused (ph_u8 r)
{
    static const char *const why[] =
    {
        0, "Not enough RU", "No room", "The crew pod is manned",
        "The tank holds fuel", "The bay holds cargo", "Nothing there",
        "Part of the bomb"
    };
    SB_SFX (SFX_NO);
    sb_message (why[r]);
}

/* --- outfit --------------------------------------------------------- */

static void outfit_stats (void)
{
    comm_print (1, 2, "RU", C_GREY);
    clear_span (14, 2);
    sb_num (4, 2, g_uqm.res_units, C_WHITE);
    comm_print (20, 2, "Fuel", C_GREY);
    ratio (39, 2, g_uqm.fuel / FUEL_TANK_SCALE,
            sis_fuel_cap () / FUEL_TANK_SCALE, C_WHITE);
    comm_print (1, 3, "Crew", C_GREY);
    ratio (16, 3, g_uqm.crew_enlisted, sis_crew_cap (), C_WHITE);
    comm_print (20, 3, "Cargo", C_GREY);
    ratio (39, 3, g_uqm.element_mass, sis_bay_cap (), C_WHITE);
}

static void cell (ph_u8 row, ph_u8 slot)
{
    ph_u8 p = sb_piece (row, slot), x = (ph_u8) (8 + 2 * slot),
            y = row_y[row];

    if (p < EMPTY_SLOT)
    {
        /* reversed: the screen code's bit 7 */
        comm_put (x, y, (ph_u8) piece_abbr[2 * p], piece_color[p]);
        comm_put ((ph_u8) (x + 1), y, (ph_u8) piece_abbr[2 * p + 1],
                piece_color[p]);
        SCR[(ph_u16) y * 40 + x] |= 0x80;
        SCR[(ph_u16) y * 40 + x + 1] |= 0x80;
    }
    else
    {
        comm_put (x, y, '.', C_GREY);
        comm_put ((ph_u8) (x + 1), y, '.', C_GREY);
    }
}

static void blueprint (void)
{
    ph_u8 r, s;

    for (r = 0; r < SB_ROWS; ++r)
    {
        comm_print (0, row_y[r], row_name[r], C_LTGREY);
        for (s = 0; s < sb_slots (r); ++s)
            cell (r, s);
    }
}

static void cursor (ph_u8 row, ph_u8 slot, ph_u8 on)
{
    ph_u8 x = (ph_u8) (8 + 2 * slot), y = (ph_u8) (row_y[row] + 1);

    comm_put (x, y, on ? '^' : ' ', C_WHITE);
    comm_put ((ph_u8) (x + 1), y, on ? '^' : ' ', C_WHITE);
}

static void info_piece (ph_u8 p, const char *what)
{
    comm_clear (INFO_Y, INFO_Y);
    if (p >= EMPTY_SLOT)
    {
        comm_print (1, INFO_Y, "Empty", C_GREY);
        return;
    }
    comm_print (1, INFO_Y, piece_name[p], piece_color[p]);
    if (p < NUM_PURCHASE_MODULES)
    {
        comm_print (22, INFO_Y, what, C_GREY);
        sb_num ((ph_u8) (23 + strlen (what)), INFO_Y, sb_cost (p), C_WHITE);
    }
}

static void outfit_screen (void)
{
    sb_screen ("Outfit Starship");
    outfit_stats ();
    comm_rule (4);
    blueprint ();
    comm_rule (14);
}

static void fuel_mode (void)
{
    ph_u8 j, r;

    sb_help ("Up: buy fuel   Down: sell fuel", "Fire: done");
    comm_clear (INFO_Y, INFO_Y);
    comm_print (1, INFO_Y, "Fuel costs", C_GREY);
    sb_num (12, INFO_Y, g_uqm.fuel_cost, C_WHITE);
    comm_print (16, INFO_Y, "RU a unit", C_GREY);
    for (;;)
    {
        j = sb_key ();
        if (j & (IN_FIRE | IN_BACK))
            break;
        r = SB_OK;
        if (j & IN_UP)
            r = sb_fuel (1);
        else if (j & IN_DOWN)
            r = sb_fuel (-1);
        if (r != SB_OK)
            refused (r);
        else
            sb_message (0);
        outfit_stats ();
    }
    comm_clear (INFO_Y, INFO_Y);
    sb_message (0);
}

/* the piece to buy for an empty slot: fire buys, back gives up */
static void pick (ph_u8 row, ph_u8 slot)
{
    ph_u8 p = sb_first (row), j, r;

    sb_help ("Left/Right: choose   Fire: buy", "RUN/STOP: back");
    for (;;)
    {
        info_piece (p, "costs");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_install (row, slot, p);
            if (r == SB_OK)
            {
                sb_message (0);
                break;
            }
            refused (r);
        }
        else if (row == SB_MODULE && (j & (IN_LEFT | IN_RIGHT)))
            p = sb_next (slot, p, (ph_s8) (j & IN_LEFT ? -1 : 1));
    }
}

static void modules_mode (void)
{
    ph_u8 bomb = sb_locked (SB_MODULE, 0), row = SB_MODULE, slot, j, r,
            first;

    slot = first = (ph_u8) (bomb ? NUM_BOMB_MODULES : 0);
    for (;;)
    {
        sb_help ("Arrows: choose a slot   Fire: sell/buy", "RUN/STOP: done");
        cursor (row, slot, 1);
        info_piece (sb_piece (row, slot), "sells for");
        j = sb_key ();
        cursor (row, slot, 0);
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (sb_piece (row, slot) < EMPTY_SLOT)
            {
                r = sb_remove (row, slot);
                if (r != SB_OK)
                    refused (r);
                else
                    sb_message (0);
            }
            else
            {
                cursor (row, slot, 1);
                pick (row, slot);
                cursor (row, slot, 0);
            }
            cell (row, slot);
            if (row == SB_LANDER)
                for (j = 0; j < MAX_LANDERS; ++j)
                    cell (SB_LANDER, j);
            outfit_stats ();
        }
        else if (j & (IN_UP | IN_DOWN))
        {
            /* the rows in UQM's order: drives, jets, modules, landers */
            do
                row = (ph_u8) ((row + (j & IN_UP ? SB_ROWS - 1 : 1))
                        % SB_ROWS);
            while (bomb && row == SB_LANDER);
            slot = first = (ph_u8) (bomb && row == SB_MODULE
                    ? NUM_BOMB_MODULES : 0);
        }
        else if (j & IN_LEFT)
            slot = (ph_u8) (slot == first ? sb_slots (row) - 1 : slot - 1);
        else if (j & IN_RIGHT)
            slot = (ph_u8) (slot + 1 == sb_slots (row) ? first : slot + 1);
    }
    comm_clear (INFO_Y, INFO_Y);
    sb_message (0);
}

static void outfit (void)
{
    static const char *const item[3] = { "Fuel", "Modules", "Exit" };
    static const ph_u8 item_x[3] = { 9, 17, 28 };
    ph_u8 m = 0, i, j;

    sb_fuel_round ();
    outfit_screen ();
    VIC[0x11] = 0x1B;
    for (;;)
    {
        for (i = 0; i < 3; ++i)
            comm_print (item_x[i], 18, item[i], i == m ? C_YELLOW : C_GREY);
        sb_help ("Arrows: choose   Fire: select", "RUN/STOP: leave");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (m == 2)
                break;
            if (m == 0)
                fuel_mode ();
            else
                modules_mode ();
        }
        else if (j & (IN_LEFT | IN_UP))
            m = (ph_u8) (m ? m - 1 : 2);
        else if (j & (IN_RIGHT | IN_DOWN))
            m = (ph_u8) (m == 2 ? 0 : m + 1);
    }
    comm_wait_release ();
}

/* --- the shipyard --------------------------------------------------- */

#define HANGAR_Y 6
#define SIS_Y    4

static ph_u8 line_y (ph_u8 which)
{
    return (ph_u8) (which == SB_SIS ? SIS_Y : HANGAR_Y + which);
}

static void ship_line (ph_u8 which, ph_u8 sel)
{
    ph_u8 y = line_y (which), col = sel ? C_YELLOW : C_LTGREY, race;

    comm_clear (y, y);
    comm_put (0, y, sel ? '>' : ' ', C_WHITE);
    if (which == SB_SIS)
    {
        comm_print (2, y, "Flagship", col);
        comm_print (22, y, "crew", C_GREY);
        ratio (37, y, g_uqm.crew_enlisted, sis_crew_cap (), col);
        return;
    }
    sb_num ((ph_u8) (which < 9 ? 3 : 2), y, (ph_u32) (which + 1), C_GREY);
    if (which >= g_uqm.n_escorts)
    {
        comm_print (5, y, "- empty -", sel ? C_YELLOW : C_GREY);
        return;
    }
    race = ESC_RACE (which);
    comm_print (5, y, fleet_name[race], col);
    comm_print (22, y, "crew", C_GREY);
    ratio (37, y, ESC_CREW (which), sb_ship_crew (race), col);
}

static void yard_stats (void)
{
    comm_clear (2, 2);
    comm_print (1, 2, "RU", C_GREY);
    sb_num (4, 2, g_uqm.res_units, C_WHITE);
    comm_print (20, 2, "Crew costs", C_GREY);
    sb_num (31, 2, g_uqm.crew_cost, C_WHITE);
    comm_print (34, 2, "RU", C_GREY);
}

static void crew_mode (ph_u8 which)
{
    ph_u8 j, r;

    sb_help ("Up: hire crew   Down: dismiss", "Fire: done");
    for (;;)
    {
        j = sb_key ();
        if (j & (IN_FIRE | IN_BACK))
            break;
        r = SB_OK;
        if (j & IN_UP)
            r = sb_crew (which, 1);
        else if (j & IN_DOWN)
            r = sb_crew (which, -1);
        if (r != SB_OK)
            refused (r);
        else
            sb_message (0);
        ship_line (which, 1);
        yard_stats ();
    }
    sb_message (0);
    if (which != SB_SIS)
        sb_crew_done (which);       /* (none left: sold) */
}

static void buy_mode (void)
{
    ph_u8 n = sb_n_allied (), k = 0, j, r, race;

    if (!n)
    {
        sb_message ("No allies to build ships");
        return;
    }
    sb_help ("Left/Right: choose   Fire: buy", "RUN/STOP: back");
    for (;;)
    {
        race = sb_allied (k);
        comm_clear (19, 19);
        comm_print (1, 19, fleet_name[race], fleet_color[race]);
        comm_print (16, 19, "costs", C_GREY);
        sb_num (22, 19, sb_ship_price (race), C_WHITE);
        comm_print (28, 19, "RU", C_GREY);
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_buy (race);
            if (r == SB_OK)
            {
                sb_message (0);
                break;
            }
            refused (r);
        }
        else if (j & (IN_LEFT | IN_UP))
            k = (ph_u8) (k ? k - 1 : n - 1);
        else if (j & (IN_RIGHT | IN_DOWN))
            k = (ph_u8) (k + 1 == n ? 0 : k + 1);
    }
    comm_clear (19, 19);
}

static void yard_screen (ph_u8 sel)
{
    ph_u8 i;

    sb_screen ("Shipyard");
    yard_stats ();
    ship_line (SB_SIS, sel == SB_SIS);
    comm_rule (5);
    for (i = 0; i < SB_HANGAR; ++i)
        ship_line (i, sel == i);
    comm_rule (18);
}

static void shipyard (void)
{
    ph_u8 sel = SB_SIS, j;

    yard_screen (sel);
    VIC[0x11] = 0x1B;
    for (;;)
    {
        sb_help ("Up/Down: choose   Fire: crew or buy", "RUN/STOP: leave");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (sel == SB_SIS || sel < g_uqm.n_escorts)
                crew_mode (sel);
            else
                buy_mode ();
            for (j = 0; j < SB_HANGAR; ++j)
                ship_line (j, j == sel);
            ship_line (SB_SIS, sel == SB_SIS);
            yard_stats ();
            continue;
        }
        ship_line (sel, 0);
        if (j & IN_UP)
            sel = (ph_u8) (sel == SB_SIS ? SB_HANGAR - 1
                    : sel == 0 ? SB_SIS : sel - 1);
        else if (j & IN_DOWN)
            sel = (ph_u8) (sel == SB_SIS ? 0
                    : sel + 1 == SB_HANGAR ? SB_SIS : sel + 1);
        ship_line (sel, 1);
    }
    comm_wait_release ();
}

/* their tunes (C64FULLUQMPORT.md section 7.16; the host's test,
 * SB_HOST, has no sound) */
#ifdef SB_HOST
#define SB_TUNE(t)
#else
extern const unsigned char sb_outfit_tune[], sb_shipyard_tune[];
#define SB_TUNE(t) mus_start (t)
#endif

/* --- the starbase's menu (starbase.c DoStarBase) ---------------------- */

/* UQM's picture (ui/starbase-000.png) on the whole screen, the menu as
 * grey buttons on its left: the file "sbpic" (tools/mksbpic.py: three
 * streams, colour RAM, colours, bitmap; it ends at PIC_END, its trailer
 * their addresses and the background), loaded each time the menu comes
 * (the bitmap is COMM's portrait and phrase memory, the colours its
 * text screen); rows PIC_ROWS.. cleared (the RU's box) */
#ifdef SB_HOST
extern ph_u8 sb_host_bm[8000], sb_host_col[1000], sb_host_buf[];
ph_u8 sb_host_load (const char *name, ph_u8 *dst);
#define PIC_BM sb_host_bm
#define PIC_COL sb_host_col
#else
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
void __fastcall__ comm_unpack (void *dst, const void *src);
extern const unsigned char comm_sb_tune[];  /* commmus_c64.s */
#define PIC_BM ((ph_u8 *) 0xE000)
#define PIC_COL ((ph_u8 *) 0xD800)
#define PIC_END 0xFF40u             /* (COMM_TLOAD_END) */
#endif
#define PIC_ROWS 22
#define BOX_W 20                    /* the buttons: columns 0..19 */
#define BOX_ROW 12                  /* the first's top row; 2 rows each */
#define RU_ROW 23
extern ph_u8 sb_sel;                /* main_comm.c: the item chosen */

static const char *const base_item[5] =
{
    "STARBASE COMMANDER", "OUTFIT STARSHIP", "SHIPYARD",
    "SAVE OR LOAD GAME", "DEPART STARBASE"
};

/* the buttons' letters: 3 x 5 multicolour pixels, a row's pixels in its
 * bits 2..0 (left to right); space, A-Z, 0-9 */
static const ph_u8 font[37][5] =
{
    {0,0,0,0,0},
    {2,5,7,5,5}, {6,5,6,5,6}, {3,4,4,4,3}, {6,5,5,5,6}, {7,4,6,4,7},
    {7,4,6,4,4}, {3,4,5,5,3}, {5,5,7,5,5}, {7,2,2,2,7}, {1,1,1,5,2},
    {5,5,6,5,5}, {4,4,4,4,7}, {5,7,7,5,5}, {6,5,5,5,5}, {2,5,5,5,2},
    {6,5,6,4,4}, {2,5,5,6,3}, {6,5,6,5,5}, {3,4,2,1,6}, {7,2,2,2,2},
    {5,5,5,5,7}, {5,5,5,5,2}, {5,5,7,7,5}, {5,5,2,5,5}, {5,5,2,2,2},
    {7,1,2,4,7},
    {7,5,5,5,7}, {2,6,2,2,7}, {6,1,2,4,7}, {6,1,2,1,6}, {5,5,7,1,1},
    {7,4,6,1,6}, {3,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}, {7,5,7,1,6}
};
/* a letter's row as a cell's byte: its pixels %11 (the colour RAM: the
 * text), the others and the gap after them %01 (the button's grey) */
static const ph_u8 mc3[8] =
    { 0x55, 0x5D, 0x75, 0x7D, 0xD5, 0xDD, 0xF5, 0xFD };

static const ph_u8 *glyph (char c)
{
    if (c >= 'A' && c <= 'Z')
        return font[c - 'A' + 1];
    if (c >= '0' && c <= '9')
        return font[c - '0' + 27];
    return font[0];
}

/* a button: rows y, y + 1, columns 0 .. w - 1, the text s from column 1
 * in colour c (on the button's grey: a light line above, black below) */
static void box (ph_u8 y, ph_u8 w, const char *s, ph_u8 c)
{
    static ph_u8 x, l, *b;
    static const ph_u8 *g;
    static ph_u16 o;

    for (x = 0; x < w; ++x)
    {
        g = glyph (x && *s ? *s++ : ' ');
        b = PIC_BM + (ph_u16) y * 320 + x * 8;
        for (l = 0; l < 16; ++l)
            b[(l >> 3) * 320 + (l & 7)] = (ph_u8) (l == 0 || l >= 14 ? 0
                    : l == 1 ? 0xAA : l >= 6 && l <= 10 ? mc3[g[l - 6]]
                    : 0x55);
        o = (ph_u16) y * 40 + x;
        SCR[o] = SCR[o + 40] = (C_GREY << 4) | C_LTGREY;
        PIC_COL[o] = PIC_COL[o + 40] = c;
    }
}

/* an item's text colour: the chosen one's white */
static void item_colour (ph_u8 i, ph_u8 c)
{
    memset (PIC_COL + (BOX_ROW + 2 * i) * 40, c, BOX_W);
    memset (PIC_COL + (BOX_ROW + 2 * i + 1) * 40, c, BOX_W);
}

static void base_screen (void)
{
    static ph_u8 i;
    static char ru[12];
#ifndef SB_HOST
    static const ph_u16 *w;
#endif

    VIC[0x11] = 0x0B;
#ifdef SB_HOST
    (void) sb_host_load ("sbpic", sb_host_buf);
#else
    while (disk_load ("sbpic", 0) != 0)
        ;                           /* (the loader asks again) */
    w = (const ph_u16 *) (PIC_END - 7);
    comm_unpack (PIC_COL, (const void *) w[0]);
    comm_unpack (SCR, (const void *) w[1]);
    comm_unpack (PIC_BM, (const void *) w[2]);
    VIC[0x21] = *(const ph_u8 *) (PIC_END - 1);
#endif
    memset (PIC_BM + PIC_ROWS * 320, 0, (25 - PIC_ROWS) * 320);
    memset (PIC_BM + (BOX_ROW + 10) * 320, 0, BOX_W * 8);  /* (the rest of
                                     * the picture's own buttons) */
    for (i = 0; i < 5; ++i)
        box ((ph_u8) (BOX_ROW + 2 * i), BOX_W, base_item[i],
                i == sb_sel ? C_WHITE : C_BLACK);
    ru[0] = 'R';
    ru[1] = 'U';
    ru[2] = ' ';
    ultoa (g_uqm.res_units, ru + 3, 10);
    box (RU_ROW, 12, ru, C_LTGREY);
    VIC[0x16] = 0x18;               /* multicolour bitmap: $E000, the */
    VIC[0x18] = 0x08;               /* colours at $C000 */
    VIC[0x11] = 0x3B;
}

/* COMM's text screen again (its registers as irq_c64.s's split sets
 * them), blank */
static void base_off (void)
{
    VIC[0x11] = 0x0B;
    VIC[0x16] = 0x08;
    VIC[0x18] = 0x02;
    VIC[0x21] = 0;
}

/* the menu: Outfit and Shipyard run here, then the menu again; the
 * others back to COMM's main (starbase_menu) */
static ph_u8 base_menu (void)
{
    static ph_u8 j;

    for (;;)
    {
        SB_TUNE (comm_sb_tune);         /* starbase.c */
        base_screen ();
        for (;;)
        {
            j = sb_key ();
            if (j & IN_FIRE)
                break;
            if (j & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT))
            {
                item_colour (sb_sel, C_BLACK);
                sb_sel = (ph_u8) ((sb_sel + (j & (IN_UP | IN_LEFT) ? 4 : 1))
                        % 5);
                item_colour (sb_sel, C_WHITE);
            }
        }
        base_off ();
        comm_wait_release ();
        if (sb_sel == 1)
        {
            SB_TUNE (sb_outfit_tune);
            outfit ();
        }
        else if (sb_sel == 2)
        {
            SB_TUNE (sb_shipyard_tune);
            shipyard ();
        }
        else
            return (ph_u8) (sb_sel == 0 ? SBR_TALK : sb_sel == 3 ? SBR_GAME
                    : SBR_BACK);
    }
}

/* --- the entry ------------------------------------------------------ */

ph_u8 sb_run (ph_u8 what)
{
    ph_u16 crc;

    sb_msg_y = MSG_Y;
    comm_wait_release ();
    if (what == SB_RUN_BASE)
        return base_menu ();
    if (what == SB_RUN_OUTFIT)
    {
        SB_TUNE (sb_outfit_tune);       /* outfit.c (game/sbmus_c64.s) */
        outfit ();
    }
    else if (what == SB_RUN_SHIPYARD)
    {
        SB_TUNE (sb_shipyard_tune);     /* shipyard.c */
        shipyard ();
    }
    else
    {
        /* the check: the menu's picture, the rule, its CRC for
         * tools/vicecamp.py, the two screens, a moment each */
        base_screen ();
        sb_frames (100);
        base_off ();
        sb_auto (SB_AUTO_OPS);
        crc = sb_crc ();
        g_res.u.camp.name[0] = 0x53;    /* "SB" in ASCII */
        g_res.u.camp.name[1] = 0x42;
        g_res.u.camp.name[2] = (ph_u8) crc;
        g_res.u.camp.name[3] = (ph_u8) (crc >> 8);
        outfit_screen ();
        VIC[0x11] = 0x1B;
        sb_frames (100);
        yard_screen (SB_SIS);
        VIC[0x11] = 0x1B;
        sb_frames (100);
    }
    return SBR_BACK;
}
