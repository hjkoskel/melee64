/*
 *  test_starbase.c - the starbase's rules (game/sb64.c) on the host.
 *
 *  ./test_starbase GAMES OPS: random games (RU, prices, allies, crew,
 *  fuel, cargo, escorts, crew bought, the bomb) and random operations
 *  through sb64.c; after each, the invariants: the crew, fuel and cargo
 *  within the capacities, each row's pieces its own, the guns in their
 *  slots, the landers and escorts within their numbers, each escort's
 *  crew within its ship's, the bomb's slots untouched; and the worth
 *  kept (the RU plus what the modules, landers, fuel, crew and escorts
 *  sell for: UQM refunds what it charges), except where UQM itself does
 *  not: the price of crew changing at CREW_EXPENSE_THRESHOLD, and an
 *  escort's first crewman bought with less RU than its ship costs.
 *
 *  ./test_starbase --auto N: sb_auto (N) from a new game; the CRC the
 *  C64's starbase overlay must match (tools/vicecamp.py --outfit).
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/sb64.h"

#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"

static long bad;

static void check (int ok, const char *what, long game, long op)
{
    if (!ok)
    {
        if (bad < 20)
            printf ("test_starbase: game %ld op %ld: %s\n", game, op, what);
        ++bad;
    }
}

static long worth (void)
{
    long w = (long) g_uqm.res_units;
    ph_u8 i, c;

    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        if (g_uqm.drive_slots[i] < EMPTY_SLOT)
            w += sb_cost (g_uqm.drive_slots[i]);
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        if (g_uqm.jet_slots[i] < EMPTY_SLOT)
            w += sb_cost (g_uqm.jet_slots[i]);
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        if (g_uqm.module_slots[i] < NUM_PURCHASE_MODULES)
            w += sb_cost (g_uqm.module_slots[i]);
    w += (long) g_uqm.landers * sb_cost (PLANET_LANDER);
    w += (long) (g_uqm.fuel / FUEL_TANK_SCALE) * g_uqm.fuel_cost;
    w += (long) g_uqm.crew_enlisted * g_uqm.crew_cost;
    for (i = 0; i < g_uqm.n_escorts; ++i)
        if ((c = ESC_CREW (i)) != 0)
            w += sb_ship_price (ESC_RACE (i))
                    + (long) (c - 1) * g_uqm.crew_cost;
    return w;
}

static ph_u16 bought (void)
{
    return (ph_u16) (GET_GAME_STATE (CREW_PURCHASED0)
            | GET_GAME_STATE (CREW_PURCHASED1) << 8);
}

/* a random game at the starbase */
static void setup (void)
{
    ph_u8 i, n, race;
    ph_u16 b;

    uqm_new_game ();
    g_uqm.res_units = (ph_u32) (rand () % 3 ? rand () % 30000 : rand () % 600);
    for (i = CREW_POD; i < NUM_PURCHASE_MODULES; ++i)
        g_uqm.module_cost[i] = (ph_u8) (rand () % 3 ? rand () % 50 : 0);
    g_uqm.module_cost[CREW_POD] = (ph_u8) (1 + rand () % 40);
    g_uqm.module_cost[PLANET_LANDER] = (ph_u8) (rand () % 20);
    g_uqm.module_cost[FUSION_THRUSTER] = (ph_u8) (rand () % 20);
    g_uqm.module_cost[TURNING_JETS] = (ph_u8) (rand () % 20);
    g_uqm.crew_cost = (ph_u8) (3 + 2 * (rand () % 2));
    g_uqm.fuel_cost = (ph_u8) (1 + rand () % 40);
    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        g_uqm.fleet[i].allied_state = (ph_u8) (rand () % 3 ? BAD_GUY
                : GOOD_GUY);
    /* the module slots: some random modules (no guns inside) */
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        if (rand () % 3 == 0)
            g_uqm.module_slots[i] = (ph_u8) (CREW_POD + rand () % 6);
    if (rand () % 4 == 0)
    {
        SET_GAME_STATE (CHMMR_BOMB_STATE, 3);
        for (i = 0; i < NUM_BOMB_MODULES; ++i)
            g_uqm.module_slots[i] = (ph_u8) (14 + i % 6);
    }
    g_uqm.crew_enlisted = (ph_u16) (rand () % (sis_crew_cap () + 1));
    g_uqm.fuel = (ph_u32) rand () % (sis_fuel_cap () + 1);
    g_uqm.element_mass = (ph_u16) (rand () % (sis_bay_cap () + 1));
    g_uqm.landers = (ph_u8) (rand () % (MAX_LANDERS + 1));
    n = (ph_u8) (rand () % (SB_HANGAR + 1));
    for (i = 0; i < n; ++i)
    {
        race = (ph_u8) (rand () % 20);
        esc_set (i, race, (ph_u8) (rand () % (sb_ship_crew (race) + 1)),
                (ph_u8) (5 + rand () % 16));
    }
    g_uqm.n_escorts = n;
    b = (ph_u16) (rand () % 2 ? rand () % 40 + 980 : rand () % 1500);
    SET_GAME_STATE (CREW_PURCHASED0, (ph_u8) b);
    SET_GAME_STATE (CREW_PURCHASED1, (ph_u8) (b >> 8));
    sb_fuel_round ();
}

static void invariants (long game, long op, const ph_u8 *bomb)
{
    ph_u8 i, p;

    check (g_uqm.crew_enlisted <= sis_crew_cap (), "crew over the pods",
            game, op);
    check (g_uqm.fuel <= sis_fuel_cap (), "fuel over the tanks", game, op);
    check (g_uqm.fuel % FUEL_TANK_SCALE == 0, "fuel not whole", game, op);
    check (g_uqm.element_mass <= sis_bay_cap (), "cargo over the bays",
            game, op);
    check (g_uqm.landers <= MAX_LANDERS, "landers", game, op);
    check (g_uqm.n_escorts <= SB_HANGAR, "escorts", game, op);
    check (g_uqm.res_units < 10000000ul, "RU wrapped", game, op);
    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        check (g_uqm.drive_slots[i] == FUSION_THRUSTER
                || g_uqm.drive_slots[i] == EMPTY_SLOT + 0, "a drive slot",
                game, op);
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        check (g_uqm.jet_slots[i] == TURNING_JETS
                || g_uqm.jet_slots[i] == EMPTY_SLOT + 1, "a jet slot",
                game, op);
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
    {
        p = g_uqm.module_slots[i];
        check ((p >= CREW_POD && p < EMPTY_SLOT) || p == EMPTY_SLOT + 2,
                "a module slot", game, op);
        check (!(p >= GUN_WEAPON && p <= CANNON_WEAPON && i > 0 && i < 13),
                "a gun inside", game, op);
        if (bomb && i < NUM_BOMB_MODULES)
            check (p == bomb[i], "the bomb's slot changed", game, op);
    }
    for (i = 0; i < g_uqm.n_escorts; ++i)
        check (ESC_CREW (i) <= sb_ship_crew (ESC_RACE (i)),
                "an escort's crew", game, op);
}

int main (int argc, char **argv)
{
    long games, ops, g, o, w0, n_ok = 0, n_skip = 0;
    ph_u8 k, row, slot, piece, which, r, cost0, special, i, bombed;
    ph_u8 bomb[NUM_BOMB_MODULES];
    ph_u16 b0;
    ph_u32 ru0;

    if (argc == 3 && strcmp (argv[1], "--auto") == 0)
    {
        uqm_new_game ();
        sb_auto ((ph_u16) atoi (argv[2]));
        printf ("sb_auto %s: crc %04x ru %lu escorts %u crew %u fuel %lu\n",
                argv[2], sb_crc (), (unsigned long) g_uqm.res_units,
                g_uqm.n_escorts, g_uqm.crew_enlisted,
                (unsigned long) g_uqm.fuel);
        return 0;
    }
    games = argc > 1 ? atol (argv[1]) : 2000;
    ops = argc > 2 ? atol (argv[2]) : 300;
    srand (1);
    for (g = 0; g < games; ++g)
    {
        setup ();
        bombed = GET_GAME_STATE (CHMMR_BOMB_STATE) == 3;
        memcpy (bomb, g_uqm.module_slots, NUM_BOMB_MODULES);
        invariants (g, -1, bombed ? bomb : 0);
        for (o = 0; o < ops; ++o)
        {
            w0 = worth ();
            b0 = bought ();
            cost0 = g_uqm.crew_cost;
            ru0 = g_uqm.res_units;
            special = 0;
            k = (ph_u8) (rand () % 9);
            if (k <= 2)
            {
                row = (ph_u8) (rand () % SB_ROWS);
                slot = (ph_u8) (rand () % sb_slots (row));
                piece = sb_first (row);
                if (row == SB_MODULE)
                    for (i = (ph_u8) (rand () % 12); i; --i)
                        piece = sb_next (slot, piece,
                                (ph_s8) (rand () % 2 ? 1 : -1));
                r = sb_install (row, slot, piece);
            }
            else if (k <= 4)
            {
                row = (ph_u8) (rand () % SB_ROWS);
                slot = (ph_u8) (rand () % sb_slots (row));
                r = sb_remove (row, slot);
            }
            else if (k == 5)
                r = sb_fuel ((ph_s8) (rand () % 2 ? 1 : -1));
            else if (k == 6)
                r = sb_n_allied () ? sb_buy (sb_allied (
                        (ph_u8) (rand () % sb_n_allied ()))) : SB_EMPTY;
            else
            {
                which = (ph_u8) (rand () % (g_uqm.n_escorts + 1));
                if (which == g_uqm.n_escorts)
                    which = SB_SIS;
                else if (ESC_CREW (which) == 0
                        && ru0 < sb_ship_price (ESC_RACE (which)))
                    special = 1;
                r = sb_crew (which, (ph_s8) (rand () % 2 ? 1 : -1));
                if (rand () % 3 == 0)
                    sb_crew_done (which);
            }
            invariants (g, o, bombed ? bomb : 0);
            if (r != SB_OK)
            {
                check (g_uqm.res_units == ru0 && worth () == w0,
                        "a refused operation changed something", g, o);
                continue;
            }
            if (special || g_uqm.crew_cost != cost0
                    || b0 == CREW_EXPENSE_THRESHOLD)
            {
                ++n_skip;
                continue;
            }
            ++n_ok;
            check (worth () == w0, "the worth changed", g, o);
        }
    }
    printf ("test_starbase: %ld games, %ld operations done (%ld with the "
            "worth checked, %ld at UQM's exceptions): %s\n", games,
            n_ok + n_skip, n_ok, n_skip,
            bad ? "FAILED" : "all invariants held");
    return bad ? 1 : 0;
}
