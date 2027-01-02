/*
 *  menuovl64.c - the ship's menu, the COMM program's overlay "mn"
 *  (C64FULLUQMPORT.md §7.1, §7.12, §7.14, §7.15): devices, cargo, roster,
 *  saving and loading, quitting; the title's menu (a new game, a saved
 *  one) and the game's end.  UQM's devices.c, cargo.c and roster.c
 *  screens, gameopt.c's save and load, restart.c's menu, in COMM's text
 *  mode, on the rules of game/ship64.c and game/save64.c.
 *
 *  menu_run (SB_RUN_MENU etc., commrt64.h; the overlay's entry) answers
 *  SBR_* to COMM:
 *  back to the flight, a device's effect (an encounter, the flagship
 *  gone, a portal), a game loaded (g_uqm; the program to go on in:
 *  g_res.u.camp.back), or a new game.
 *
 *  The slot list is the file "uqmsaves" (save64.h), read when the list
 *  is shown; a saved game is read into COMM_TEXT_BUF, checked, then
 *  copied to the resident state.  Writing: game/dsave_c64.s.
 *
 *  C89 (cc65), built with game/commshim on the include path.  SB_HOST:
 *  the host's build for test_sbui.c (its disk in memory).
 */

#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/ship64.h"
#include "game/elemcol64.h"
#include "game/save64.h"
#include "game/worlds64.h"
#include "game/sis64.h"
#include "game/res64.h"
#include "game/input64.h"
#include "game/campcall64.h"
#include "data/plan64.h"

#define FLEET64_NAMES
#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifdef SB_HOST
extern ph_u8 sb_host_vic[64];
char *sb_ultoa (unsigned long v, char *s, int radix);
#define VIC sb_host_vic
#define ultoa sb_ultoa
#define SB_SFX(n) ((void) 0)
/* the host's disk (test_sbui.c): files by name */
ph_u8 sb_host_load (const char *name, ph_u8 *dst);
ph_u8 sb_host_write (const char *name, const ph_u8 *p, ph_u16 n);
ph_u8 sb_host_scratch (const char *name);
void sb_host_insert (ph_u8 which);  /* (test_sbui.c: the disk put in) */
#else
#define VIC ((volatile ph_u8 *) 0xD000)
#include "game/music64.h"
#define SB_SFX(n) sfx_play (n)      /* (COMM's menu sounds) */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
typedef struct disk_part
{
    const void *addr;
    ph_u16 len;
} disk_part;
ph_u8 __fastcall__ disk_write (const char *name, const disk_part *p);
ph_u8 __fastcall__ disk_cmd (const char *cmd);
#endif

/* ovlui64.c's */
extern ph_u8 sb_msg_y;
void sb_frames (ph_u8 n);
void sb_num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 col);
void sb_message (const char *s);
void sb_help (const char *a, const char *b);
void sb_screen (const char *t);
ph_u8 sb_key (void);

#define C_BLACK   0
#define C_WHITE   1
#define C_RED     2
#define C_CYAN    3
#define C_GREEN   5
#define C_YELLOW  7
#define C_ORANGE  8
#define C_LTRED  10
#define C_GREY   12
#define C_LTGREEN 13
#define C_LTBLUE 14
#define C_LTGREY 15

#define MSG_Y 20

static const char *const device_name[NUM_DEVICES] =
{
    "Quasi Portal", "Talking Pet", "Utwig Bomb", "Sun Device",
    "Rosy Sphere", "Aqua Helix", "Clear Spindle", "Broken Ultron",
    "Broken Ultron", "Broken Ultron", "Perfect Ultron", "Shofixti Maidens",
    "Umgah Caster", "Burvix Caster", "1 DataPlate", "2 DataPlate",
    "3 DataPlate", "Taalo Shield", "Egg Case", "Egg Case", "Egg Case",
    "Syreen Shuttle", "VUX Beast", "Destruct Code", "Warp Pod",
    "Wimbli's Trident", "Glowing Rod", "Moon Base"
};
static const char *const element_name[NUM_ELEMENT_CATEGORIES] =
{
    "Common", "Corrosive", "Base Metal", "Noble Gas", "Rare Earth",
    "Precious", "Radioactive", "Exotic"
};
static const ph_u8 element_color[NUM_ELEMENT_CATEGORIES] =
        ELEMENT_COLORS;             /* (elemcol64.h: the scan's, the lander's) */
static const char month_name[12 * 3 + 1] =
    "JanFebMarAprMayJunJulAugSepOctNovDec";

static char line[41];

/* --- small parts ------------------------------------------------------ */

static void center (ph_u8 y, const char *s, ph_u8 col)
{
    comm_print ((ph_u8) ((40 - strlen (s)) / 2), y, s, col);
}

/* ASCII (the star names in the state) to cc65's PETSCII */
static void ascii (char *s)
{
    ph_u8 c;

    for (; *s; ++s)
    {
        c = (ph_u8) *s;
        if (c >= 0x41 && c <= 0x5A)
            c = (ph_u8) (c + 0x80);
        else if (c >= 0x61 && c <= 0x7A)
            c = (ph_u8) (c - 0x20);
        *s = (char) c;
    }
}

/* "17 Feb 2155" into line at its end */
static void date_text (ph_u8 day, ph_u8 month, ph_u16 year)
{
    char *p = line + strlen (line);

    ultoa (day, p, 10);
    p += strlen (p);
    *p++ = ' ';
    if (month < 1 || month > 12)
        month = 1;
    memcpy (p, month_name + 3 * (month - 1), 3);
    p += 3;
    *p++ = ' ';
    ultoa (year, p, 10);
}

/* "a/b" at x */
static void ratio_at (ph_u8 x, ph_u8 y, ph_u32 a, ph_u32 b, ph_u8 col)
{
    char *p;

    ultoa (a, line, 10);
    p = line + strlen (line);
    *p++ = '/';
    ultoa (b, p, 10);
    comm_print (x, y, line, col);
}

/* the menu's choice: items n at rows y0, y0 + 2, ...; fire picks (the
 * index), RUN/STOP gives 0xFF */
static ph_u8 choose (const char *const *item, ph_u8 n, ph_u8 y0, ph_u8 sel)
{
    ph_u8 i, j;

    for (;;)
    {
        for (i = 0; i < n; ++i)
        {
            comm_clear ((ph_u8) (y0 + 2 * i), (ph_u8) (y0 + 2 * i));
            center ((ph_u8) (y0 + 2 * i), item[i],
                    i == sel ? C_YELLOW : C_GREY);
        }
        VIC[0x11] = 0x1B;
        j = sb_key ();
        if (j & IN_FIRE)
            return sel;
        if (j & IN_BACK)
            return 0xFF;
        if (j & (IN_UP | IN_LEFT))
            sel = (ph_u8) (sel ? sel - 1 : n - 1);
        else if (j & (IN_DOWN | IN_RIGHT))
            sel = (ph_u8) (sel + 1 == n ? 0 : sel + 1);
    }
}

/* fire to go on */
static void wait_fire (void)
{
    while (!(sb_key () & (IN_FIRE | IN_BACK)))
        ;
}

/* --- the flagship's state, under a screen's title ---------------------- */

static void where_text (void)
{
    if ((ph_u8) g_uqm.activity == IN_HYPERSPACE)
        strcpy (line, GET_GAME_STATE (ARILOU_SPACE_SIDE) >= 2
                ? "QuasiSpace" : "HyperSpace");
    else
    {
        line[0] = 0;
        if (g_uqm.star_pre[0])
        {
            strcpy (line, g_uqm.star_pre);
            strcat (line, " ");
        }
        strcat (line, g_uqm.star_name);
        ascii (line);
    }
}

static void status_lines (void)
{
    line[0] = 0;
    date_text (g_uqm.day_index, g_uqm.month_index, g_uqm.year_index);
    comm_print (1, 2, line, C_LTGREY);
    where_text ();
    comm_print ((ph_u8) (39 - strlen (line)), 2, line, C_CYAN);
    comm_print (1, 3, "RU", C_GREY);
    sb_num (4, 3, g_uqm.res_units, C_WHITE);
    comm_print (13, 3, "Fuel", C_GREY);
    ratio_at (18, 3, g_uqm.fuel / FUEL_TANK_SCALE,
            sis_fuel_cap () / FUEL_TANK_SCALE, C_WHITE);
    comm_print (27, 3, "Crew", C_GREY);
    ratio_at (32, 3, g_uqm.crew_enlisted, sis_crew_cap (), C_WHITE);
    comm_rule (4);
}

/* --- devices ----------------------------------------------------------- */

#define DEV_TOP 6
#define DEV_ROWS 12

static ph_u8 dev_list[NUM_DEVICES], dev_n;

static void dev_line (ph_u8 i, ph_u8 top, ph_u8 sel)
{
    ph_u8 y = (ph_u8) (DEV_TOP + i - top);

    comm_clear (y, y);
    if (i >= dev_n)
        return;
    comm_put (10, y, i == sel ? '>' : ' ', C_WHITE);
    comm_print (12, y, device_name[dev_list[i]],
            i == sel ? C_YELLOW : C_LTGREY);
}

/* the Sun Device's light: the screen white a moment */
static void flash (void)
{
    ph_u8 b = VIC[0x20], c = VIC[0x21];

    VIC[0x20] = VIC[0x21] = C_WHITE;
    VIC[0x11] = 0x0B;
    sb_frames (150);
    VIC[0x20] = b;
    VIC[0x21] = c;
    VIC[0x11] = 0x1B;
}

/* DevicesMenu: SBR_DEVICE if the device takes the flagship away from
 * the menu, else SBR_BACK */
static ph_u8 devices (void)
{
    ph_u8 sel = 0, top = 0, i, j, r;

    sb_screen ("Devices");
    status_lines ();
    dev_n = dev_inventory (dev_list);
    if (!dev_n)
    {
        center (10, "No devices on board", C_GREY);
        VIC[0x11] = 0x1B;
        wait_fire ();
        return SBR_BACK;
    }
    sb_help ("Up/Down: choose   Fire: use", "RUN/STOP: back");
    for (;;)
    {
        if (sel < top)
            top = sel;
        else if (sel >= top + DEV_ROWS)
            top = (ph_u8) (sel - DEV_ROWS + 1);
        for (i = 0; i < DEV_ROWS; ++i)
            dev_line ((ph_u8) (top + i), top, sel);
        VIC[0x11] = 0x1B;
        j = sb_key ();
        if (j & IN_BACK)
            return SBR_BACK;
        if (j & IN_FIRE)
        {
            r = dev_invoke (dev_list[sel]);
            if (dev_flash)
                flash ();
            if (r == DEV_FAILURE)
                sb_message ("Nothing happens here");
            else
                sb_message (0);
            if (dev_leave ())
            {
                /* an encounter: its ships (the Sun Device's Chmmr) to
                 * COMM's queue, the conversation in g_uqm.comm */
                g_res.u.camp.n = 0;
                g_res.u.camp.infinite = 0;
                if (g_uqm.activity & START_ENCOUNTER)
                {
                    if (dev_npc != 0xFF)
                    {
                        camp_add (dev_npc, 0);
                        g_uqm.comm = CHMMR_CONVERSATION;
                    }
                    else
                        g_uqm.comm = dev_comm ();
                }
                return SBR_DEVICE;
            }
            /* (used up: the list again) */
            dev_n = dev_inventory (dev_list);
            if (!dev_n)
                return SBR_BACK;
            if (sel >= dev_n)
                sel = (ph_u8) (dev_n - 1);
            continue;
        }
        if ((j & IN_UP) && sel)
            --sel;
        else if ((j & IN_DOWN) && sel + 1 < dev_n)
            ++sel;
    }
}

/* --- cargo --------------------------------------------------------------- */

static void cargo_row (ph_u8 y, const char *name, ph_u8 col, ph_u8 worth,
        ph_u16 amount)
{
    comm_print (2, y, name, col);
    sb_num (18, y, worth, C_GREY);
    sb_num (24, y, amount, C_WHITE);
    sb_num (31, y, (ph_u32) worth * amount, C_LTGREEN);
}

static void cargo (void)
{
    ph_u8 i;
    ph_u32 total;
    ph_u16 cap;

    sb_screen ("Cargo");
    status_lines ();
    comm_print (2, 6, "Element", C_GREY);
    comm_print (17, 6, "Worth", C_GREY);
    comm_print (24, 6, "Amount", C_GREY);
    comm_print (31, 6, "Value", C_GREY);
    total = (ph_u32) g_uqm.bio_mass * BIO_CREDIT_VALUE;
    for (i = 0; i < NUM_ELEMENT_CATEGORIES; ++i)
    {
        cargo_row ((ph_u8) (8 + i), element_name[i], element_color[i],
                cargo_worth[i], g_uqm.elements[i]);
        total += (ph_u32) cargo_worth[i] * g_uqm.elements[i];
    }
    cargo_row (17, "Bio Data", C_LTGREEN, BIO_CREDIT_VALUE, g_uqm.bio_mass);
    comm_rule (18);
    comm_print (2, 19, "Free", C_GREY);
    cap = sis_bay_cap ();
    sb_num (24, 19, cap > g_uqm.element_mass ? cap - g_uqm.element_mass : 0,
            C_WHITE);
    comm_print (2, 20, "Total value", C_GREY);
    sb_num (31, 20, total, C_LTGREEN);
    sb_help ("Fire: back", 0);
    VIC[0x11] = 0x1B;
    wait_fire ();
}

/* --- roster ------------------------------------------------------------- */

#define ROSTER_TOP 6

static void roster_line (ph_u8 i, ph_u8 sel)
{
    ph_u8 y = (ph_u8) (ROSTER_TOP + i), race = ESC_RACE (i),
            col = i == sel ? C_YELLOW : fleet_color[race];

    comm_clear (y, y);
    comm_put (1, y, i == sel ? '>' : ' ', C_WHITE);
    comm_print (3, y, fleet_name[race], col);
    comm_print (22, y, "crew", C_GREY);
    ratio_at (27, y, ESC_CREW (i), fleet_crew[race][0], col);
}

static void roster_crew (void)
{
    comm_clear (2, 3);
    status_lines ();
}

static void roster (void)
{
    ph_u8 sel = 0, i, j;

    sb_screen ("Roster");
    status_lines ();
    if (!g_uqm.n_escorts)
    {
        center (10, "No escorts", C_GREY);
        VIC[0x11] = 0x1B;
        wait_fire ();
        return;
    }
    for (;;)
    {
        sb_help ("Up/Down: choose   Fire: move crew", "RUN/STOP: back");
        for (i = 0; i < g_uqm.n_escorts; ++i)
            roster_line (i, sel);
        VIC[0x11] = 0x1B;
        j = sb_key ();
        if (j & IN_BACK)
            return;
        if (j & IN_FIRE)
        {
            /* DoModifyRoster's crew mode: up to the escort, down back */
            sb_help ("Up: crew to the ship   Down: crew back",
                    "Fire: done");
            for (;;)
            {
                j = sb_key ();
                if (j & (IN_FIRE | IN_BACK))
                    break;
                if (j & (IN_UP | IN_DOWN))
                {
                    if (!roster_delta (sel, (ph_s8) (j & IN_UP ? 1 : -1)))
                        sb_message ("Not possible");
                    else
                        sb_message (0);
                    roster_line (sel, sel);
                    roster_crew ();
                }
            }
            sb_message (0);
            continue;
        }
        if (j & IN_UP)
            sel = (ph_u8) (sel ? sel - 1 : g_uqm.n_escorts - 1);
        else if (j & IN_DOWN)
            sel = (ph_u8) (sel + 1 == g_uqm.n_escorts ? 0 : sel + 1);
    }
}

/* --- the slot list, saving, loading --------------------------------------- */

#define SLOT_TOP 6

static char save_name[] = "uqmsave.0";
static char index_name[] = "uqmsaves";
#ifndef SB_HOST
static char scratch_cmd[] = "s0:uqmsave.0";
static char index_scratch[] = "s0:uqmsaves";
#endif
static ph_u8 file_head[2 + SV_HDR];     /* the load address, the header */
static ph_u8 list_head[SV_LIST_HDR];    /* the worlds' list's           */

/* a saved game read (at most SV_FILE_MAX - 2 bytes, then the room for
 * wl_merge), and after that its block unpacked (sv_load) or the game's
 * packed to be written */
#ifdef SB_HOST
extern ph_u8 sb_host_buf[];             /* (SV_FILE_MAX + WL_GROW)     */
#define LOAD_BUF sb_host_buf
static ph_u8 unpk_buf[SV_GAME_SIZE];
#define UNPK_BUF unpk_buf
static ph_u8 ix[SV_INDEX - 2];      /* "uqmsaves" without its address */
#else
#define LOAD_BUF ((ph_u8 *) COMM_TEXT_BUF)
#define UNPK_BUF ((ph_u8 *) COMM_TEXT_BUF + SV_FILE_MAX + WL_GROW)
typedef char mn_chk_buf[1 / !!(COMM_BANK
        / (SV_FILE_MAX + WL_GROW + SV_GAME_SIZE))];
/* the slot list ("uqmsaves" without its address) after them, before
 * COMM_TLOAD_END: the starbase's picture's RAM, as all this (the
 * starbase loads it again after the menu) */
#define ix ((ph_u8 *) COMM_TEXT_BUF + COMM_BANK)
typedef char mn_chk_ix[1 / !!((COMM_TLOAD_END - COMM_TEXT_BUF - COMM_BANK)
        / (SV_INDEX - 2))];
#endif
#define PACK_BUF UNPK_BUF

/* The disks.  The saved games are on a disk of their own
 * (C64FULLUQMPORT.md section 7.14): any disk but the game's, which is
 * known by a file of its own (SOLARSYS's overlay ssfl2, one block); a
 * disk without the slot list gets one with its first save.  Disk 2, the
 * story disk (SuperMelee: MELEE, its BATTLE and its ships are there,
 * section 7.1), by its intro's script "si".  "Insert ... and press
 * fire": 1 when it is in; 0 on RUN/STOP (not for the game's disk: it
 * must come back) */
#define DK_GAME  0
#define DK_SAVE  1
#define DK_STORY 2

static const char *const dk_title[3] =
    { "Game Disk", "Saved Games", "Super Melee" };
static const char *const dk_ask[3] =
    { "Insert disk 1 (the game disk)", "Insert the save disk",
      "Insert disk 2 (the story disk)" };
static const char *const dk_wrong[3] =
    { "Not the game disk", "That is the game disk", "Not disk 2" };

static ph_u8 insert_disk (ph_u8 which)
{
    ph_u8 j;

    sb_screen (dk_title[which]);
    center (9, dk_ask[which], C_WHITE);
    center (11, "and press fire.", C_GREY);
    sb_help ("Fire: go on", which ? "RUN/STOP: back" : 0);
    VIC[0x11] = 0x1B;
    for (;;)
    {
        j = sb_key ();
        if (which && (j & IN_BACK))
            return 0;
        if (!(j & IN_FIRE))
            continue;
#ifdef SB_HOST
        sb_host_insert (which);
        j = sb_host_load (which == DK_STORY ? "si" : "ssfl2", LOAD_BUF);
#else
        if (g_res.fast)
            g_res.fast |= 0x80;     /* (another disk: game/drive.s) */
        j = disk_load (which == DK_STORY ? "si" : "ssfl2",
                (ph_u16) LOAD_BUF);
#endif
        if (!j != (which == DK_SAVE))   /* (its sign there; the save
                                         * disk: the game's not) */
            return 1;
        sb_message (dk_wrong[which]);
        SB_SFX (SFX_NO);
    }
}

static ph_u8 *rec (ph_u8 slot)
{
    return ix + SV_INDEX_HDR + slot * SV_REC;
}

/* the slot list from the disk (none, or not ours: all empty).  (Its
 * header copied, not stored byte by byte: cc65 2.18's optimizer stored
 * those through ptr1, which only the comparisons' path had set to ix; a
 * failed load (a blank save disk) left it at index_name, so the first
 * save there named the list "UI\4SAVES" and Load Game found nothing:
 * tools/viceplay.py) */
static const ph_u8 ix_head[SV_INDEX_HDR] = { 0x55, 0x49, SV_VERSION };

static void read_index (void)
{
    ph_u8 r;

#ifdef SB_HOST
    r = sb_host_load (index_name, ix);
#else
    r = disk_load (index_name, (ph_u16) ix);
#endif
    if (r || memcmp (ix, ix_head, SV_INDEX_HDR))
    {
        memset (ix, 0, (SV_INDEX - 2));
        memcpy (ix, ix_head, SV_INDEX_HDR);
    }
}

static void slot_line (ph_u8 slot, ph_u8 sel)
{
    ph_u8 y = (ph_u8) (SLOT_TOP + 2 * slot), *r = rec (slot),
            col = slot == sel ? C_YELLOW : C_LTGREY;

    comm_clear (y, y);
    comm_put (1, y, slot == sel ? '>' : ' ', C_WHITE);
    comm_put (3, y, (ph_u8) ('1' + slot), C_GREY);
    if (!r[SVR_USED])
    {
        comm_print (6, y, "- empty -", slot == sel ? C_YELLOW : C_GREY);
        return;
    }
    line[0] = 0;
    date_text (r[SVR_DAY], r[SVR_MONTH],
            (ph_u16) (r[SVR_YEAR] | r[SVR_YEAR + 1] << 8));
    comm_print (6, y, line, col);
    switch (r[SVR_WHERE])
    {
        case SV_AT_HYPER:
            strcpy (line, "HyperSpace");
            break;
        case SV_AT_QUASI:
            strcpy (line, "QuasiSpace");
            break;
        case SV_AT_STARBASE:
            strcpy (line, "Starbase");
            break;
        default:
            memcpy (line, r + SVR_NAME, SV_NAME_LEN);
            line[SV_NAME_LEN] = 0;
            line[18] = 0;           /* (the room left on the line) */
            ascii (line);
            break;
    }
    comm_print (19, y, line, col);
    comm_print (32, y, "RU", C_GREY);
    line[0] = 0;
    sb_num (34, y, (ph_u32) r[SVR_RU] | (ph_u32) r[SVR_RU + 1] << 8
            | (ph_u32) r[SVR_RU + 2] << 16, C_WHITE);
}

/* the slot list: a slot picked (0xFF: none); loading: used ones only */
static ph_u8 pick_slot (const char *title, ph_u8 loading)
{
    ph_u8 sel = 0, i, j;

    sb_screen (title);
    status_lines ();
    center (5, "Reading the disk...", C_GREY);
    VIC[0x11] = 0x1B;
    read_index ();
    comm_clear (5, 5);
    if (loading)
    {
        for (i = 0; i < SV_SLOTS && !rec (i)[SVR_USED]; ++i)
            ;
        if (i == SV_SLOTS)
        {
            center (10, "No saved games", C_GREY);
            wait_fire ();
            return 0xFF;
        }
        sel = i;
    }
    sb_help ("Up/Down: choose   Fire: select", "RUN/STOP: back");
    for (;;)
    {
        for (i = 0; i < SV_SLOTS; ++i)
            slot_line (i, sel);
        j = sb_key ();
        if (j & IN_BACK)
            return 0xFF;
        if ((j & IN_FIRE) && (!loading || rec (sel)[SVR_USED]))
            return sel;
        if (j & IN_UP)
            sel = (ph_u8) (sel ? sel - 1 : SV_SLOTS - 1);
        else if (j & IN_DOWN)
            sel = (ph_u8) (sel + 1 == SV_SLOTS ? 0 : sel + 1);
    }
}

/* the drive's answer: 0 (or 1, files scratched) fine, else shown */
static ph_u8 disk_error (ph_u8 e)
{
    if (e <= 1)
        return 0;
    strcpy (line, "Disk error ");
    ultoa (e, line + strlen (line), 10);
    sb_message (line);
    return 1;
}

/* a saved game's sum, from its header h */
static ph_u16 sum_of (const ph_u8 *h)
{
    return (ph_u16) (h[SVH_SUM] | h[SVH_SUM + 1] << 8);
}

/* the worlds' list to save (game/worlds64.h): the one of the save the
 * game came from, if the disk has it still (that slot, that sum: a
 * file of this version, sv_list checks the rest), the RAM's merged in;
 * in LOAD_BUF, its bytes to *n */
static ph_u8 *save_list (ph_u16 *n)
{
    ph_u8 *l = 0;

    if (g_wl.src < SV_SLOTS)
    {
        save_name[8] = (char) ('0' + g_wl.src);
#ifdef SB_HOST
        if (!sb_host_load (save_name, LOAD_BUF)
#else
        if (!disk_load (save_name, (ph_u16) LOAD_BUF)
#endif
                && sum_of (LOAD_BUF) == g_wl.src_sum)
            l = sv_list (LOAD_BUF, n);
    }
    if (!l)
    {
        l = LOAD_BUF;
        *n = 0;
    }
    *n = wl_merge (l, *n);
    return l;
}

/* SaveGame: the game to the slot, then the slot list; prg: where it
 * goes on (the flight's program, or COMM at the starbase) */
static void save_to (ph_u8 prg)
{
    ph_u8 slot = pick_slot ("Save Game", 0), e, *l;
    ph_u16 n, ln, at;
#ifdef SB_HOST
    static ph_u8 file[SV_FILE_MAX], block[SV_GAME_SIZE];
#else
    disk_part part[5];
#endif

    if (slot == 0xFF)
        return;
    sb_message ("Saving...");
    l = save_list (&ln);
    save_name[8] = (char) ('0' + slot);
#ifndef SB_HOST
    scratch_cmd[11] = (char) ('0' + slot);
#endif
    file_head[0] = 0x00;            /* (loaded to COMM_TEXT_BUF) */
    file_head[1] = 0xE0;
#ifdef SB_HOST
    sv_pack (&g_uqm, block);
    n = sv_zpack (block, PACK_BUF);
    sv_header (file_head + 2, prg, block, n);
#else
    /* packed (save64.h) */
    n = sv_zpack ((const ph_u8 *) &g_uqm, PACK_BUF);
    sv_header (file_head + 2, prg, (const ph_u8 *) &g_uqm, n);
#endif
    /* the worlds that fit, the newest */
    at = wl_tail (l, ln, SV_LIST_ROOM (n));
    l += at;
    ln -= at;
    sv_list_header (list_head, l, ln);
#ifdef SB_HOST
    memcpy (file, file_head, sizeof file_head);
    memcpy (file + sizeof file_head, PACK_BUF, n);
    memcpy (file + sizeof file_head + n, list_head, SV_LIST_HDR);
    memcpy (file + sizeof file_head + n + SV_LIST_HDR, l, ln);
    e = sb_host_scratch (save_name);
    if (!disk_error (e))
        e = sb_host_write (save_name, file,
                (ph_u16) (sizeof file_head + n + SV_LIST_HDR + ln));
#else
    part[0].addr = file_head;
    part[0].len = sizeof file_head;
    part[1].addr = PACK_BUF;
    part[1].len = n;
    part[2].addr = list_head;
    part[2].len = SV_LIST_HDR;
    part[3].addr = l;
    part[3].len = ln;               /* (0: the parts' end) */
    part[4].len = 0;
    e = disk_cmd (scratch_cmd);
    if (!disk_error (e))
        e = disk_write (save_name, part);
#endif
    if (disk_error (e))
    {
        wait_fire ();
        return;
    }
    /* the game comes from this save now */
    g_wl.src = slot;
    g_wl.src_sum = sum_of (file_head + 2);
    /* the slot list */
    sv_record (rec (slot), prg);
#ifdef SB_HOST
    {
        static ph_u8 f[SV_INDEX];

        f[0] = 0x00;
        f[1] = 0xE0;
        memcpy (f + 2, ix, (SV_INDEX - 2));
        e = sb_host_scratch (index_name);
        if (!disk_error (e))
            e = sb_host_write (index_name, f, SV_INDEX);
    }
#else
    part[0].addr = file_head;       /* (its address bytes) */
    part[0].len = 2;
    part[1].addr = ix;
    part[1].len = (SV_INDEX - 2);
    e = disk_cmd (index_scratch);
    if (!disk_error (e))
        e = disk_write (index_name, part);
#endif
    if (disk_error (e))
    {
        wait_fire ();
        return;
    }
    slot_line (slot, slot);
    sb_message ("Game saved");
    wait_fire ();
}

/* the save disk in, the game saved, the game's disk back */
static void save_game (ph_u8 prg)
{
    if (!insert_disk (DK_SAVE))
        return;
    save_to (prg);
    insert_disk (DK_GAME);
}

/* LoadGame: the slot's game into the shared state (after its check);
 * 1 if loaded (the program to go on in: g_res.u.camp.back) */
static ph_u8 load_from (void)
{
    ph_u8 slot = pick_slot ("Load Game", 1), r, *l;
    ph_u16 n, at;

    if (slot == 0xFF)
        return 0;
    sb_message ("Loading...");
    save_name[8] = (char) ('0' + slot);
#ifdef SB_HOST
    r = sb_host_load (save_name, LOAD_BUF);
#else
    r = disk_load (save_name, (ph_u16) LOAD_BUF);
#endif
    if (r)
        r = SV_BAD_MAGIC;
    else
        r = sv_load (LOAD_BUF, UNPK_BUF);
    if (r != SV_OK)
    {
        sb_message (r == SV_BAD_VERSION ? "Saved by another version"
                : "The saved game is damaged");
        wait_fire ();
        return 0;
    }
#ifdef SB_HOST
    sv_unpack (&g_uqm, UNPK_BUF);
#else
    memcpy (&g_uqm, UNPK_BUF, SV_GAME_SIZE);
#endif
    /* the newest worlds that fit to the RAM's list (all of them come
     * from this save at the next) */
    l = sv_list (LOAD_BUF, &n);
    at = wl_tail (l, n, WL_RAM);
    g_wl.used = (ph_u8) (n - at);
    memcpy (g_wl.list, l + at, g_wl.used);
    g_wl.src = slot;
    g_wl.src_sum = sum_of (LOAD_BUF);
    g_res.u.camp.back = LOAD_BUF[SVH_PRG];
    return 1;
}

/* the save disk in, the game loaded, the game's disk back */
static ph_u8 load_game (void)
{
    ph_u8 r;

    if (!insert_disk (DK_SAVE))
        return 0;
    r = load_from ();
    insert_disk (DK_GAME);
    return r;
}

/* --- the title, the end -------------------------------------------------- */

static ph_u8 title (void)
{
    static const char *const item[3] =
        { "New Game", "Load Game", "Super Melee" };
    ph_u8 sel = 0;

    for (;;)
    {
        VIC[0x11] = 0x0B;
        comm_clear (0, 24);
        center (4, "The Ur-Quan Masters", C_YELLOW);
        center (6, "Star Control II", C_LTGREY);
        center (8, "for the Commodore 64", C_GREY);
        comm_rule (10);
        center (20, "C64 port: Henri Koskela and Claude Code", C_GREY);
        sb_help ("Up/Down: choose   Fire: select", 0);
        sel = choose (item, 3, 13, sel);
        if (sel == 0)
            return SBR_NEW;
        if (sel == 1 && load_game ())
            return SBR_LOADED;
        if (sel == 2 && insert_disk (DK_STORY))     /* (SuperMelee) */
            return SBR_MELEE;
        sel = sel == 0xFF ? 0 : sel;
    }
}

static ph_u8 game_over (void)
{
    VIC[0x11] = 0x0B;
    comm_clear (0, 24);
    if (GET_GAME_STATE (UTWIG_BOMB_ON_SHIP) && !GET_GAME_STATE (UTWIG_BOMB))
    {
        /* RestartMenu: the bomb went off: white, three seconds */
        SET_GAME_STATE (UTWIG_BOMB_ON_SHIP, 0);
        VIC[0x20] = VIC[0x21] = C_WHITE;
        sb_frames (150);
        VIC[0x20] = VIC[0x21] = C_BLACK;
        VIC[0x11] = 0x0B;
    }
    center (10, "GAME OVER", C_LTRED);
    center (13, GET_GAME_STATE (KOHR_AH_KILLED_ALL)
            ? "The Kohr-Ah have cleansed the galaxy"
            : "The flagship is lost", C_GREY);
    sb_help ("Fire: go on", 0);
    VIC[0x11] = 0x1B;
    wait_fire ();
    return title ();
}

/* --- the names (UQM's Settings: NameCaptainOrShip, gameopt.c) ----------- */

/* a test's typing (tools/vicesave.py, test_sbui.c): the C library's
 * characters (gstate64.h), taken before the keyboard, one a frame; CR
 * (0x0D) done, BS (0x08) a deletion, ESC (0x1B) as it was */
char mn_type[20];
static ph_u8 type_i;

#ifdef SB_HOST
#define kb_scan() 0xFF
#define kb_shift() 0
#define in_joy(p) 0
#else
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char kb_shift (void);
#endif

#define K_BS    0x08
#define K_CR    0x0D
#define K_ESC   0x1B
#define K_STICK 0x100                       /* | IN_*: the stick's move */

/* the keyboard's matrix codes (kbd_c64.s kb_scan: column * 8 + row),
 * unshifted: letters, digits, space, - . ,; DEL, RETURN, RUN/STOP */
static const char key_char[64] =
{
    0x08, 0x0D, 0, 0, 0, 0, 0, 0,
    '3', 'w', 'a', '4', 'z', 's', 'e', 0,
    '5', 'r', 'd', '6', 'c', 'f', 't', 'x',
    '7', 'y', 'g', '8', 'b', 'h', 'u', 'v',
    '9', 'i', 'j', '0', 'm', 'k', 'o', 'n',
    0, 'p', 'l', '-', '.', 0, 0, ',',
    0, 0, 0, 0, 0, 0, 0, 0,
    '1', 0, 0, '2', ' ', 0, 'q', 0x1B
};

/* the stick's characters, Up/Down through them */
static const char stick_char[65] =
{
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J',
    'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T',
    'U', 'V', 'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd',
    'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n',
    'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x',
    'y', 'z', '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', ' ', '-', '.'
};

#define NAME_X 12

/* the name being typed at row y, its cursor after it (screen code $64:
 * the font's upper half is the player's in COMM) */
static void name_show (const char *s, ph_u8 y, ph_u8 cur)
{
    ph_u8 n = (ph_u8) strlen (s);

    comm_clear (y, y);
    comm_print (NAME_X, y, s, C_WHITE);
#ifndef SB_HOST
    ((ph_u8 *) COMM_SCREEN)[(ph_u16) y * 40 + NAME_X + n] =
            (ph_u8) (cur ? 0x64 : 0x20);
    ((ph_u8 *) 0xD800)[(ph_u16) y * 40 + NAME_X + n] = C_YELLOW;
#else
    (void) n;
    (void) cur;
#endif
}

/* a key (a character, K_BS, K_CR, K_ESC) or K_STICK | a stick's move,
 * pressed or repeating; 0 none */
static ph_u16 name_key (void)
{
    static ph_u8 last = 0xFF, held;
    ph_u8 t, c;

    if (mn_type[type_i])
        return (ph_u8) mn_type[type_i++];
#ifdef SB_HOST
    return K_ESC;                   /* (the host: its typing used up) */
#endif
    t = kb_scan ();
    if (t == 0xFF)
    {
        c = (ph_u8) (in_joy (2) & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT
                                   | IN_FIRE));
        t = c ? (ph_u8) (0x80 | c) : 0xFF;
    }
    if (t != last)
    {
        last = t;
        held = 0;
    }
    else if (t == 0xFF || ++held < 18 || (held & 3))
        return 0;
    if (t == 0xFF)
        return 0;
    if (t & 0x80)
        return (ph_u16) (K_STICK | (t & 0x7F));
    c = (ph_u8) key_char[t];
    if (kb_shift ())
    {
        if (c >= (ph_u8) 'a' && c <= (ph_u8) 'z')
            c = (ph_u8) (c - 'a' + 'A');
        else if (t == 24)
            c = (ph_u8) '\'';      /* SHIFT 7 */
    }
    return c;
}

/* the keys and the stick let go (not comm_wait_release: it would take
 * a test's next scripted key) */
static void name_release (void)
{
    while (kb_scan () != 0xFF || in_joy (2))
        ;
}

/* the name (SIS_NAME_SIZE with its NUL) typed anew at row y; RUN/STOP
 * or an empty name leaves it as it was */
static void edit_name (char *name, ph_u8 y)
{
    static char buf[SIS_NAME_SIZE];
    ph_u8 n, i, blink = 0;
    ph_u16 k;

    strcpy (buf, name);
    n = (ph_u8) strlen (buf);
    sb_help ("Type, or the stick's Up/Down/Left/Right",
             "RETURN or Fire: done   RUN/STOP: undo");
    name_release ();
    for (;;)
    {
        name_show (buf, y, (ph_u8) (++blink & 16));
        sb_frames (1);
        k = name_key ();
        if (!k)
            continue;
        if (k == K_CR || k == (K_STICK | IN_FIRE))
        {
            if (n)
                strcpy (name, buf);
            break;
        }
        if (k == K_ESC)
            break;
        if (k == K_BS || k == (K_STICK | IN_LEFT))
        {
            if (n)
                buf[--n] = 0;
            SB_SFX (SFX_MOVE);
        }
        else if (k == (K_STICK | IN_UP) || k == (K_STICK | IN_DOWN))
        {
            if (!n)
                continue;
            for (i = 0; i < sizeof stick_char - 1
                    && stick_char[i] != buf[n - 1]; ++i)
                ;
            if (k == (K_STICK | IN_UP))
                i = (ph_u8) (i + 1 == sizeof stick_char ? 0 : i + 1);
            else
                i = (ph_u8) ((i ? i : sizeof stick_char) - 1);
            buf[n - 1] = stick_char[i];
            SB_SFX (SFX_MOVE);
        }
        else if (k == (K_STICK | IN_RIGHT) || (k >= 0x20 && k < K_STICK))
        {
            if (n < SIS_NAME_SIZE - 1)
            {
                buf[n++] = (char) (k & K_STICK ? stick_char[0] : k);
                buf[n] = 0;
                SB_SFX (SFX_MOVE);
            }
            else
                SB_SFX (SFX_NO);
        }
    }
    type_i = 0;
    mn_type[0] = 0;
    SB_SFX (SFX_OK);
    name_release ();
}

/* (the words, a name: SIS_NAME_SIZE with its NUL) */
static char cap_item[sizeof "Captain: " - 1 + SIS_NAME_SIZE],
            ship_item[sizeof "Ship: " - 1 + SIS_NAME_SIZE];

static void name_item (char *it, const char *what, const char *name)
{
    ph_u8 n;

    strcpy (it, what);
    n = (ph_u8) strlen (it);
    strcpy (it + n, name);
}

/* the names: GLOBAL_SIS (CommanderName), (ShipName) */
static void settings (void)
{
    static const char *const item[3] = { cap_item, ship_item, "Return" };
    ph_u8 sel = 0;

    for (;;)
    {
        sb_screen ("Settings");
        name_item (cap_item, "Captain: ", g_uqm.captain_name);
        name_item (ship_item, "Ship: ", g_uqm.ship_name);
        sb_help ("Up/Down: choose   Fire: rename", "RUN/STOP: return");
        sel = choose (item, 3, 7, sel);
        if (sel == 0xFF || sel == 2)
            return;
        center (15, "Enter name", C_GREY);
        edit_name (sel ? g_uqm.ship_name : g_uqm.captain_name, 17);
    }
}

/* --- the ship's menu ----------------------------------------------------- */

static ph_u8 quit_game (void)
{
    static const char *const item[2] = { "Go on playing", "Quit this game" };

    sb_screen ("Quit Game");
    status_lines ();
    center (8, "Anything not saved is lost.", C_GREY);
    sb_help ("Up/Down: choose   Fire: select", 0);
    return (ph_u8) (choose (item, 2, 12, 0) == 1);
}

/* the flight's menu (SB_RUN_MENU) or the starbase's game menu
 * (SB_RUN_GAME: save, load, quit) */
static ph_u8 ship_menu (ph_u8 game_only)
{
    static const char *const item[8] =
    {
        "Devices", "Cargo", "Roster", "Save Game", "Load Game",
        "Settings", "Quit Game", "Return"
    };
    ph_u8 sel = game_only ? 3 : 0, r;
    const char *const *it = game_only ? item + 3 : item;
    ph_u8 n = game_only ? 5 : 8, first = game_only ? 3 : 0;
    ph_u8 prg = game_only ? PRG_ID_COMM : g_res.u.camp.back;

    for (;;)
    {
        sb_screen (game_only ? "Game" : "Flagship");
        status_lines ();
        sb_help ("Up/Down: choose   Fire: select", "RUN/STOP: return");
        sel = choose (it, n, (ph_u8) (game_only ? 7 : 5),
                (ph_u8) (sel - first));
        if (sel == 0xFF)
            return SBR_BACK;
        sel = (ph_u8) (sel + first);
        switch (sel)
        {
            case 0:
                r = devices ();
                if (r != SBR_BACK)
                    return r;
                break;
            case 1:
                cargo ();
                break;
            case 2:
                roster ();
                break;
            case 3:
                save_game (prg);
                break;
            case 4:
                if (load_game ())
                    return SBR_LOADED;
                break;
            case 5:
                settings ();
                break;
            case 6:
                if (quit_game ())
                    return title ();
                break;
            default:
                return SBR_BACK;
        }
    }
}

ph_u8 menu_run (ph_u8 what)
{
    sb_msg_y = MSG_Y;
    comm_wait_release ();
    switch (what)
    {
        case SB_RUN_MENU:
            return ship_menu (0);
        case SB_RUN_GAME:
            return ship_menu (1);
        case SB_RUN_TITLE:
            return title ();
        default:
            return game_over ();
    }
}
