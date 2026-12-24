/*
 *  test_sbui.c - the starbase's screens (game/sbovl64.c, built with
 *  SB_HOST) on the host: scripted key presses through the outfit's and
 *  the shipyard's menus, then the game state and the screen checked.
 *  The keys are a string: U D L R (the arrows), F (fire), B (RUN/STOP);
 *  each pressed once and let go; when the script ends, RUN/STOP until
 *  the screen is left.
 *
 *  C89, built with game/commshim on the include path.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/sb64.h"
#include "game/res64.h"
#include "game/input64.h"

void sb_run (ph_u8 what);

res_state g_res;
ph_u8 sb_host_vic[64], sb_host_screen[1000];

static const char *script;
static long calls;
static int bad;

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
    n_printed = 0;
    printed[0] = 0;
    sb_run (what);
    check (*script == 0, "the script not used up");
}

int main (void)
{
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
    check (on_screen ("Outfit Starship"), "no outfit title");
    check (on_screen ("SB"), "no bay on the blueprint");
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
    check (on_screen ("Shipyard"), "no shipyard title");
    check (on_screen ("- empty -"), "no empty place");

    /* a ship bought and kept: in the hangar's list */
    uqm_new_game ();
    g_uqm.res_units = 5000;
    g_uqm.n_escorts = 0;            /* (a new game's cruiser away) */
    g_uqm.fleet[HUMAN_SHIP].allied_state = GOOD_GUY;
    run (SB_RUN_SHIPYARD, "DFFFUUF");
    check (g_uqm.n_escorts == 1 && ESC_RACE (0) == HUMAN_SHIP
            && ESC_CREW (0) == 3, "the escort kept");
    check (on_screen ("Earthling"), "the escort not listed");

    printf ("test_sbui: %s\n", bad ? "FAILED" : "all screens behaved");
    return bad ? 1 : 0;
}
