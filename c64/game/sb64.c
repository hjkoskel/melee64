/*
 *  sb64.c - the starbase's rules (sb64.h): outfit.c's DoInstallModule
 *  and ChangeFuelQuantity, shipyard.c's DoModifyShips and
 *  CrewTransaction, without their drawing.
 *
 *  Strict C89.
 */

#include <string.h>
#include "sb64.h"

#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#define CHMMR_BOMB_DONE 3           /* CHMMR_BOMB_STATE: installed */

static ph_u8 *row_slots (ph_u8 row)
{
    return row == SB_DRIVE ? g_uqm.drive_slots
            : row == SB_JET ? g_uqm.jet_slots : g_uqm.module_slots;
}

ph_u8 sb_slots (ph_u8 row)
{
    static const ph_u8 n[SB_ROWS] =
    {
        NUM_DRIVE_SLOTS, NUM_JET_SLOTS, NUM_MODULE_SLOTS, MAX_LANDERS
    };
    return n[row];
}

ph_u8 sb_piece (ph_u8 row, ph_u8 slot)
{
    if (row == SB_LANDER)
        return (ph_u8) (slot < g_uqm.landers ? PLANET_LANDER
                : EMPTY_SLOT + SB_LANDER);
    return row_slots (row)[slot];
}

ph_u8 sb_locked (ph_u8 row, ph_u8 slot)
{
    if (GET_GAME_STATE (CHMMR_BOMB_STATE) != CHMMR_BOMB_DONE)
        return 0;
    return (ph_u8) (row == SB_LANDER
            || (row == SB_MODULE && slot < NUM_BOMB_MODULES));
}

ph_u16 sb_cost (ph_u8 piece)
{
    return (ph_u16) (g_uqm.module_cost[piece] * MODULE_COST_SCALE);
}

ph_u8 sb_first (ph_u8 row)
{
    /* new_slot_piece -= EMPTY_SLOT - 1; above CREW_POD: the lander */
    return (ph_u8) (row == SB_LANDER ? PLANET_LANDER : row + 1);
}

/* the gun modules only in the first slot and the last three */
static ph_u8 offered (ph_u8 slot, ph_u8 piece)
{
    if (g_uqm.module_cost[piece] == 0)
        return 0;
    return (ph_u8) !(piece >= GUN_WEAPON && piece <= CANNON_WEAPON
            && slot > 0 && slot < 13);
}

ph_u8 sb_next (ph_u8 slot, ph_u8 piece, ph_s8 dir)
{
    do
    {
        if (dir < 0)
        {
            if (piece-- == CREW_POD)
                piece = NUM_PURCHASE_MODULES - 1;
        }
        else if (piece++ == NUM_PURCHASE_MODULES - 1)
            piece = CREW_POD;
    } while (!offered (slot, piece));
    return piece;
}

ph_u8 sb_install (ph_u8 row, ph_u8 slot, ph_u8 piece)
{
    ph_u16 cost;

    if (sb_locked (row, slot))
        return SB_LOCKED;
    if (sb_piece (row, slot) < EMPTY_SLOT)
        return SB_FULL;
    if (row == SB_MODULE ? piece < CREW_POD
            || piece >= NUM_PURCHASE_MODULES || !offered (slot, piece)
            : piece != sb_first (row))
        return SB_FULL;             /* (not this row's) */
    cost = sb_cost (piece);
    if (g_uqm.res_units < cost)
        return SB_NO_RU;
    if (row == SB_LANDER)
        ++g_uqm.landers;
    else
        row_slots (row)[slot] = piece;
    sis_delta (UNDEFINED_DELTA, UNDEFINED_DELTA, (ph_i16) -(ph_i16) cost);
    return SB_OK;
}

ph_u8 sb_remove (ph_u8 row, ph_u8 slot)
{
    ph_u8 old;
    ph_u32 volume;

    if (sb_locked (row, slot))
        return SB_LOCKED;
    old = sb_piece (row, slot);
    if (old >= EMPTY_SLOT)
        return SB_EMPTY;
    if (old == CREW_POD)
    {
        if (g_uqm.crew_enlisted
                > CREW_POD_CAPACITY * (sis_count (CREW_POD) - 1))
            return SB_CREW;
    }
    else if (old == FUEL_TANK || old == HIGHEFF_FUELSYS)
    {
        volume = (ph_u32) sis_count (FUEL_TANK) * FUEL_TANK_CAPACITY
                + (ph_u32) sis_count (HIGHEFF_FUELSYS) * HEFUEL_TANK_CAPACITY
                - (old == FUEL_TANK ? FUEL_TANK_CAPACITY
                : HEFUEL_TANK_CAPACITY);
        if (g_uqm.fuel > volume + FUEL_RESERVE)
            return SB_FUEL;
    }
    else if (old == STORAGE_BAY)
    {
        if (g_uqm.element_mass
                > STORAGE_BAY_CAPACITY * (sis_count (STORAGE_BAY) - 1))
            return SB_CARGO;
    }
    if (row == SB_LANDER)
        --g_uqm.landers;
    else
        row_slots (row)[slot] = (ph_u8) (EMPTY_SLOT + row);
    sis_delta (UNDEFINED_DELTA, UNDEFINED_DELTA, (ph_i16) sb_cost (old));
    return SB_OK;
}

/* --- fuel ----------------------------------------------------------- */

void sb_fuel_round (void)
{
    g_uqm.fuel = (g_uqm.fuel + (FUEL_TANK_SCALE >> 1)) / FUEL_TANK_SCALE
            * FUEL_TANK_SCALE;
}

ph_u8 sb_fuel (ph_s8 dir)
{
    if (dir > 0)
    {
        if (sis_fuel_cap () <= g_uqm.fuel)
            return SB_FULL;
        if (g_uqm.res_units < g_uqm.fuel_cost)
            return SB_NO_RU;
        sis_delta (0, FUEL_TANK_SCALE, (ph_i16) -(ph_i16) g_uqm.fuel_cost);
    }
    else
    {
        if (!g_uqm.fuel)
            return SB_EMPTY;
        sis_delta (0, -FUEL_TANK_SCALE, g_uqm.fuel_cost);
    }
    return SB_OK;
}

/* --- the shipyard --------------------------------------------------- */

ph_u8 sb_n_allied (void)
{
    ph_u8 i, n = 0;

    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        if (g_uqm.fleet[i].allied_state == GOOD_GUY)
            ++n;
    return n;
}

ph_u8 sb_allied (ph_u8 k)
{
    ph_u8 i;

    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        if (g_uqm.fleet[i].allied_state == GOOD_GUY && k-- == 0)
            break;
    return i;
}

ph_u16 sb_ship_price (ph_u8 race)
{
    return (ph_u16) (sis_ship_cost[race] * 100u);
}

ph_u8 sb_ship_crew (ph_u8 race)
{
    return fleet_crew[race][0] < fleet_crew[race][1] ? fleet_crew[race][0]
            : fleet_crew[race][1];
}

ph_u8 sb_buy (ph_u8 race)
{
    ph_u8 name;
    ph_u16 price = sb_ship_price (race);

    if (g_uqm.res_units < price)
        return SB_NO_RU;
    name = esc_name_captain (race);     /* (CloneShipFragment: first) */
    if (g_uqm.n_escorts >= SB_HANGAR)
        return SB_FULL;
    esc_set (g_uqm.n_escorts, race, 1, name);
    ++g_uqm.n_escorts;
    sis_delta (UNDEFINED_DELTA, UNDEFINED_DELTA, (ph_i16) -(ph_i16) price);
    return SB_OK;
}

#define CREW_BOUGHT() ((ph_u16) (GET_GAME_STATE (CREW_PURCHASED0) \
        | GET_GAME_STATE (CREW_PURCHASED1) << 8))

/* CrewTransaction */
static void crew_transaction (ph_s8 delta)
{
    ph_i16 bought = (ph_i16) CREW_BOUGHT () + delta;

    if (bought < 0)
        bought = delta < 0 ? 0 : 0x7FFF;
    else if (delta > 0)
    {
        if (bought >= CREW_EXPENSE_THRESHOLD
                && bought - delta < CREW_EXPENSE_THRESHOLD)
            g_uqm.crew_cost += 2;
    }
    else if (bought < CREW_EXPENSE_THRESHOLD
            && bought - delta >= CREW_EXPENSE_THRESHOLD)
        g_uqm.crew_cost -= 2;
    if (ActivateStarShip (SHOFIXTI_SHIP, CHECK_ALLIANCE) != GOOD_GUY)
    {
        SET_GAME_STATE (CREW_PURCHASED0, (ph_u8) bought);
        SET_GAME_STATE (CREW_PURCHASED1, (ph_u8) (bought >> 8));
    }
}

/* a crewman dismissed: CrewCost, less 2 at the threshold */
static ph_i16 crew_refund (void)
{
    return (ph_i16) (g_uqm.crew_cost
            - (CREW_BOUGHT () == CREW_EXPENSE_THRESHOLD ? 2 : 0));
}

ph_u8 sb_crew (ph_u8 which, ph_s8 dir)
{
    ph_u8 crew, race;

    if (which == SB_SIS)
    {
        if (dir > 0)
        {
            if (sis_crew_cap () <= g_uqm.crew_enlisted)
                return SB_FULL;
            if (g_uqm.res_units < g_uqm.crew_cost)
                return SB_NO_RU;
            sis_delta (1, 0, (ph_i16) -(ph_i16) g_uqm.crew_cost);
        }
        else
        {
            if (!g_uqm.crew_enlisted)
                return SB_EMPTY;
            sis_delta (-1, 0, crew_refund ());
        }
    }
    else
    {
        crew = ESC_CREW (which);
        race = ESC_RACE (which);
        if (dir > 0)
        {
            /* (UQM checks the RU against the crew's price, also when
             * the first crewman pays for the ship) */
            if (g_uqm.res_units < g_uqm.crew_cost)
                return SB_NO_RU;
            if (crew >= sb_ship_crew (race))
                return SB_FULL;
            sis_delta (0, 0, crew ? (ph_i16) -(ph_i16) g_uqm.crew_cost
                    : (ph_i16) -(ph_i16) sb_ship_price (race));
            esc_set_crew (which, crew + 1);
        }
        else
        {
            if (!crew)
                return SB_EMPTY;
            sis_delta (0, 0, crew > 1 ? crew_refund ()
                    : (ph_i16) sb_ship_price (race));
            esc_set_crew (which, crew - 1);
        }
    }
    crew_transaction (dir);
    return SB_OK;
}

void sb_crew_done (ph_u8 which)
{
    ph_u8 i;

    if (which >= g_uqm.n_escorts || ESC_CREW (which))
        return;
    for (i = which; (ph_u8) (i + 1) < g_uqm.n_escorts; ++i)
    {
        g_uqm.escort_race[i] = g_uqm.escort_race[i + 1];
        g_uqm.escort_crew[i] = g_uqm.escort_crew[i + 1];
    }
    --g_uqm.n_escorts;
}

/* --- the check ------------------------------------------------------ */

static ph_u16 rnd_state;

static ph_u16 rnd (ph_u16 n)
{
    rnd_state = (ph_u16) (rnd_state * 25173u + 13849u);
    return (ph_u16) ((rnd_state >> 4) % n);
}

void sb_auto (ph_u16 n)
{
    static const ph_u8 cost[20] =
    {
        10, 10, 10, 40, 15, 10, 0, 40, 0, 40, 0, 0, 0, 0
    };
    ph_u8 i, k, row, slot, piece, which;

    /* the flagship of a new game (gnew64.c), 9,000 RU, three allies */
    memset (g_uqm.drive_slots, EMPTY_SLOT + 0, NUM_DRIVE_SLOTS);
    g_uqm.drive_slots[5] = g_uqm.drive_slots[6] = FUSION_THRUSTER;
    memset (g_uqm.jet_slots, EMPTY_SLOT + 1, NUM_JET_SLOTS);
    g_uqm.jet_slots[0] = g_uqm.jet_slots[6] = TURNING_JETS;
    memset (g_uqm.module_slots, EMPTY_SLOT + 2, NUM_MODULE_SLOTS);
    g_uqm.module_slots[15] = GUN_WEAPON;
    g_uqm.module_slots[2] = CREW_POD;
    g_uqm.module_slots[8] = STORAGE_BAY;
    g_uqm.module_slots[1] = FUEL_TANK;
    memcpy (g_uqm.module_cost, cost, sizeof cost);
    g_uqm.module_cost[BLASTER_WEAPON] = 30;     /* (more on offer) */
    g_uqm.module_cost[TRACKING_SYSTEM] = 25;
    g_uqm.crew_enlisted = CREW_POD_CAPACITY;
    g_uqm.fuel = 10 * FUEL_TANK_SCALE + 37;
    g_uqm.crew_cost = 3;
    g_uqm.fuel_cost = 20;
    g_uqm.landers = 1;
    g_uqm.element_mass = 120;
    g_uqm.res_units = 9000;
    g_uqm.n_escorts = 0;
    g_uqm.seed = 0x5EED;
    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        g_uqm.fleet[i].allied_state = (ph_u8) (i == HUMAN_SHIP
                || i == SPATHI_SHIP || i == ARILOU_SHIP ? GOOD_GUY
                : BAD_GUY);
    SET_GAME_STATE (CREW_PURCHASED0, 0);
    SET_GAME_STATE (CREW_PURCHASED1, 0);
    SET_GAME_STATE (CHMMR_BOMB_STATE, 0);
    rnd_state = 1;
    sb_fuel_round ();

    while (n--)
    {
        k = (ph_u8) rnd (10);
        if (k <= 2)
        {
            row = (ph_u8) rnd (SB_ROWS);
            slot = (ph_u8) rnd (sb_slots (row));
            piece = sb_first (row);
            if (row == SB_MODULE)
                for (i = (ph_u8) rnd (8); i; --i)
                    piece = sb_next (slot, piece, 1);
            (void) sb_install (row, slot, piece);
        }
        else if (k <= 4)
        {
            row = (ph_u8) rnd (SB_ROWS);
            slot = (ph_u8) rnd (sb_slots (row));
            (void) sb_remove (row, slot);
        }
        else if (k == 5)
            for (i = (ph_u8) rnd (20); i; --i)
                (void) sb_fuel (1);
        else if (k == 6)
            for (i = (ph_u8) rnd (10); i; --i)
                (void) sb_fuel (-1);
        else if (k == 7)
            (void) sb_buy (sb_allied ((ph_u8) rnd (sb_n_allied ())));
        else
        {
            which = (ph_u8) rnd ((ph_u16) (g_uqm.n_escorts + 1));
            if (which == g_uqm.n_escorts)
                which = SB_SIS;
            k = (ph_u8) (k == 9 ? 1 : (ph_u8) rnd (2));
            for (i = (ph_u8) rnd (6); i; --i)
                (void) sb_crew (which, (ph_s8) (k ? 1 : -1));
            sb_crew_done (which);
        }
    }
}

static ph_u16 crc;

static void crc_byte (ph_u8 b)
{
    ph_u8 i;

    crc ^= (ph_u16) b << 8;
    for (i = 0; i < 8; ++i)
        crc = (ph_u16) (crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1);
}

static void crc_bytes (const ph_u8 *p, ph_u8 n)
{
    while (n--)
        crc_byte (*p++);
}

static void crc_word (ph_u32 v)
{
    crc_byte ((ph_u8) v);
    crc_byte ((ph_u8) (v >> 8));
    crc_byte ((ph_u8) (v >> 16));
    crc_byte ((ph_u8) (v >> 24));
}

ph_u16 sb_crc (void)
{
    crc = 0xFFFF;
    crc_bytes (g_uqm.drive_slots, NUM_DRIVE_SLOTS);
    crc_bytes (g_uqm.jet_slots, NUM_JET_SLOTS);
    crc_bytes (g_uqm.module_slots, NUM_MODULE_SLOTS);
    crc_byte (g_uqm.landers);
    crc_word (g_uqm.crew_enlisted);
    crc_word (g_uqm.fuel);
    crc_word (g_uqm.res_units);
    crc_byte (g_uqm.crew_cost);
    crc_byte (g_uqm.n_escorts);
    crc_bytes (g_uqm.escort_race, g_uqm.n_escorts);
    crc_bytes (g_uqm.escort_crew, g_uqm.n_escorts);
    crc_byte ((ph_u8) GET_GAME_STATE (CREW_PURCHASED0));
    crc_byte ((ph_u8) GET_GAME_STATE (CREW_PURCHASED1));
    return crc;
}
