/*
 *  ship64.c - the ship's systems' rules (ship64.h): UQM's devices.c
 *  (InventoryDevices, InvokeDevice, UseCaster, DevicesMenu's end),
 *  comm.c RaceCommunication's "fake load" branch, roster.c
 *  DeltaSupportCrew and cargo.c's worths.
 *
 *  Strict C89.
 */

#include "ship64.h"
#include "sis64.h"
#include "grp64.h"
#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

ph_u8 dev_npc, dev_flash;

const ph_u8 cargo_worth[NUM_ELEMENT_CATEGORIES] = { 1, 2, 3, 4, 5, 6, 8, 25 };

/* --- InventoryDevices ------------------------------------------------- */

ph_u8 dev_inventory (ph_u8 *list)
{
    ph_u8 i, n = 0, on;

    for (i = 0; i < NUM_DEVICES; ++i)
    {
        switch (i)
        {
            case ROSY_SPHERE_DEVICE:
                on = GET_GAME_STATE (ROSY_SPHERE_ON_SHIP);
                break;
            case ARTIFACT_2_DEVICE:
                on = GET_GAME_STATE (ARTIFACT_2_ON_SHIP);
                break;
            case ARTIFACT_3_DEVICE:
                on = GET_GAME_STATE (ARTIFACT_3_ON_SHIP);
                break;
            case SUN_EFFICIENCY_DEVICE:
                on = GET_GAME_STATE (SUN_DEVICE_ON_SHIP);
                break;
            case UTWIG_BOMB_DEVICE:
                on = GET_GAME_STATE (UTWIG_BOMB_ON_SHIP);
                break;
            case ULTRON_0_DEVICE:
            case ULTRON_1_DEVICE:
            case ULTRON_2_DEVICE:
            case ULTRON_3_DEVICE:
                on = GET_GAME_STATE (ULTRON_CONDITION)
                        == i - ULTRON_0_DEVICE + 1;
                break;
            case MAIDENS_DEVICE:
                on = GET_GAME_STATE (MAIDENS_ON_SHIP);
                break;
            case TALKING_PET_DEVICE:
                on = GET_GAME_STATE (TALKING_PET_ON_SHIP);
                break;
            case AQUA_HELIX_DEVICE:
                on = GET_GAME_STATE (AQUA_HELIX_ON_SHIP);
                break;
            case CLEAR_SPINDLE_DEVICE:
                on = GET_GAME_STATE (CLEAR_SPINDLE_ON_SHIP);
                break;
            case UMGAH_HYPERWAVE_DEVICE:
                on = GET_GAME_STATE (UMGAH_BROADCASTERS_ON_SHIP);
                break;
            case TAALO_PROTECTOR_DEVICE:
                on = GET_GAME_STATE (TAALO_PROTECTOR_ON_SHIP);
                break;
            case EGG_CASING0_DEVICE:
                on = GET_GAME_STATE (EGG_CASE0_ON_SHIP);
                break;
            case EGG_CASING1_DEVICE:
                on = GET_GAME_STATE (EGG_CASE1_ON_SHIP);
                break;
            case EGG_CASING2_DEVICE:
                on = GET_GAME_STATE (EGG_CASE2_ON_SHIP);
                break;
            case SYREEN_SHUTTLE_DEVICE:
                on = GET_GAME_STATE (SYREEN_SHUTTLE_ON_SHIP);
                break;
            case VUX_BEAST_DEVICE:
                on = GET_GAME_STATE (VUX_BEAST_ON_SHIP);
                break;
            case PORTAL_SPAWNER_DEVICE:
                on = GET_GAME_STATE (PORTAL_SPAWNER_ON_SHIP);
                break;
            case URQUAN_WARP_DEVICE:
                on = GET_GAME_STATE (PORTAL_KEY_ON_SHIP);
                break;
            case BURVIX_HYPERWAVE_DEVICE:
                on = GET_GAME_STATE (BURV_BROADCASTERS_ON_SHIP);
                break;
            case LUNAR_BASE_DEVICE:
                on = GET_GAME_STATE (MOONBASE_ON_SHIP);
                break;
            default:                /* the data plates, the destruct code
                                     * (#ifdef NEVER): never listed      */
                on = 0;
                break;
        }
        if (on)
            list[n++] = i;
    }
    return n;
}

/* --- InvokeDevice ----------------------------------------------------- */

#define in_hyperspace() ((ph_u8) g_uqm.activity == IN_HYPERSPACE)
#define in_system()     ((ph_u8) g_uqm.activity == IN_INTERPLANETARY)
/* playerInPlanetOrbit; matchWorld (..., 1, MATCH_PLANET): the second
 * planet itself, not a moon */
#define in_orbit()      (in_system () && g_uqm.in_orbit)
#define at_planet_1()   (g_uqm.in_orbit == 1 && g_uqm.ip_planet == 2)

/* the race of the head of ip_group_q (parked: grp64.h), or 0xFF */
static ph_u8 first_group_race (void)
{
    if (g_uqm.grp_list != GRP_LIST_PARKED || !g_uqm.grp_list_n)
        return 0xFF;
    return g_uqm.grp_pool[g_uqm.grp_used
            - (ph_u16) g_uqm.grp_list_n * GRP_LIST_SIZE];
}

/* an encounter started (CurrentActivity |= START_ENCOUNTER; with
 * CHECK_LOAD in NextActivity: dev_npc 0xFF) */
static void start_encounter (void)
{
    g_uqm.activity |= START_ENCOUNTER;
}

/* an Ultron piece added (the Rosy Sphere, the Aqua Helix, the Clear
 * Spindle) */
static ph_u8 ultron_piece (ph_u16 on_ship, ph_u16 end_on_ship)
{
    ph_u8 val = GET_GAME_STATE (ULTRON_CONDITION);

    if (!val)
        return DEV_FAILURE;
    SET_GAME_STATE (ULTRON_CONDITION, val + 1);
    setGameState (on_ship, end_on_ship, 0);
    SET_GAME_STATE (DISCUSSED_ULTRON, 0);
    SET_GAME_STATE (SUPOX_ULTRON_HELP, 0);
    return DEV_SUCCESS;
}

/* UseCaster: the Umgah's or the Burvix's hyperwave caster */
static ph_u8 use_caster (void)
{
    if (in_hyperspace ())
    {
        if (GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1)
        {
            SET_GAME_STATE (USED_BROADCASTER, 1);
            return DEV_SUCCESS;
        }
        return DEV_FAILURE;
    }
    if (!in_system ())
        return DEV_FAILURE;
    if (g_uqm.in_orbit && at_planet_1 ()
            && g_uqm.star_index == CHMMR_DEFINED
            && !GET_GAME_STATE (CHMMR_UNLEASHED))
    {
        /* in orbit around the Chenjesu/Mmrnmhrm home planet (the
         * groups: kept parked, as PutGroupInfo (GROUP_SAVE_IP) keeps
         * them) */
        start_encounter ();
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
        return DEV_SUCCESS;
    }
    if ((g_uqm.star_index == ILWRATH_DEFINED
            && ActivateStarShip (ILWRATH_SHIP, SPHERE_TRACKING))
            || first_group_race () == ILWRATH_SHIP)
    {
        /* the Ilwrath home system (they are alive), or an Ilwrath ship
         * in the system */
        start_encounter ();
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA,
                g_uqm.star_index == ILWRATH_DEFINED ? 1 << 4 : 1 << 5);
        return DEV_SUCCESS;
    }
    return DEV_FAILURE;
}

ph_u8 dev_invoke (ph_u8 device)
{
    dev_npc = 0xFF;
    dev_flash = 0;
    switch (device)
    {
        case ROSY_SPHERE_DEVICE:
            return ultron_piece (ROSY_SPHERE_ON_SHIP, END_ROSY_SPHERE_ON_SHIP);
        case AQUA_HELIX_DEVICE:
            return ultron_piece (AQUA_HELIX_ON_SHIP, END_AQUA_HELIX_ON_SHIP);
        case CLEAR_SPINDLE_DEVICE:
            return ultron_piece (CLEAR_SPINDLE_ON_SHIP,
                    END_CLEAR_SPINDLE_ON_SHIP);
        case SUN_EFFICIENCY_DEVICE:
            if (!in_orbit ())
                break;
            dev_flash = 1;          /* (FadeAllToWhite, then back) */
            if (g_uqm.star_index == CHMMR_DEFINED && at_planet_1 ())
            {
                SET_GAME_STATE (CHMMR_EMERGING, 1);
                start_encounter ();
                dev_npc = CHMMR_SHIP;   /* CloneShipFragment */
            }
            return DEV_SUCCESS_QUIET;
        case UTWIG_BOMB_DEVICE:
            SET_GAME_STATE (UTWIG_BOMB, 0);
            g_uqm.activity &= (ph_u16) ~IN_BATTLE;
            g_uqm.crew_enlisted = 0xFFFF;
            return DEV_SUCCESS;
        case TALKING_PET_DEVICE:
            start_encounter ();
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0);
            if (in_hyperspace ())
            {
                if (g_uqm.n_enc)    /* GetHeadEncounter () */
                    SET_GAME_STATE (SHIP_TO_COMPEL, 1);
                g_uqm.activity &= (ph_u16) ~IN_BATTLE;
            }
            else
            {
                if (first_group_race () != 0xFF)
                    SET_GAME_STATE (SHIP_TO_COMPEL, 1);
                if (g_uqm.star_index == SAMATRA_DEFINED)
                    SET_GAME_STATE (READY_TO_CONFUSE_URQUAN, 1);
            }
            return DEV_SUCCESS;
        case UMGAH_HYPERWAVE_DEVICE:
        case BURVIX_HYPERWAVE_DEVICE:
            return use_caster ();
        case PORTAL_SPAWNER_DEVICE:
            if (in_hyperspace ()
                    && GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1
                    && g_uqm.fuel >= PORTAL_FUEL_COST)
            {
                g_uqm.fuel -= PORTAL_FUEL_COST;
                SET_GAME_STATE (PORTAL_COUNTER, 1);
                return DEV_SUCCESS;
            }
            break;
        default:                    /* the rest: nothing to do with them */
            break;
    }
    return DEV_FAILURE;
}

ph_u8 dev_leave (void)
{
    return g_uqm.crew_enlisted == 0xFFFF || GET_GAME_STATE (PORTAL_COUNTER)
            || (g_uqm.activity & START_ENCOUNTER);
}

ph_u8 dev_comm (void)
{
    if (GET_GAME_STATE (FOUND_PLUTO_SPATHI) == 1)
        return SPATHI_CONVERSATION;
    if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == 0)
        return TALKING_PET_CONVERSATION;
    if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) & ((1 << 4) | (1 << 5)))
        return ILWRATH_CONVERSATION;
    return CHMMR_CONVERSATION;
}

/* --- DeltaSupportCrew -------------------------------------------------- */

ph_u8 roster_delta (ph_u8 i, ph_s8 delta)
{
    ph_u8 crew = ESC_CREW (i), race = ESC_RACE (i);

    /* DoModifyRoster: up needs a crewman on the flagship, down room in
     * its crew pods */
    if (delta > 0 ? !g_uqm.crew_enlisted
            : g_uqm.crew_enlisted >= sis_crew_cap ())
        return 0;
    crew = (ph_u8) (crew + delta);
    if (crew == 0)
        return 0;                   /* (the last stays) */
    if (crew > fleet_crew[race][0] && delta > 0)
        return 0;                   /* (the template's crew_level)     */
    esc_set_crew (i, crew);
    g_uqm.crew_enlisted = (ph_u16) (g_uqm.crew_enlisted - delta);
    return 1;
}
