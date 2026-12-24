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
 *  RUN/STOP goes back a step.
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

static void frames (ph_u8 n)
{
#ifndef SB_HOST
    ph_u8 f;

    while (n--)
    {
        f = frame_count;
        while (frame_count == f)
            ;
    }
#else
    (void) n;
#endif
}

static void num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 col)
{
    ultoa (v, buf, 10);
    comm_print (x, y, buf, col);
}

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

static void message (const char *s)
{
    comm_clear (MSG_Y, MSG_Y);
    if (s)
        comm_print ((ph_u8) ((40 - strlen (s)) / 2), MSG_Y, s, C_LTRED);
}

static void refused (ph_u8 r)
{
    static const char *const why[] =
    {
        0, "Not enough RU", "No room", "The crew pod is manned",
        "The tank holds fuel", "The bay holds cargo", "Nothing there",
        "Part of the bomb"
    };
    message (why[r]);
}

static void help (const char *a, const char *b)
{
    comm_clear (22, 23);
    comm_print ((ph_u8) ((40 - strlen (a)) / 2), 22, a, C_GREY);
    if (b)
        comm_print ((ph_u8) ((40 - strlen (b)) / 2), 23, b, C_GREY);
}

static void screen (const char *t)
{
    VIC[0x11] = 0x0B;
    comm_clear (0, 24);
    comm_print ((ph_u8) ((40 - strlen (t)) / 2), 0, t, C_YELLOW);
    comm_rule (1);
}

/* a key pressed (the arrows repeat while held; fire and back once) */
static ph_u8 key (void)
{
    static ph_u8 last, held;
    ph_u8 j;

    for (;;)
    {
        frames (1);
        j = comm_keys ();
        if (!j)
        {
            last = held = 0;
            continue;
        }
        if (j != last)
        {
            last = j;
            held = 0;
            return j;
        }
        if (j & (IN_FIRE | IN_BACK))
            continue;
        if (++held >= 18 && !(held & 3))
            return j;
    }
}

/* --- outfit --------------------------------------------------------- */

static void outfit_stats (void)
{
    comm_print (1, 2, "RU", C_GREY);
    clear_span (14, 2);
    num (4, 2, g_uqm.res_units, C_WHITE);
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
        num ((ph_u8) (23 + strlen (what)), INFO_Y, sb_cost (p), C_WHITE);
    }
}

static void outfit_screen (void)
{
    screen ("Outfit Starship");
    outfit_stats ();
    comm_rule (4);
    blueprint ();
    comm_rule (14);
}

static void fuel_mode (void)
{
    ph_u8 j, r;

    help ("Up: buy fuel   Down: sell fuel", "Fire: done");
    comm_clear (INFO_Y, INFO_Y);
    comm_print (1, INFO_Y, "Fuel costs", C_GREY);
    num (12, INFO_Y, g_uqm.fuel_cost, C_WHITE);
    comm_print (16, INFO_Y, "RU a unit", C_GREY);
    for (;;)
    {
        j = key ();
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
            message (0);
        outfit_stats ();
    }
    comm_clear (INFO_Y, INFO_Y);
    message (0);
}

/* the piece to buy for an empty slot: fire buys, back gives up */
static void pick (ph_u8 row, ph_u8 slot)
{
    ph_u8 p = sb_first (row), j, r;

    help ("Left/Right: choose   Fire: buy", "RUN/STOP: back");
    for (;;)
    {
        info_piece (p, "costs");
        j = key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_install (row, slot, p);
            if (r == SB_OK)
            {
                message (0);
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
        help ("Arrows: choose a slot   Fire: sell/buy", "RUN/STOP: done");
        cursor (row, slot, 1);
        info_piece (sb_piece (row, slot), "sells for");
        j = key ();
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
                    message (0);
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
    message (0);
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
        help ("Arrows: choose   Fire: select", "RUN/STOP: leave");
        j = key ();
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
    num ((ph_u8) (which < 9 ? 3 : 2), y, (ph_u32) (which + 1), C_GREY);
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
    num (4, 2, g_uqm.res_units, C_WHITE);
    comm_print (20, 2, "Crew costs", C_GREY);
    num (31, 2, g_uqm.crew_cost, C_WHITE);
    comm_print (34, 2, "RU", C_GREY);
}

static void crew_mode (ph_u8 which)
{
    ph_u8 j, r;

    help ("Up: hire crew   Down: dismiss", "Fire: done");
    for (;;)
    {
        j = key ();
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
            message (0);
        ship_line (which, 1);
        yard_stats ();
    }
    message (0);
    if (which != SB_SIS)
        sb_crew_done (which);       /* (none left: sold) */
}

static void buy_mode (void)
{
    ph_u8 n = sb_n_allied (), k = 0, j, r, race;

    if (!n)
    {
        message ("No allies to build ships");
        return;
    }
    help ("Left/Right: choose   Fire: buy", "RUN/STOP: back");
    for (;;)
    {
        race = sb_allied (k);
        comm_clear (19, 19);
        comm_print (1, 19, fleet_name[race], fleet_color[race]);
        comm_print (16, 19, "costs", C_GREY);
        num (22, 19, sb_ship_price (race), C_WHITE);
        comm_print (28, 19, "RU", C_GREY);
        j = key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_buy (race);
            if (r == SB_OK)
            {
                message (0);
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

    screen ("Shipyard");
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
        help ("Up/Down: choose   Fire: crew or buy", "RUN/STOP: leave");
        j = key ();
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

/* --- the entry ------------------------------------------------------ */

void sb_run (ph_u8 what)
{
    ph_u16 crc;

    comm_wait_release ();
    if (what == SB_RUN_OUTFIT)
        outfit ();
    else if (what == SB_RUN_SHIPYARD)
        shipyard ();
    else
    {
        /* the check: the rule, its CRC for tools/vicecamp.py, the two
         * screens a moment each */
        sb_auto (SB_AUTO_OPS);
        crc = sb_crc ();
        g_res.u.camp.name[0] = 0x53;    /* "SB" in ASCII */
        g_res.u.camp.name[1] = 0x42;
        g_res.u.camp.name[2] = (ph_u8) crc;
        g_res.u.camp.name[3] = (ph_u8) (crc >> 8);
        outfit_screen ();
        VIC[0x11] = 0x1B;
        frames (100);
        yard_screen (SB_SIS);
        VIC[0x11] = 0x1B;
        frames (100);
    }
}
