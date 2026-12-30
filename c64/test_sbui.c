/*
 *  test_sbui.c - the starbase's screens (game/sbovl64.c, built with
 *  SB_HOST) on the host: scripted key presses through the outfit's and
 *  the shipyard's menus, then the game state and the screen checked.
 *  The keys are a string: U D L R (the arrows), F (fire), B (RUN/STOP);
 *  each pressed once and let go; when the script ends, RUN/STOP until
 *  the screen is left.  The ship's menu (game/menuovl64.c) too: its
 *  devices, cargo, roster, saving and loading (on a disk in memory),
 *  the title and the game's end.
 *
 *  C89, built with game/commshim on the include path.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/sb64.h"
#include "game/ship64.h"
#include "game/save64.h"
#include "game/res64.h"
#include "game/input64.h"
#include "data/plan64.h"

ph_u8 sb_run (ph_u8 what);

res_state g_res;
ph_u8 sb_host_vic[64], sb_host_screen[1000];
/* the starbase's menu's picture (sbovl64.c base_screen): its bitmap and
 * colour RAM; the item chosen (main_comm.c's) */
ph_u8 sb_host_bm[8000], sb_host_col[1000];
ph_u8 sb_sel, sb_scr;
char sb_host_text[1000];            /* (the bitmap screens' letters) */

static const char *script;
static long calls;
static int bad;
static ph_u8 answer;

/* --- the disk, in memory (game/menuovl64.c SB_HOST) --------------------- */

/* two disks: the game's (0: its sign, the file "ssfl2") and the save
 * disk (1); the one in the drive is `disk', put in as the overlay asks
 * (sb_host_insert), but at a run's `wrong'th insertion the other one */
#define FILES 8
typedef struct
{
    char name[17];
    ph_u8 data[SV_FILE];
    ph_u16 len;
} host_file;
static host_file disks[2][FILES];
static host_file *disk = disks[0];
static host_file *const sv = disks[1];
static int wrong, inserts;
ph_u8 sb_host_buf[SV_FILE];

static int find_on (const host_file *d, const char *name)
{
    int i;

    for (i = 0; i < FILES; ++i)
        if (d[i].len && !strcmp (d[i].name, name))
            return i;
    return -1;
}

static int find (const char *name)
{
    return find_on (disk, name);
}

/* a file on the save disk */
static int sfind (const char *name)
{
    return find_on (sv, name);
}

/* (which: 0 the game's disk, 1 the save disk, 2 disk 2: the drive left
 * as the test has it, the game's disk with "si" or without) */
void sb_host_insert (ph_u8 which)
{
    int d = which == 1;

    if (which == 2)
        return;
    if (++inserts == wrong)
        d = !d;
    disk = disks[d];
}

/* both disks new: the game's with its sign, the save disk empty, the
 * game's in the drive */
static void fresh_disks (void)
{
    memset (disks, 0, sizeof disks);
    strcpy (disks[0][0].name, "ssfl2");
    disks[0][0].len = 3;
    disk = disks[0];
}

ph_u8 sb_host_load (const char *name, ph_u8 *dst)
{
    int i = find (name);

    if (i < 0)
        return 4;                   /* file not found */
    memcpy (dst, disk[i].data + 2, (size_t) disk[i].len - 2);
    return 0;
}

ph_u8 sb_host_write (const char *name, const ph_u8 *p, ph_u16 n)
{
    int i;

    if (find (name) >= 0)
        return 63;                  /* file exists */
    for (i = 0; i < FILES && disk[i].len; ++i)
        ;
    if (i == FILES || n > SV_FILE)
        return 72;                  /* disk full */
    strcpy (disk[i].name, name);
    memcpy (disk[i].data, p, n);
    disk[i].len = n;
    return 0;
}

ph_u8 sb_host_scratch (const char *name)
{
    int i = find (name);

    if (i >= 0)
        disk[i].len = 0;
    return 1;                       /* files scratched */
}

char *sb_ultoa (unsigned long v, char *s, int radix)
{
    (void) radix;
    sprintf (s, "%lu", v);
    return s;
}

void comm_put (ph_u8 x, ph_u8 y, ph_u8 c, ph_u8 col)
{
    (void) col;
    if (x < 40 && y < 25)
        sb_host_screen[y * 40 + x] = c;
}

/* everything printed since the last run, one string after another */
static char printed[20000];
static size_t n_printed;

void comm_print (ph_u8 x, ph_u8 y, const char *s, ph_u8 col)
{
    size_t n = strlen (s);

    if (n_printed + n + 2 < sizeof printed)
    {
        memcpy (printed + n_printed, s, n);
        n_printed += n;
        printed[n_printed++] = '|';
        printed[n_printed] = 0;
    }
    while (*s)
        comm_put (x++, y, (ph_u8) *s++, col);
}

/* the bitmap screens' text (sbovl64.c bm_print): logged as comm_print's */
void sb_host_print (ph_u8 x, ph_u8 y, const char *s)
{
    size_t n = strlen (s);

    (void) x;
    (void) y;
    if (n_printed + n + 2 < sizeof printed)
    {
        memcpy (printed + n_printed, s, n);
        n_printed += n;
        printed[n_printed++] = '|';
        printed[n_printed] = 0;
    }
}

void comm_clear (ph_u8 y0, ph_u8 y1)
{
    memset (sb_host_screen + y0 * 40, ' ', (size_t) (y1 - y0 + 1) * 40);
}

void comm_rule (ph_u8 y)
{
    memset (sb_host_screen + y * 40, '-', 40);
}

/* the script's next key, each between two releases */
ph_u8 comm_keys (void)
{
    static int up;

    if (++calls > 200000L)
    {
        printf ("test_sbui: the screen never left\n");
        exit (1);
    }
    up = !up;
    if (up)
        return 0;
    switch (*script ? *script++ : 'B')
    {
        case 'U': return IN_UP;
        case 'D': return IN_DOWN;
        case 'L': return IN_LEFT;
        case 'R': return IN_RIGHT;
        case 'F': return IN_FIRE;
        default: return IN_BACK;
    }
}

extern char mn_type[20];               /* game/menuovl64.c */

void comm_wait_release (void)
{
}

static int on_screen (const char *s)
{
    char row[41];
    int y;

    for (y = 0; y < 25; ++y)
    {
        int x;
        for (x = 0; x < 40; ++x)
            row[x] = (char) (sb_host_screen[y * 40 + x] & 0x7F);
        row[40] = 0;
        if (strstr (row, s))
            return 1;
        for (x = 0; x < 40; ++x)    /* (a bitmap screen's letters) */
            row[x] = sb_host_text[y * 40 + x] ? sb_host_text[y * 40 + x]
                    : ' ';
        if (strstr (row, s))
            return 1;
    }
    return 0;
}

static void check (int ok, const char *what)
{
    if (!ok)
    {
        printf ("test_sbui: FAIL: %s\n", what);
        ++bad;
    }
}

static void run (ph_u8 what, const char *keys)
{
    script = keys;
    calls = 0;
    memset (sb_host_text, 0, sizeof sb_host_text);
    inserts = 0;
    n_printed = 0;
    printed[0] = 0;
    answer = what >= SB_RUN_MENU ? menu_run (what) : sb_run (what);
    check (*script == 0, "the script not used up");
}

/* hyperspace with devices, cargo and an escort (test_save's scenario) */
static void flight_game (void)
{
    uqm_new_game ();
    g_uqm.activity = IN_HYPERSPACE;
    g_uqm.fuel = 40 * FUEL_TANK_SCALE;
    g_uqm.res_units = 4321;
    g_uqm.elements[0] = 12;
    g_uqm.elements[7] = 2;
    g_uqm.element_mass = 14;
    g_uqm.bio_mass = 9;
    g_uqm.n_escorts = 1;
    esc_set (0, SPATHI_SHIP, 10, 6);
    g_res.u.camp.back = PRG_ID_HYPER;
}

static void ship_menu_checks (void)
{
    static ph_u8 saved[SV_GAME_SIZE], now[SV_GAME_SIZE];

    /* the Portal Spawner: ten units of fuel, the portal opens, the menu
     * is left for the flight */
    flight_game ();
    SET_GAME_STATE (PORTAL_SPAWNER_ON_SHIP, 1);
    SET_GAME_STATE (SUN_DEVICE_ON_SHIP, 1);
    run (SB_RUN_MENU, "FF");
    check (answer == SBR_DEVICE, "the portal: not left for the flight");
    check (g_uqm.fuel == 30 * FUEL_TANK_SCALE, "the portal's fuel");
    check (GET_GAME_STATE (PORTAL_COUNTER) == 1, "no portal");
    check (on_screen ("Quasi Portal") && on_screen ("Sun Device"),
            "the devices not listed");

    /* the Sun Device in hyperspace: nothing; the menu stays */
    flight_game ();
    SET_GAME_STATE (SUN_DEVICE_ON_SHIP, 1);
    run (SB_RUN_MENU, "FFBB");
    check (answer == SBR_BACK, "the Sun Device: not back");
    check (strstr (printed, "Nothing happens here|") != 0,
            "the Sun Device worked in hyperspace");

    /* the Talking Pet with an encounter near: its conversation, the
     * ship compelled */
    flight_game ();
    SET_GAME_STATE (TALKING_PET_ON_SHIP, 1);
    g_uqm.n_enc = 1;
    run (SB_RUN_MENU, "FF");
    check (answer == SBR_DEVICE && (g_uqm.activity & START_ENCOUNTER)
            && g_uqm.comm == TALKING_PET_CONVERSATION
            && GET_GAME_STATE (SHIP_TO_COMPEL) == 1, "the Talking Pet");

    /* cargo: its value */
    flight_game ();
    run (SB_RUN_MENU, "DFFB");
    check (strstr (printed, "Total value|") && strstr (printed, "|80|"),
            "the cargo's value");

    /* roster: three crew to the Spathi, one refused at none left... */
    flight_game ();
    run (SB_RUN_MENU, "DDFFUUUFBB");
    check (ESC_CREW (0) == 13 && g_uqm.crew_enlisted == CREW_POD_CAPACITY - 3,
            "the roster's crew");
    g_uqm.crew_enlisted = 0;
    run (SB_RUN_MENU, "DDFFUFBB");
    check (ESC_CREW (0) == 13 && strstr (printed, "Not possible|") != 0,
            "the roster with no crew");

    /* save to slot 2 (the save disk asked for, then the game's again),
     * change, load it back */
    fresh_disks ();
    flight_game ();
    run (SB_RUN_MENU, "DDDFFDFFFB");
    check (sfind ("uqmsave.1") >= 0 && sv[sfind ("uqmsave.1")].len < SV_FILE
            && sv[sfind ("uqmsave.1")].len > 2 + SV_HDR,
            "no saved game on the save disk (packed: smaller)");
    check (sfind ("uqmsaves") >= 0, "no slot list");
    check (find_on (disks[0], "uqmsave.1") < 0, "saved on the game's disk");
    check (strstr (printed, "Game saved|") != 0, "not saved");
    check (strstr (printed, "Insert the save disk|") != 0
            && strstr (printed, "Insert disk 1 (the game disk)|") != 0,
            "the disks not asked for");
    check (disk == disks[0], "the game's disk not back");
    sv_pack (&g_uqm, saved);
    g_uqm.res_units = 1;
    g_uqm.day_index = 3;
    run (SB_RUN_MENU, "DDDDFFFF");
    check (answer == SBR_LOADED && g_res.u.camp.back == PRG_ID_HYPER,
            "not loaded");
    sv_pack (&g_uqm, now);
    check (!memcmp (saved, now, sizeof now), "loaded: another game");
    check (strstr (printed, "HyperSpace|") != 0, "the slot's place");

    /* the wrong disks: the game's for the save disk (refused, then the
     * save disk), then the save disk for the game's (refused) */
    wrong = 1;
    run (SB_RUN_MENU, "DDDFFFDFFFB");
    check (strstr (printed, "That is the game disk|") != 0
            && find_on (disks[0], "uqmsave.1") < 0
            && sfind ("uqmsave.1") >= 0, "the game's disk taken for saves");
    wrong = 2;
    run (SB_RUN_MENU, "DDDDFFFFF");
    check (answer == SBR_LOADED && disk == disks[0]
            && strstr (printed, "Not the game disk|") != 0,
            "the save disk taken for the game's");
    wrong = 0;

    /* RUN/STOP at the save disk's prompt: back, nothing loaded */
    g_uqm.res_units = 1;
    run (SB_RUN_MENU, "DDDDFBB");
    check (answer == SBR_BACK && g_uqm.res_units == 1, "loaded after RUN/STOP");

    /* a damaged save refused */
    sv[sfind ("uqmsave.1")].data[2 + SV_HDR + 100] ^= 4;
    g_uqm.res_units = 1;
    run (SB_RUN_MENU, "DDDDFFFFFB");
    check (answer == SBR_BACK && g_uqm.res_units == 1
            && strstr (printed, "The saved game is damaged|") != 0,
            "a damaged save loaded");

    /* the starbase's menu: saved to go on at the starbase */
    flight_game ();
    run (SB_RUN_GAME, "FFFFFB");
    check (sv[sfind ("uqmsave.0")].data[2 + SVH_PRG] == PRG_ID_COMM,
            "the starbase's save");

    /* the title: a new game; a saved one (slot 0, the first used: the
     * starbase's) */
    run (SB_RUN_TITLE, "F");
    check (answer == SBR_NEW, "the title's new game");
    run (SB_RUN_TITLE, "DFFFF");
    check (answer == SBR_LOADED && g_res.u.camp.back == PRG_ID_COMM,
            "the title's load");

    /* SuperMelee: disk 1 in the drive (no "si"): refused, back, then a
     * new game; disk 2 put in ("si" there): SuperMelee */
    run (SB_RUN_TITLE, "DDFFBUUF");
    check (answer == SBR_NEW && strstr (printed, "Not disk 2|") != 0,
            "disk 1 taken for disk 2");
    {
        static const ph_u8 si[4] = { 0x00, 0xC0, 0x01, 0x02 };

        sb_host_write ("si", si, sizeof si);
    }
    run (SB_RUN_TITLE, "DDFF");
    check (answer == SBR_MELEE, "no SuperMelee from disk 2");

    /* the game's end: the Utwig bomb (devices: its flag), then the
     * title's new game */
    flight_game ();
    SET_GAME_STATE (UTWIG_BOMB_ON_SHIP, 1);
    SET_GAME_STATE (UTWIG_BOMB, 1);
    run (SB_RUN_MENU, "FF");
    check (answer == SBR_DEVICE && g_uqm.crew_enlisted == 0xFFFF,
            "the bomb");
    run (SB_RUN_OVER, "FF");
    check (answer == SBR_NEW && !GET_GAME_STATE (UTWIG_BOMB_ON_SHIP)
            && on_screen ("Load Game"), "the game's end");

    /* quit: the title */
    flight_game ();
    run (SB_RUN_MENU, "DDDDDDFDFF");
    check (answer == SBR_NEW, "quit");

    /* the names (Settings): the captain renamed (the old name deleted),
     * the ship's renaming undone (RUN/STOP), then a name too long */
    flight_game ();
    strcpy (mn_type, "\b\b\b\b\b\b\bJoe Q.\r");
    run (SB_RUN_MENU, "DDDDDFFDDFB");
    check (strcmp (g_uqm.captain_name, "Joe Q.") == 0, "not renamed");
    check (on_screen ("Flagship"), "not back in the ship's menu");
    strcpy (mn_type, "XYZ\x1B");
    run (SB_RUN_MENU, "DDDDDFDFDFB");
    check (strcmp (g_uqm.ship_name, "Vindicator") == 0, "not undone");
    strcpy (mn_type, "ABCDEFGHIJKLMNOPQ\r");
    run (SB_RUN_GAME, "DDFDFDFB");
    check (strcmp (g_uqm.ship_name, "VindicatorABCDE") == 0,
           "a long name not cut at 15");
}

int main (void)
{
    setvbuf (stdout, 0, _IONBF, 0);
    /* the outfit: Modules; slot 0 (empty): the crew pod offered, one
     * right (the storage bay), bought; right to slot 1, the fuel tank
     * sold; back, left to Fuel: three units tried (the tanks full) */
    uqm_new_game ();
    g_uqm.res_units = 5000;
    run (SB_RUN_OUTFIT, "RFFRFRFBLFUUUF");
    check (g_uqm.module_slots[0] == STORAGE_BAY, "the bay not bought");
    check (g_uqm.module_slots[1] == EMPTY_SLOT + 2, "the tank not sold");
    check (g_uqm.res_units == 5000 - 750 + 500, "the outfit's RU");
    check (g_uqm.fuel == 10 * FUEL_TANK_SCALE, "the fuel");
    check (on_screen ("OUTFIT STARSHIP"), "no outfit title");
    check (strstr (printed, "Storage Bay|") != 0, "no bay shown");
    check (on_screen ("STOP:LEAVE"), "no keys line (row 24)");
    check (sb_scr == 0 && sb_host_vic[0x18] == 0x02,
            "not the text screen after the outfit");
    check (strstr (printed, "No room|") != 0, "no refusal shown");

    /* drives: up to the jets' row, up to the drives', slot 0 bought;
     * down past the jets and modules to the landers (slot 0 has one):
     * slots 1 and 2 bought */
    uqm_new_game ();
    g_uqm.res_units = 5000;
    run (SB_RUN_OUTFIT, "RFUUFFDDDRFFRFF");
    check (g_uqm.drive_slots[0] == FUSION_THRUSTER, "no thruster");
    check (g_uqm.landers == 3, "the landers");
    check (g_uqm.res_units == 5000 - 3 * 500, "the drives' RU");

    /* the shipyard: down to place 1, fire: the Earthlings offered (the
     * only ally), bought; fire on it: five more crew, six dismissed
     * (the ship sold with its last); up to the flagship: one hired (the
     * pods full: refused), one dismissed */
    uqm_new_game ();
    g_uqm.res_units = 5000;
    g_uqm.n_escorts = 0;            /* (a new game's cruiser away) */
    g_uqm.fleet[HUMAN_SHIP].allied_state = GOOD_GUY;
    run (SB_RUN_SHIPYARD, "DFFFUUUUUDDDDDDFUFUDF");
    check (g_uqm.n_escorts == 0, "the escort not sold");
    check (g_uqm.crew_enlisted == CREW_POD_CAPACITY - 1, "the flagship's crew");
    check (g_uqm.res_units == 5000 + 3, "the shipyard's RU");
    check (on_screen ("SHIPYARD"), "no shipyard title");
    check (strstr (printed, "AN EMPTY BAY|") != 0, "no empty bay shown");
    check (sb_scr == 0 && sb_host_vic[0x18] == 0x02,
            "not the text screen after the shipyard");

    /* a ship bought and kept: in the hangar's list */
    uqm_new_game ();
    g_uqm.res_units = 5000;
    g_uqm.n_escorts = 0;            /* (a new game's cruiser away) */
    g_uqm.fleet[HUMAN_SHIP].allied_state = GOOD_GUY;
    run (SB_RUN_SHIPYARD, "DFFFUUF");
    check (g_uqm.n_escorts == 1 && ESC_RACE (0) == HUMAN_SHIP
            && ESC_CREW (0) == 3, "the escort kept");
    check (on_screen ("Earthling"), "the escort not listed");

    /* the starbase's menu (its picture's buttons): fire on the first,
     * the commander; up from it wraps to Depart; up twice, Save or Load;
     * down to Outfit, in and back out (the menu again, Outfit still
     * chosen), down three to Depart */
    uqm_new_game ();
    sb_sel = 0;
    run (SB_RUN_BASE, "F");
    check (answer == SBR_TALK && sb_sel == 0, "the commander not chosen");
    check (sb_host_bm[12 * 320 + 8 + 6] == 0x7D, "no S on the button");
    check (sb_host_col[12 * 40 + 1] == 1 && sb_host_col[14 * 40 + 1] == 0,
            "the first button not lit");
    run (SB_RUN_BASE, "UF");
    check (answer == SBR_BACK && sb_sel == 4, "up did not wrap to Depart");
    sb_sel = 0;
    run (SB_RUN_BASE, "UUF");
    check (answer == SBR_GAME && sb_sel == 3, "Save or Load not chosen");
    sb_sel = 0;
    run (SB_RUN_BASE, "DFBDDDF");
    check (answer == SBR_BACK && sb_sel == 4, "not away after the outfit");
    check (strstr (printed, "OUTFIT STARSHIP|") != 0,
            "the outfit not shown");
    check (sb_host_col[20 * 40 + 1] == 1 && sb_host_col[14 * 40 + 1] == 0,
            "Depart not lit");
    check (sb_host_vic[0x18] == 0x02 && sb_host_vic[0x16] == 0x08,
            "not the text screen after the menu");

    ship_menu_checks ();

    printf ("test_sbui: %s\n", bad ? "FAILED" : "all screens behaved");
    return bad ? 1 : 0;
}
