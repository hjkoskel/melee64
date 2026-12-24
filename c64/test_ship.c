/*
 *  test_ship.c - the ship's devices in their story situations
 *  (game/ship64.c, C64FULLUQMPORT.md §7.12, Phase 8's exit): each device
 *  where the story uses it, and where it does nothing; what follows it
 *  (dev_leave: the menu left for the flight; dev_comm: the conversation
 *  RaceCommunication's "fake load" picks); the roster's limits and the
 *  cargo's worth.
 *
 *  Strict C89, host.
 */

#include <stdio.h>
#include <string.h>

#include "game/ship64.h"
#include "game/sis64.h"
#include "game/grp64.h"
#include "data/stars64.h"
#include "data/plan64.h"
#include "game/res64.h"

res_state g_res;

static int bad, n_checks;

static void check (int ok, const char *what)
{
    ++n_checks;
    if (!ok)
    {
        printf ("test_ship: FAIL: %s\n", what);
        ++bad;
    }
}

/* a game at a place: hyperspace (0), a system (its star, not in orbit),
 * an orbit (the star, planet ip_planet - 1, in_orbit) */
static void at (ph_u8 activity, ph_u8 star, ph_u8 ip_planet, ph_u8 in_orbit)
{
    uqm_new_game ();
    g_uqm.activity = activity;
    g_uqm.star_index = star;
    g_uqm.ip_planet = ip_planet;
    g_uqm.in_orbit = in_orbit;
    g_uqm.grp_list = GRP_LIST_FILE;
    g_uqm.grp_list_n = 0;
}

/* one parked group of race r (grp64.h: the head of ip_group_q) */
static void group_of (ph_u8 r)
{
    g_uqm.grp_list = GRP_LIST_PARKED;
    g_uqm.grp_list_n = 1;
    g_uqm.grp_used = GRP_LIST_SIZE;
    memset (g_uqm.grp_pool, 0, GRP_LIST_SIZE);
    g_uqm.grp_pool[0] = r;
}

static int listed (ph_u8 dev)
{
    ph_u8 list[NUM_DEVICES], n, i;

    n = dev_inventory (list);
    for (i = 0; i < n; ++i)
        if (list[i] == dev)
            return 1;
    return 0;
}

static void devices (void)
{
    ph_u8 list[NUM_DEVICES];

    /* a new game: nothing aboard */
    at (IN_HYPERSPACE, 0, 0, 0);
    check (dev_inventory (list) == 0, "a new game's devices");

    /* the inventory, each flag its device */
    SET_GAME_STATE (PORTAL_SPAWNER_ON_SHIP, 1);
    SET_GAME_STATE (MOONBASE_ON_SHIP, 1);
    SET_GAME_STATE (ULTRON_CONDITION, 3);
    check (listed (PORTAL_SPAWNER_DEVICE) && listed (LUNAR_BASE_DEVICE)
            && listed (ULTRON_2_DEVICE) && !listed (ULTRON_1_DEVICE)
            && dev_inventory (list) == 3, "the inventory");

    /* the Portal Spawner: in hyperspace with the fuel, a portal; not
     * in quasispace, not short of fuel, not in a system */
    at (IN_HYPERSPACE, 0, 0, 0);
    g_uqm.fuel = PORTAL_FUEL_COST;
    check (dev_invoke (PORTAL_SPAWNER_DEVICE) == DEV_SUCCESS
            && g_uqm.fuel == 0 && GET_GAME_STATE (PORTAL_COUNTER) == 1
            && dev_leave (), "the portal opened");
    at (IN_HYPERSPACE, 0, 0, 0);
    g_uqm.fuel = PORTAL_FUEL_COST - 1;
    check (dev_invoke (PORTAL_SPAWNER_DEVICE) == DEV_FAILURE
            && g_uqm.fuel == PORTAL_FUEL_COST - 1 && !dev_leave (),
            "the portal without the fuel");
    at (IN_HYPERSPACE, 0, 0, 0);
    g_uqm.fuel = 5000;
    SET_GAME_STATE (ARILOU_SPACE_SIDE, 3);
    check (dev_invoke (PORTAL_SPAWNER_DEVICE) == DEV_FAILURE,
            "the portal in quasispace");
    at (IN_INTERPLANETARY, SOL_DEFINED, 0, 0);
    g_uqm.fuel = 5000;
    check (dev_invoke (PORTAL_SPAWNER_DEVICE) == DEV_FAILURE,
            "the portal in a system");

    /* the Sun Device: in orbit of the Chmmr's planet, they emerge (an
     * encounter: the Chmmr's ship); in another orbit, a flash only; out
     * of orbit, nothing */
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 1);
    check (dev_invoke (SUN_EFFICIENCY_DEVICE) == DEV_SUCCESS_QUIET
            && dev_flash && dev_npc == CHMMR_SHIP
            && GET_GAME_STATE (CHMMR_EMERGING) == 1
            && (g_uqm.activity & START_ENCOUNTER) && dev_leave (),
            "the Sun Device at the Chmmr");
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 3, 1);
    check (dev_invoke (SUN_EFFICIENCY_DEVICE) == DEV_SUCCESS_QUIET
            && dev_flash && dev_npc == 0xFF
            && !GET_GAME_STATE (CHMMR_EMERGING) && !dev_leave (),
            "the Sun Device at another planet");
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 2);
    check (dev_invoke (SUN_EFFICIENCY_DEVICE) == DEV_SUCCESS_QUIET
            && !GET_GAME_STATE (CHMMR_EMERGING), "the Sun Device at a moon");
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 0);
    check (dev_invoke (SUN_EFFICIENCY_DEVICE) == DEV_FAILURE && !dev_flash,
            "the Sun Device out of orbit");

    /* the casters: in hyperspace, heard (the Umgah, the Burvix; not in
     * quasispace); at the Chmmr's planet, the Chmmr (not unleashed);
     * at the Ilwrath's home, the Ilwrath (bit 4); an Ilwrath ship in a
     * system (bit 5); elsewhere nothing */
    at (IN_HYPERSPACE, 0, 0, 0);
    check (dev_invoke (UMGAH_HYPERWAVE_DEVICE) == DEV_SUCCESS
            && GET_GAME_STATE (USED_BROADCASTER) == 1 && !dev_leave (),
            "the caster in hyperspace");
    at (IN_HYPERSPACE, 0, 0, 0);
    SET_GAME_STATE (ARILOU_SPACE_SIDE, 2);
    check (dev_invoke (BURVIX_HYPERWAVE_DEVICE) == DEV_FAILURE,
            "the caster in quasispace");
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 1);
    check (dev_invoke (UMGAH_HYPERWAVE_DEVICE) == DEV_SUCCESS
            && dev_leave () && dev_comm () == CHMMR_CONVERSATION,
            "the caster at the Chmmr");
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 1);
    SET_GAME_STATE (CHMMR_UNLEASHED, 1);
    check (dev_invoke (UMGAH_HYPERWAVE_DEVICE) == DEV_FAILURE,
            "the caster at the unleashed Chmmr");
    at (IN_INTERPLANETARY, ILWRATH_DEFINED, 0, 0);
    check (dev_invoke (BURVIX_HYPERWAVE_DEVICE) == DEV_SUCCESS
            && GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == 1 << 4
            && dev_comm () == ILWRATH_CONVERSATION,
            "the caster at the Ilwrath's home");
    at (IN_INTERPLANETARY, SOL_DEFINED, 0, 0);
    group_of (ILWRATH_SHIP);
    check (dev_invoke (UMGAH_HYPERWAVE_DEVICE) == DEV_SUCCESS
            && GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == 1 << 5
            && dev_comm () == ILWRATH_CONVERSATION,
            "the caster with an Ilwrath ship near");
    at (IN_INTERPLANETARY, SOL_DEFINED, 0, 0);
    group_of (SPATHI_SHIP);
    check (dev_invoke (UMGAH_HYPERWAVE_DEVICE) == DEV_FAILURE
            && !dev_leave (), "the caster at Sol");

    /* the Talking Pet: its conversation; a ship near, compelled; at
     * the Sa-Matra, the Ur-Quan confused */
    at (IN_HYPERSPACE, 0, 0, 0);
    check (dev_invoke (TALKING_PET_DEVICE) == DEV_SUCCESS && dev_leave ()
            && dev_comm () == TALKING_PET_CONVERSATION
            && !GET_GAME_STATE (SHIP_TO_COMPEL), "the Talking Pet alone");
    at (IN_HYPERSPACE, 0, 0, 0);
    g_uqm.n_enc = 1;
    check (dev_invoke (TALKING_PET_DEVICE) == DEV_SUCCESS
            && GET_GAME_STATE (SHIP_TO_COMPEL) == 1,
            "the Talking Pet, a ship near");
    at (IN_INTERPLANETARY, SAMATRA_DEFINED, 0, 0);
    group_of (URQUAN_SHIP);
    check (dev_invoke (TALKING_PET_DEVICE) == DEV_SUCCESS
            && GET_GAME_STATE (SHIP_TO_COMPEL) == 1
            && GET_GAME_STATE (READY_TO_CONFUSE_URQUAN) == 1,
            "the Talking Pet at the Sa-Matra");

    /* the Spathi at Pluto first (comm.c: FOUND_PLUTO_SPATHI) */
    at (IN_INTERPLANETARY, SOL_DEFINED, 0, 0);
    SET_GAME_STATE (FOUND_PLUTO_SPATHI, 1);
    check (dev_comm () == SPATHI_CONVERSATION, "the Spathi first");

    /* the Ultron: each piece adds to it, from the broken one; none
     * without it */
    at (IN_HYPERSPACE, 0, 0, 0);
    SET_GAME_STATE (ROSY_SPHERE_ON_SHIP, 1);
    check (dev_invoke (ROSY_SPHERE_DEVICE) == DEV_FAILURE
            && GET_GAME_STATE (ROSY_SPHERE_ON_SHIP),
            "a piece without the Ultron");
    SET_GAME_STATE (ULTRON_CONDITION, 1);
    SET_GAME_STATE (AQUA_HELIX_ON_SHIP, 1);
    SET_GAME_STATE (CLEAR_SPINDLE_ON_SHIP, 1);
    SET_GAME_STATE (DISCUSSED_ULTRON, 1);
    check (dev_invoke (ROSY_SPHERE_DEVICE) == DEV_SUCCESS
            && !GET_GAME_STATE (ROSY_SPHERE_ON_SHIP)
            && !GET_GAME_STATE (DISCUSSED_ULTRON)
            && listed (ULTRON_1_DEVICE), "the Rosy Sphere");
    check (dev_invoke (AQUA_HELIX_DEVICE) == DEV_SUCCESS
            && dev_invoke (CLEAR_SPINDLE_DEVICE) == DEV_SUCCESS
            && listed (ULTRON_3_DEVICE) && !listed (AQUA_HELIX_DEVICE)
            && !listed (CLEAR_SPINDLE_DEVICE) && !dev_leave (),
            "the Ultron whole");

    /* the Utwig bomb: the flagship gone, the game's end */
    at (IN_INTERPLANETARY, SOL_DEFINED, 0, 0);
    SET_GAME_STATE (UTWIG_BOMB_ON_SHIP, 1);
    SET_GAME_STATE (UTWIG_BOMB, 1);
    check (dev_invoke (UTWIG_BOMB_DEVICE) == DEV_SUCCESS
            && g_uqm.crew_enlisted == 0xFFFF && !GET_GAME_STATE (UTWIG_BOMB)
            && dev_leave (), "the bomb");

    /* the rest: nothing happens (the Maidens, the Taalo, the eggs, the
     * shuttle, the beast, the Warp Pod, the Lunar base, the Ultron) */
    at (IN_INTERPLANETARY, CHMMR_DEFINED, 2, 1);
    check (dev_invoke (MAIDENS_DEVICE) == DEV_FAILURE
            && dev_invoke (TAALO_PROTECTOR_DEVICE) == DEV_FAILURE
            && dev_invoke (EGG_CASING0_DEVICE) == DEV_FAILURE
            && dev_invoke (SYREEN_SHUTTLE_DEVICE) == DEV_FAILURE
            && dev_invoke (VUX_BEAST_DEVICE) == DEV_FAILURE
            && dev_invoke (URQUAN_WARP_DEVICE) == DEV_FAILURE
            && dev_invoke (LUNAR_BASE_DEVICE) == DEV_FAILURE
            && dev_invoke (ULTRON_3_DEVICE) == DEV_FAILURE
            && !dev_leave (), "the others");
}

static void roster (void)
{
    at (IN_HYPERSPACE, 0, 0, 0);
    g_uqm.n_escorts = 1;
    esc_set (0, SPATHI_SHIP, 29, 0);
    g_uqm.crew_enlisted = 2;
    /* up to the template's crew (the Spathi: 30), the flagship's last
     * crewman */
    check (roster_delta (0, 1) && ESC_CREW (0) == 30
            && g_uqm.crew_enlisted == 1, "a crewman over");
    check (!roster_delta (0, 1) && g_uqm.crew_enlisted == 1,
            "over the template");
    /* down to one, never none */
    esc_set_crew (0, 2);
    check (roster_delta (0, -1) && ESC_CREW (0) == 1
            && g_uqm.crew_enlisted == 2, "a crewman back");
    check (!roster_delta (0, -1) && ESC_CREW (0) == 1, "the last stays");
    /* the flagship: none to give; no room to take */
    esc_set_crew (0, 5);
    g_uqm.crew_enlisted = 0;
    check (!roster_delta (0, 1), "the flagship empty");
    g_uqm.crew_enlisted = sis_crew_cap ();
    check (!roster_delta (0, -1), "the flagship full");
}

int main (void)
{
    devices ();
    roster ();
    check (cargo_worth[0] == 1 && cargo_worth[NUM_ELEMENT_CATEGORIES - 1]
            == 25, "the cargo's worth");
    printf ("test_ship: %d checks, %s\n", n_checks,
            bad ? "FAILED" : "every device as in the story");
    return bad ? 1 : 0;
}
