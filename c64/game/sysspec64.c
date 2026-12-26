/*
 *  sysspec64.c - the special systems' generators (sysgen64.h): UQM's
 *  planets/generate/gen*.c and gendef.c's choice of them.  What the
 *  generators do with the IP groups (initNpcs, ...) comes with them in
 *  step 5 of phase 3; here are the worlds, their orbits and nodes, and
 *  the conversations at them.
 *
 *  UQM's code goes on after a conversation (InitCommunication); here
 *  the conversation is asked for with g_sys.resume saying where to go
 *  on, and spec_after () goes on there (sysgen64.h).
 *
 *  Strict C89.
 */

#include <string.h>

/* The C64's SOLARSYS and ORBIT load the generators by group into a slot
 * (the overlays ssfl1..6, the flight's parts with SS_FLIGHT, and
 * ssgen1..6, tools/mkssovl.sh): compiled with SS_GROUP=n, this
 * file is group n's generators alone (the shared helpers are the main
 * program's); with SS_OVL_MAIN, the main program's part (the helpers,
 * getGenerateFunctions loading the group).  Otherwise (the host, the
 * checks) all of it. */
#define GRP_SOL   1
#define GRP_COL   1
#define GRP_SHOF  1
#define GRP_SLY   1
#define GRP_PET   2
#define GRP_AND   2
#define GRP_SPA   3
#define GRP_VUX   3
#define GRP_SYR   3
#define GRP_ILW   3
#define GRP_UTW   4
#define GRP_ORZ   4
#define GRP_MYC   4
#define GRP_SUP   4
#define GRP_YEH   4
#define GRP_THR   5
#define GRP_BURV  5
#define GRP_RAIN  5
#define GRP_CHMMR 5
#define GRP_DRU   5
#define GRP_PKU   5
#define GRP_SAM   6
#define GRP_ZOQ   6
#define GRP_VAULT 6
#define GRP_TRAP  6
#define GRP_WRECK 6
#define SPEC_GROUPS 6

#if defined (SS_GROUP)
#define IN(grp) ((grp) == SS_GROUP)
#define SHARED 0                    /* the helpers: the main program's  */
#elif defined (SS_OVL_MAIN)
#define IN(grp) 0
#define SHARED 1
#else
#define IN(grp) 1
#define SHARED 1
#endif

/* SS_FLIGHT (SOLARSYS): the flight's parts alone (the planets, the
 * moons, the names); the orbit's (ORB: orbital, the nodes, after a
 * conversation) are the ORBIT program's.  O (f): an orbit hook, null in
 * the flight */
#ifdef SS_FLIGHT
#define ORB 0
#define O(f) 0
#else
#define ORB 1
#define O(f) f
#endif

#include "sysgen64.h"

/* the shared helpers (in the main program: the overlays call them) */
#define reorbit sp_reorbit
#define place sp_place
#define moon_at sp_moon_at
#define home_comm sp_home_comm
#define comm_survivors sp_comm_survivors
#define first_planet sp_first_planet
#define ruins0_energy sp_ruins0_energy
#define no_life sp_no_life
void reorbit (sys_desc *p, ph_i16 radius);
void place (sys_desc *p, ph_u8 angle);
void moon_at (ph_u8 type, ph_i16 radius);
void home_comm (ph_u8 race, ph_u8 conv, ph_u8 flags);
ph_u8 comm_survivors (void);
void first_planet (ph_u8 type, ph_i16 radius, ph_u8 angle);
ph_u8 ruins0_energy (sys_desc *world, ph_u8 which);
ph_u8 no_life (sys_desc *world, ph_u8 which);

#define IDX (g_sys.star->index)

/* where spec_after () goes on */
enum
{
    R_NONE,                     /* nothing: UQM returns at once        */
    R_END,                      /* the homeworlds' end (sys_comm_end)  */
    R_CHMMR,
    R_MYCON,
    R_ORZ,
    R_PET_B,
    R_PET_C,
    R_SAMATRA,
    R_THRADD,
    R_UTWIG_BOMB,
    R_VUX,
    R_ZOQ_DISTRESS
};

#define isNodeRetrieved(scan, n) \
        ((ph_u8) (g_sys.info.ScanRetrieveMask[scan] >> (n)) & 1)

/* RepairSISBorder: the screen's (the program redraws it) */
#define RepairSISBorder() ((void) 0)

#if SHARED

/* a planet moved to another orbit, at its angle */
void
reorbit (sys_desc *p, ph_i16 radius)
{
    ph_u8 angle;

    p->radius = radius;
    angle = ARCTAN (p->x, p->y);
    p->x = COSINE (angle, radius);
    p->y = SINE (angle, radius);
}

/* a world placed at an angle */
void
place (sys_desc *p, ph_u8 angle)
{
    p->x = COSINE (angle, p->radius);
    p->y = SINE (angle, p->radius);
}

/* a moon at a random angle */
void
moon_at (ph_u8 type, ph_i16 radius)
{
    sys_desc *m = &g_sys.moon[0];
    ph_u32 rand_val;

    m->data_index = type;
    m->radius = radius;
    rand_val = TFB_Random ();
    place (m, NORMALIZE_ANGLE (LOWORD (rand_val)));
}

#if ORB
/* the race's ships come out to talk */
void
home_comm (ph_u8 race, ph_u8 conv, ph_u8 flags)
{
    NotifyOthers (race, IPNL_ALL_CLEAR);
    sys_groups_save ();
    sys_groups_reinit ();
    CloneShipFragment (race, INFINITE_FLEET);
    g_uqm.activity |= START_INTERPLANETARY;
    SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, flags);
    InitCommunication (conv);
    g_sys.resume = R_END;
}
#endif

#if ORB
/* the ships of the conversation (not the homeworlds') at its end:
 * whether some survived; 0xFF: aborted */
ph_u8
comm_survivors (void)
{
    ph_u8 survivors;

    if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
        return 0xFF;
    survivors = npc_ships () != 0;
    g_uqm.activity &= ~START_INTERPLANETARY;
    npc_reinit ();
    sys_groups_load ();
    return survivors;
}
#endif

void
first_planet (ph_u8 type, ph_i16 radius, ph_u8 angle)
{
    sys_desc *p = &g_sys.planet[0];

    memmove (&g_sys.planet[1], p, sizeof *p * g_sys.sun.NumPlanets);
    ++g_sys.sun.NumPlanets;
    p->data_index = type;
    p->radius = radius;
    p->NumPlanets = 0;
    place (p, angle);
    p->rand_seed = MAKE_DWORD (p->x, p->y);
}

#if ORB
/* the race's old cities: a homeworld's ruins */
ph_u8
ruins0_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    return 0;
}
#endif

#if ORB
ph_u8
no_life (sys_desc *world, ph_u8 which)
{
    (void) world;
    (void) which;
    return 0;
}
#endif

#endif /* SHARED */


/* --- genand.c ------------------------------------------------------- */
#if IN (GRP_AND)

static void
and_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[1].data_index = TELLURIC_WORLD;
    reorbit (&g_sys.planet[1], EARTH_RADIUS * 204L / 100);
}

#if ORB
static void
and_orbital (sys_desc *world)
{
    if (matchWorld (world, 1, MATCH_PLANET))
    {
        ph_u8 i, visits = 0;

        for (i = 16; i < 32; ++i)
            if (isNodeRetrieved (ENERGY_SCAN, i))
                ++visits;
        if (visits < DISC_VISITS (DISC_ANDROSYNTH_RUINS))
            sys_disc (DISC_ANDROSYNTH_RUINS, visits);
    }
    GenerateDefault_generateOrbital (world);
    if (matchWorld (world, 1, MATCH_PLANET))
    {
        g_sys.info.AtmoDensity = EARTH_ATMOSPHERE * 144 / 100;
        g_sys.info.SurfaceTemperature = 28;
        g_sys.info.Weather = 1;
        g_sys.info.Tectonics = 1;
    }
}
#endif

#if ORB
static ph_u8
and_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 1, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    return 0;
}
#endif
#endif

/* --- genburv.c ------------------------------------------------------ */
#if IN (GRP_BURV)

static void
burv_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = REDUX_WORLD;
    g_sys.planet[0].NumPlanets = 1;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 39L / 100);
}

static void
burv_moons (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    if (matchWorld (planet, 0, MATCH_PLANET))
        moon_at (SELENIC_WORLD, MIN_MOON_RADIUS + (MAX_MOONS - 1) * MOON_DELTA);
}

#if ORB
static void
burv_orbital (sys_desc *world)
{
    sys_info *si = &g_sys.info;
    ph_u32 rand_val;
    ph_u8 i;

    rand_val = DoPlanetaryAnalysis (si, world);
    si->ScanSeed[BIOLOGICAL_SCAN] = rand_val;
    i = SYS_COUNT;
    rand_val = GenerateLifeForms (&i);
    si->ScanSeed[MINERAL_SCAN] = rand_val;
    i = SYS_COUNT;
    GenerateMineralDeposits (&i);
    si->ScanSeed[ENERGY_SCAN] = rand_val;

    if (matchWorld (world, 0, MATCH_PLANET))
    {
        sys_disc (DISC_BURV_RUINS, 0);
        si->Weather = 0;
        si->Tectonics = 0;
    }
    else if (matchWorld (world, 0, 0)
            && !GET_GAME_STATE (BURVIXESE_BROADCASTERS))
        sys_disc (DISC_BURV_BCS, 0);
    LoadPlanet ();
}
#endif

#if ORB
static ph_u8
burv_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    if (matchWorld (world, 0, 0))
    {
        if (GET_GAME_STATE (BURVIXESE_BROADCASTERS))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    return 0;
}
#endif
#endif

/* --- genchmmr.c ----------------------------------------------------- */
#if IN (GRP_CHMMR)

static void
chmmr_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[1].data_index = SAPPHIRE_WORLD;
    if (!GET_GAME_STATE (CHMMR_UNLEASHED))
        g_sys.planet[1].data_index |= PLANET_SHIELDED;
    g_sys.planet[1].NumPlanets = 1;
}

static void
chmmr_moons (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    if (matchWorld (planet, 1, MATCH_PLANET))
        moon_at (HIERARCHY_STARBASE, MIN_MOON_RADIUS);
}

#if ORB
static void
chmmr_orbital (sys_desc *world)
{
    if (matchWorld (world, 1, MATCH_PLANET))
    {
        if (GET_GAME_STATE (CHMMR_UNLEASHED))
        {
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
            InitCommunication (CHMMR_CONVERSATION);
            g_sys.resume = R_CHMMR;
            return;
        }
        else if (GET_GAME_STATE (SUN_DEVICE_ON_SHIP)
                && !GET_GAME_STATE (ILWRATH_DECEIVED)
                && ActivateStarShip (ILWRATH_SHIP, SPHERE_TRACKING))
        {
            sys_groups_save ();
            sys_groups_reinit ();
            CloneShipFragment (ILWRATH_SHIP, INFINITE_FLEET);
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 6);
            g_uqm.activity |= START_INTERPLANETARY;
            InitCommunication (ILWRATH_CONVERSATION);
            g_sys.resume = R_END;
            return;
        }
    }
    else if (matchWorld (world, 1, 0))
    {
        /* the starbase: its report at once, no orbit */
        sys_disc (DISC_CHMMR_BASE, 0);
        DoDiscoveryReport ();
        sys_disc (0, 0);
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- gencol.c ------------------------------------------------------- */
#if IN (GRP_COL)

static void
col_planets (void)
{
    sys_desc *p = &g_sys.planet[0];

    FillOrbits (0xFF, p, 0);
    reorbit (p, EARTH_RADIUS * 115L / 100);
    p->data_index = WATER_WORLD | PLANET_SHIELDED;
}

#if ORB
static void
col_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        DoPlanetaryAnalysis (&g_sys.info, world);
        g_sys.info.AtmoDensity = EARTH_ATMOSPHERE * 98 / 100;
        g_sys.info.Weather = 0;
        g_sys.info.Tectonics = 0;
        g_sys.info.SurfaceTemperature = 28;
        LoadPlanet ();
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- gendru.c ------------------------------------------------------ */
#if IN (GRP_DRU)

static void
dru_planets (void)
{
    GenerateDefault_generatePlanets ();
    first_planet (DUST_WORLD, EARTH_RADIUS * 50L / 100, HALF_CIRCLE - OCTANT);
}

#if ORB
static void
dru_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (DRUUGE_SHIP, SPHERE_TRACKING))
        {
            home_comm (DRUUGE_SHIP, DRUUGE_CONVERSATION, 1 << 7);
            return;
        }
        sys_disc (DISC_DRUUGE_RUINS, GET_GAME_STATE (ROSY_SPHERE) ? 1 : 0);
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- genilw.c ------------------------------------------------------- */
#if IN (GRP_ILW)

static void
ilw_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = PRIMORDIAL_WORLD;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 204L / 100);
}

#if ORB
static void
ilw_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (ILWRATH_SHIP, SPHERE_TRACKING))
        {
            home_comm (ILWRATH_SHIP, ILWRATH_CONVERSATION, 1 << 7);
            return;
        }
        sys_disc (DISC_RUINS, 0);
    }
    GenerateDefault_generateOrbital (world);
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        g_sys.info.Weather = 2;
        g_sys.info.Tectonics = 3;
    }
}
#endif
#endif

/* --- genmyc.c ------------------------------------------------------- */
#if IN (GRP_MYC)

static void
myc_planets (void)
{
    sys_desc *p = &g_sys.planet[0];

    GenerateDefault_generatePlanets ();
    p->data_index = SHATTERED_WORLD;
    p->radius = EARTH_RADIUS * 80L / 100;
    if (p->NumPlanets > 2)
        p->NumPlanets = 2;
    reorbit (p, p->radius);
}

#if ORB
/* after the Mycon (or none): the device, the egg cases */
static void
myc_rest (sys_desc *world)
{
    switch (IDX)
    {
        case SUN_DEVICE_DEFINED:
            if (!GET_GAME_STATE (SUN_DEVICE))
                sys_disc (DISC_SUN_DEVICE, 0);
            break;
        case EGG_CASE0_DEFINED:
        case EGG_CASE1_DEFINED:
        case EGG_CASE2_DEFINED:
            if (GET_GAME_STATE (KNOW_ABOUT_SHATTERED) == 0)
                SET_GAME_STATE (KNOW_ABOUT_SHATTERED, 1);
            if (!isNodeRetrieved (ENERGY_SCAN, 0))
                sys_disc (DISC_EGG_CASE, 0);
            break;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static void
myc_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if ((IDX == MYCON_DEFINED || IDX == SUN_DEVICE_DEFINED)
                && ActivateStarShip (MYCON_SHIP, SPHERE_TRACKING)
                && (IDX == MYCON_DEFINED
                || !GET_GAME_STATE (SUN_DEVICE_UNGUARDED)))
        {
            NotifyOthers (MYCON_SHIP, IPNL_ALL_CLEAR);
            sys_groups_save ();
            sys_groups_reinit ();
            if (IDX == MYCON_DEFINED
                    || !GET_GAME_STATE (MYCON_FELL_FOR_AMBUSH))
                CloneShipFragment (MYCON_SHIP, INFINITE_FLEET);
            else
            {
                ph_u8 i;
                for (i = 0; i < 5; ++i)
                    CloneShipFragment (MYCON_SHIP, 0);
            }
            g_uqm.activity |= START_INTERPLANETARY;
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA,
                    IDX == MYCON_DEFINED ? 1 << 7 : 1 << 6);
            InitCommunication (MYCON_CONVERSATION);
            g_sys.resume = R_MYCON;
            return;
        }
        myc_rest (world);
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
myc_energy (sys_desc *world, ph_u8 which)
{
    if (IDX == SUN_DEVICE_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        if (GET_GAME_STATE (SUN_DEVICE))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    if ((IDX == EGG_CASE0_DEFINED || IDX == EGG_CASE1_DEFINED
            || IDX == EGG_CASE2_DEFINED)
            && matchWorld (world, 0, MATCH_PLANET))
    {
        if (!g_sys.info.disc)
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    return 0;
}
#endif
#endif

/* --- genorz.c ------------------------------------------------------- */
#if IN (GRP_ORZ)

static void
orz_planets (void)
{
    GenerateDefault_generatePlanets ();
    if (IDX == ORZ_DEFINED)
    {
        g_sys.planet[0].data_index = WATER_WORLD;
        g_sys.planet[0].NumPlanets = 0;
        reorbit (&g_sys.planet[0], EARTH_RADIUS * 156L / 100);
    }
}

#if ORB
static void
orz_rest (sys_desc *world)
{
    SET_GAME_STATE (TAALO_UNPROTECTED, 1);
    if (IDX == TAALO_PROTECTOR_DEFINED)
        sys_disc (DISC_TAALO_DEVICE, 0);
    else
        sys_disc (DISC_RUINS, 0);
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static void
orz_orbital (sys_desc *world)
{
    if ((IDX == ORZ_DEFINED && matchWorld (world, 0, MATCH_PLANET))
            || (IDX == TAALO_PROTECTOR_DEFINED && matchWorld (world, 1, 2)
            && !GET_GAME_STATE (TAALO_PROTECTOR)))
    {
        if ((IDX == ORZ_DEFINED || !GET_GAME_STATE (TAALO_UNPROTECTED))
                && ActivateStarShip (ORZ_SHIP, SPHERE_TRACKING))
        {
            NotifyOthers (ORZ_SHIP, IPNL_ALL_CLEAR);
            sys_groups_save ();
            sys_groups_reinit ();
            if (IDX == ORZ_DEFINED)
            {
                CloneShipFragment (ORZ_SHIP, INFINITE_FLEET);
                SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
            }
            else
            {
                ph_u8 i;
                for (i = 0; i < 14; ++i)
                    CloneShipFragment (ORZ_SHIP, 0);
                SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 6);
            }
            g_uqm.activity |= START_INTERPLANETARY;
            InitCommunication (ORZ_CONVERSATION);
            g_sys.resume = R_ORZ;
            return;
        }
        orz_rest (world);
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
orz_energy (sys_desc *world, ph_u8 which)
{
    if (IDX == TAALO_PROTECTOR_DEFINED && matchWorld (world, 1, 2))
    {
        if (GET_GAME_STATE (TAALO_PROTECTOR))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    if (IDX == ORZ_DEFINED && matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    return 0;
}
#endif
#endif

/* --- genpet.c ------------------------------------------------------- */
#if IN (GRP_PET)

static void
pet_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = TELLURIC_WORLD;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 204L / 100);
}

#if ORB
/* FuelOnBoard changed as DeltaSISGauges does it */
static void
fuel_delta (ph_i16 d)
{
#define FUEL_RESERVE (100 * FUEL_TANK_SCALE / 10)
    ph_u32 cap;
    ph_u8 k;

    if (!d)
        return;
    if (d < 0 && g_uqm.fuel <= (ph_u32) (ph_u16) -d)
        g_uqm.fuel = 0;
    else
    {
        cap = FUEL_RESERVE;
        for (k = 0; k < NUM_MODULE_SLOTS; ++k)
            if (g_uqm.module_slots[k] == FUEL_TANK)
                cap += 50 * FUEL_TANK_SCALE;
            else if (g_uqm.module_slots[k] == HIGHEFF_FUELSYS)
                cap += 100 * FUEL_TANK_SCALE;
        if (d < 0)
            g_uqm.fuel -= (ph_u16) -d;
        else
            g_uqm.fuel += (ph_u16) d;
        if (g_uqm.fuel > cap)
            g_uqm.fuel = cap;
    }
}
#endif

#if ORB
/* the hypnotized captain wakes up next to the Ur-Quan
 * (not in the oracle: it has no encounters) */
static void
ZapToUrquanEncounter (void)
{
#define LOST_DAYS 15
#define ZAP_X 5288
#define ZAP_Y 4892
    enc64 *e;
    const fleet64 *f = &g_uqm.fleet[URQUAN_SHIP];
    ph_i16 dx, dy;

    /* AllocEncounter, or the first one: it goes first */
    if (g_uqm.n_enc < MAX_ENCOUNTERS)
    {
        memmove (&g_uqm.enc[1], &g_uqm.enc[0],
                sizeof (enc64) * g_uqm.n_enc);
        ++g_uqm.n_enc;
    }
    e = &g_uqm.enc[0];
    memset (e, 0, sizeof *e);
    e->origin_x = f->loc_x;
    e->origin_y = f->loc_y;
    e->radius = f->actual_strength;
    e->type = URQUAN_SHIP;
    e->index = 1 | ONE_SHOT_ENCOUNTER;
    e->crew[0] = sys_crew_level (URQUAN_SHIP);
    e->star_x = ZAP_X;
    e->star_y = ZAP_Y;
    e->log_x = UNIVERSE_TO_LOGX (ZAP_X);
    e->log_y = UNIVERSE_TO_LOGY (ZAP_Y);
    g_uqm.log_x = e->log_x;
    g_uqm.log_y = e->log_y;

    MoveGameClockDays (LOST_DAYS);
    g_uqm.activity = IN_HYPERSPACE | START_ENCOUNTER;

    dx = (ph_i16) (g_sys.star->x - ZAP_X);
    dy = (ph_i16) (g_sys.star->y - ZAP_Y);
    dx = (ph_i16) (square_root ((ph_u32) ((ph_i32) dx * dx
            + (ph_i32) dy * dy)) + (FUEL_TANK_SCALE >> 1));
    fuel_delta ((ph_i16) -dx);
    if (g_uqm.fuel < 5 * FUEL_TANK_SCALE)
    {
        dx = (ph_i16) ((5 + ((ph_u16) TFB_Random () % 5)) * FUEL_TANK_SCALE
                - (ph_i16) g_uqm.fuel);
        fuel_delta (dx);
    }
}
#endif

#if ORB
/* after the Umgah (or none) */
static void
pet_b (void)
{
    ph_u8 survivors;

    if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
        return;
    survivors = npc_ships () != 0;
    g_uqm.activity &= ~START_INTERPLANETARY;
    if (GET_GAME_STATE (PLAYER_HYPNOTIZED))
        ZapToUrquanEncounter ();
    else if ((GET_GAME_STATE (UMGAH_ZOMBIE_BLOBBIES) && !survivors)
            || !ActivateStarShip (UMGAH_SHIP, SPHERE_TRACKING))
    {
        InitCommunication (TALKING_PET_CONVERSATION);
        g_sys.resume = R_PET_C;
        return;
    }
    npc_reinit ();
    sys_groups_load ();
}
#endif

#if ORB
static void
pet_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET)
            && (GET_GAME_STATE (UMGAH_ZOMBIE_BLOBBIES)
            || !GET_GAME_STATE (TALKING_PET)
            || ActivateStarShip (UMGAH_SHIP, SPHERE_TRACKING)))
    {
        NotifyOthers (UMGAH_SHIP, IPNL_ALL_CLEAR);
        sys_groups_save ();
        sys_groups_reinit ();
        if (ActivateStarShip (UMGAH_SHIP, SPHERE_TRACKING))
        {
            g_uqm.activity |= START_INTERPLANETARY;
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
            if (!GET_GAME_STATE (UMGAH_ZOMBIE_BLOBBIES))
            {
                CloneShipFragment (UMGAH_SHIP, INFINITE_FLEET);
                InitCommunication (UMGAH_CONVERSATION);
            }
            else
            {
                ph_u8 i;
                for (i = 0; i < 10; ++i)
                    CloneShipFragment (UMGAH_SHIP, 0);
                InitCommunication (TALKING_PET_CONVERSATION);
            }
            g_sys.resume = R_PET_B;
            return;
        }
        pet_b ();
        return;
    }
    if (matchWorld (world, 0, MATCH_PLANET))
        sys_disc (DISC_RUINS, 0);
    GenerateDefault_generateOrbital (world);
    if (matchWorld (world, 0, MATCH_PLANET))
        g_sys.info.Weather = 0;
}
#endif
#endif

/* --- genpku.c ------------------------------------------------------- */
#if IN (GRP_PKU)

static void
pku_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = WATER_WORLD;
    g_sys.planet[0].NumPlanets = 1;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 104L / 100);
}

#if ORB
static void
pku_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (PKUNK_SHIP, SPHERE_TRACKING))
        {
            home_comm (PKUNK_SHIP, PKUNK_CONVERSATION, 1 << 7);
            return;
        }
        sys_disc (DISC_PKUNK_RUINS, GET_GAME_STATE (CLEAR_SPINDLE) ? 1 : 0);
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- genrain.c ------------------------------------------------------ */
#if IN (GRP_RAIN)

static void
rain_planets (void)
{
    sys_desc *p = &g_sys.planet[0];
    ph_u8 angle;

    GenerateDefault_generatePlanets ();
    p->data_index = RAINBOW_WORLD;
    p->NumPlanets = 0;
    p->radius = EARTH_RADIUS * 50L / 100;
    angle = ARCTAN (p->x, p->y);
    if (angle <= QUADRANT)
        angle += QUADRANT;
    else if (angle >= FULL_CIRCLE - QUADRANT)
        angle -= QUADRANT;
    place (p, angle);
}

#if ORB
static void
rain_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        ph_u16 rainbow_mask;
        ph_u8 which_rainbow;

        rainbow_mask = MAKE_WORD (GET_GAME_STATE (RAINBOW_WORLD0),
                GET_GAME_STATE (RAINBOW_WORLD1));
        which_rainbow = STAR_RAINBOW (g_sys.star_k);
        rainbow_mask |= 1 << which_rainbow;
        SET_GAME_STATE (RAINBOW_WORLD0, LOBYTE (rainbow_mask));
        SET_GAME_STATE (RAINBOW_WORLD1, HIBYTE (rainbow_mask));
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- gensam.c ------------------------------------------------------- */
#if IN (GRP_SAM)

static void
sam_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[4].NumPlanets = 1;
}

static void
sam_moons (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    if (matchWorld (planet, 4, MATCH_PLANET))
        moon_at (SA_MATRA, MIN_MOON_RADIUS + 2 * MOON_DELTA);
}

#if ORB
static void
sam_orbital (sys_desc *world)
{
    if (matchWorld (world, 4, 0))
    {
        sys_groups_save ();
        sys_groups_reinit ();
        if (!GET_GAME_STATE (URQUAN_MESSED_UP))
            CloneShipFragment (!GET_GAME_STATE (KOHR_AH_FRENZY)
                    ? URQUAN_SHIP : BLACK_URQUAN_SHIP, INFINITE_FLEET);
        else
        {
#define URQUAN_REMNANTS 3
            ph_u8 i;
            for (i = 0; i < URQUAN_REMNANTS; ++i)
            {
                CloneShipFragment (URQUAN_SHIP, 0);
                CloneShipFragment (BLACK_URQUAN_SHIP, 0);
            }
        }
        g_uqm.activity |= START_INTERPLANETARY;
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
        SET_GAME_STATE (URQUAN_PROTECTING_SAMATRA, 1);
        InitCommunication (URQUAN_CONVERSATION);
        g_sys.resume = R_SAMATRA;
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static void
sam_after (void)
{
    ph_u8 survivors = comm_survivors ();

    if (survivors == 0xFF)
        return;
    if (survivors)
        SET_GAME_STATE (URQUAN_PROTECTING_SAMATRA, 0);
    else
    {
        g_sys.enc_group = 0;
        g_sys.enc_race = -1;
        g_uqm.activity = IN_LAST_BATTLE | START_ENCOUNTER;
        if (GET_GAME_STATE (YEHAT_CIVIL_WAR)
                && ActivateStarShip (YEHAT_SHIP, SPHERE_TRACKING)
                && ActivateStarShip (YEHAT_REBEL_SHIP, FEASIBILITY_STUDY))
        {
            InitCommunication (YEHAT_REBEL_CONVERSATION);
            g_sys.resume = R_NONE;
        }
    }
}
#endif
#endif

/* --- genshof.c ------------------------------------------------------ */
#if IN (GRP_SHOF)

static void
shof_planets (void)
{
#define NUM_SHOF_PLANETS 6
    ph_u8 i;

    g_sys.sun.NumPlanets = NUM_SHOF_PLANETS;
    for (i = 0; i < NUM_SHOF_PLANETS; ++i)
    {
        g_sys.planet[i].NumPlanets = 0;
        g_sys.planet[i].data_index = i < (NUM_SHOF_PLANETS >> 1)
                ? SELENIC_WORLD : METAL_WORLD;
    }
    FillOrbits (NUM_SHOF_PLANETS, g_sys.planet, 1);
}
#endif

/* --- gensly.c ------------------------------------------------------- */
#if IN (GRP_SLY)

static void
sly_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[3].data_index = RED_GAS_GIANT;
    g_sys.planet[3].NumPlanets = 1;
}

#if ORB
static void
sly_orbital (sys_desc *world)
{
    if (matchWorld (world, 3, MATCH_PLANET))
    {
        InitCommunication (SLYLANDRO_HOME_CONVERSATION);
        g_sys.resume = R_NONE;
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- gensol.c ------------------------------------------------------- */
#if IN (GRP_SOL)

#define SOL_SEED 334241042L

/* type, radius (EARTH_RADIUS / 100), moons */
static const ph_u8 sol_type[9] =
{
    METAL_WORLD, PRIMORDIAL_WORLD, WATER_WORLD | PLANET_SHIELDED,
    DUST_WORLD, RED_GAS_GIANT, ORA_GAS_GIANT, GRN_GAS_GIANT, BLU_GAS_GIANT,
    PELLUCID_WORLD
};
static const ph_i16 sol_radius[9] =
{
    EARTH_RADIUS * 39L / 100, EARTH_RADIUS * 72L / 100, EARTH_RADIUS,
    EARTH_RADIUS * 152L / 100, EARTH_RADIUS * 500L / 100,
    EARTH_RADIUS * 750L / 100, EARTH_RADIUS * 1000L / 100,
    EARTH_RADIUS * 1250L / 100, EARTH_RADIUS * 1550L / 100
};
static const ph_u8 sol_moons[9] = { 0, 0, 2, 0, 4, 1, 0, 1, 0 };

static void
sol_planets (void)
{
    ph_u8 planetI;

    TFB_SeedRandom (SOL_SEED);
    g_sys.sun.NumPlanets = 9;
    for (planetI = 0; planetI < 9; ++planetI)
    {
        sys_desc *p = &g_sys.planet[planetI];
        ph_u32 rand_val;
        ph_u8 angle;

        p->rand_seed = rand_val = TFB_Random ();
        angle = NORMALIZE_ANGLE (HIBYTE (LOWORD (rand_val)));
        p->data_index = sol_type[planetI];
        p->radius = sol_radius[planetI];
        p->NumPlanets = sol_moons[planetI];
        if (planetI == 1)
            angle = NORMALIZE_ANGLE (FULL_CIRCLE - angle);
        else if (planetI == 8)
            angle = FULL_CIRCLE - OCTANT;
        place (p, angle);
    }
}

static void
sol_moons_ (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    switch (planetIndex (planet))
    {
        case 2:     /* Earth: the starbase, Luna */
            g_sys.moon[0].data_index = HIERARCHY_STARBASE;
            g_sys.moon[0].radius = MIN_MOON_RADIUS;
            place (&g_sys.moon[0], HALF_CIRCLE + QUADRANT);
            g_sys.moon[1].data_index = SELENIC_WORLD;
            g_sys.moon[1].radius = MIN_MOON_RADIUS
                    + (MAX_MOONS - 1) * MOON_DELTA;
            place (&g_sys.moon[1], NORMALIZE_ANGLE (LOWORD (TFB_Random ())));
            break;
        case 4:     /* Jupiter */
            g_sys.moon[0].data_index = RADIOACTIVE_WORLD;
            g_sys.moon[1].data_index = HALIDE_WORLD;
            g_sys.moon[2].data_index = CYANIC_WORLD;
            g_sys.moon[3].data_index = PELLUCID_WORLD;
            break;
        case 5:     /* Saturn */
            g_sys.moon[0].data_index = ALKALI_WORLD;
            break;
        case 7:     /* Neptune */
            g_sys.moon[0].data_index = VINYLOGOUS_WORLD;
            break;
    }
}

/* the name is GAME_STRING (PLANET_NUMBER_BASE + planet) */
static void
sol_name (sys_desc *world)
{
    SET_GAME_STATE (BATTLE_PLANET,
            g_sys.planet[planetIndex (world)].data_index);
}

#if ORB
/* the real planets: atmosphere, density, radius, tilt, weather,
 * tectonics, rotation, temperature, the distance (EARTH_RADIUS / 100;
 * 0: the orbit's) */
typedef struct sol_world
{
    ph_u16 atmo, density, radius;
    ph_i16 tilt;
    ph_u8 weather, tectonics;
    ph_u16 rotation;
    ph_i16 temp;
    ph_u16 dist;
} sol_world;

static const sol_world sol_planet[9] =
{
    { 0, 98, 38, 3, 0, 2, 59 * 240, 165, 0 },
    { 90 * EARTH_ATMOSPHERE, 95, 95, 177, 7, 1, 243 * 240, 457, 0 },
    { EARTH_ATMOSPHERE, 100, 100, 23, 1, 1, 240, 22, 0 },
    { 1, 72, 53, 24, 1, 1, 246, -53, 0 },
    { GAS_GIANT_ATMOSPHERE, 24, 1120, 3, 7, 0, 98, -143,
            EARTH_RADIUS * 520L / 100 },
    { GAS_GIANT_ATMOSPHERE, 13, 945, 27, 7, 0, 102, -197,
            EARTH_RADIUS * 952L / 100 },
    { GAS_GIANT_ATMOSPHERE, 21, 411, 98, 7, 0, 172, -217,
            EARTH_RADIUS * 1916L / 100 },
    { GAS_GIANT_ATMOSPHERE, 28, 396, 30, 7, 0, 182, -229,
            EARTH_RADIUS * 2999L / 100 },
    { 0, 33, 18, 119, 0, 0, 1533, -235, EARTH_RADIUS * 3937L / 100 },
};
#endif

#if ORB
/* the moons: density, radius, tectonics, rotation, temperature (the
 * tilt, atmosphere and weather are 0 unless said) */
static const ph_u16 sol_moon_val[][5] =
{
    { 60, 25, 0, 240 * 29, (ph_u16) -18 },      /* Luna      */
    { 69, 25, 3, 390, (ph_u16) -163 },          /* Io        */
    { 54, 25, 1, 840, (ph_u16) -161 },          /* Europa    */
    { 35, 41, 0, 1728, (ph_u16) -164 },         /* Ganymede  */
    { 35, 38, 1, 4008, (ph_u16) -167 },         /* Callisto  */
    { 34, 40, 1, 3816, (ph_u16) -178 },         /* Titan     */
    { 95, 27, 0, 4300, (ph_u16) -216 },         /* Triton    */
};
#endif

#if ORB
static void
sol_moon_set (ph_u8 k)
{
    const ph_u16 *v = sol_moon_val[k];

    g_sys.info.PlanetDensity = v[0];
    g_sys.info.PlanetRadius = v[1];
    g_sys.info.Tectonics = v[2];
    g_sys.info.RotationPeriod = v[3];
    g_sys.info.SurfaceTemperature = (ph_i16) v[4];
}
#endif

#if ORB
static void
sol_orbital (sys_desc *world)
{
    sys_info *si = &g_sys.info;
    ph_u32 rand_val;
    ph_u8 planetNr;

    if (matchWorld (world, 2, 0))
    {
        /* the starbase */
        sys_groups_save ();
        sys_groups_reinit ();
        g_sys.enc_group = 0;
        g_uqm.activity |= START_ENCOUNTER;
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0xFF);
        return;
    }

    rand_val = DoPlanetaryAnalysis (si, world);
    if (rand_val)
    {
        ph_u8 i;

        si->ScanSeed[MINERAL_SCAN] = rand_val;
        i = SYS_COUNT;
        rand_val = GenerateMineralDeposits (&i);
    }

    planetNr = planetIndex (world);
    if (worldIsPlanet (world))
    {
        const sol_world *w = &sol_planet[planetNr];

        if (planetNr == 8 && !GET_GAME_STATE (FOUND_PLUTO_SPATHI))
            sys_disc (DISC_SPAPLUTO, 0);
        si->AtmoDensity = w->atmo;
        si->PlanetDensity = w->density;
        si->PlanetRadius = w->radius;
        si->AxialTilt = w->tilt;
        si->Weather = w->weather;
        si->Tectonics = w->tectonics;
        si->RotationPeriod = w->rotation;
        si->SurfaceTemperature = w->temp;
        if (w->dist)
            si->PlanetToSunDist = w->dist;
    }
    else
    {
        ph_u8 moonNr = moonIndex (world);

        si->AxialTilt = 0;
        si->AtmoDensity = 0;
        si->Weather = 0;
        switch (planetNr)
        {
            case 2:
                si->ScanSeed[BIOLOGICAL_SCAN] = rand_val;
                if (!GET_GAME_STATE (MOONBASE_DESTROYED))
                    sys_disc (DISC_MOONBASE, 0);
                sol_moon_set (0);
                si->AxialTilt = 0;
                break;
            case 4:
                si->PlanetToSunDist = EARTH_RADIUS * 520L / 100;
                if (moonNr < 4)
                    sol_moon_set ((ph_u8) (1 + moonNr));
                break;
            case 5:
                si->PlanetToSunDist = EARTH_RADIUS * 952L / 100;
                si->AtmoDensity = 160;
                si->Weather = 2;
                sol_moon_set (5);
                break;
            case 7:
                si->PlanetToSunDist = EARTH_RADIUS * 2999L / 100;
                si->AtmoDensity = 10;
                si->Weather = 1;
                sol_moon_set (6);
                break;
        }
    }
    si->SurfaceGravity = CalcGravity (si->PlanetDensity, si->PlanetRadius);
    LoadPlanet ();
}
#endif

#if ORB
static ph_u8
sol_energy (sys_desc *world, ph_u8 which)
{
    (void) which;
    if (matchWorld (world, 8, MATCH_PLANET))
    {
        if (GET_GAME_STATE (FOUND_PLUTO_SPATHI))
            return 0;
        g_sys.info.CurPt_x = 20;
        g_sys.info.CurPt_y = MAP_HEIGHT - 8;
        return 1;
    }
    if (matchWorld (world, 2, 1))
    {
        if (GET_GAME_STATE (MOONBASE_DESTROYED))
            return 0;
        g_sys.info.CurPt_x = MAP_WIDTH * 3 / 4;
        g_sys.info.CurPt_y = MAP_HEIGHT * 1 / 4;
        return 1;
    }
    return 0;
}
#endif

#if ORB
static ph_u8
sol_life (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 2, 1))
    {
        GenerateRandomNodes (BIOLOGICAL_SCAN, 10, NUM_CREATURE_TYPES + 1,
                &which);
        return which;
    }
    return 0;
}
#endif
#endif

/* --- genspa.c ------------------------------------------------------- */
#if IN (GRP_SPA)

static void
spa_planets (void)
{
    sys_desc *p = &g_sys.planet[0];

    g_sys.sun.NumPlanets = 1;
    FillOrbits (1, p, 0);
    reorbit (p, EARTH_RADIUS * 1150L / 100);
    p->data_index = WATER_WORLD;
    if (GET_GAME_STATE (SPATHI_SHIELDED_SELVES))
        p->data_index |= PLANET_SHIELDED;
    p->NumPlanets = 1;
}

static void
spa_moons (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    if (matchWorld (planet, 0, MATCH_PLANET))
        moon_at (PELLUCID_WORLD, MIN_MOON_RADIUS + MOON_DELTA);
}

#if ORB
static void
spa_orbital (sys_desc *world)
{
    sys_info *si = &g_sys.info;
    ph_u32 rand_val;
    ph_u8 i;

    if (matchWorld (world, 0, 0))
    {
        if (!GET_GAME_STATE (SPATHI_SHIELDED_SELVES)
                && ActivateStarShip (SPATHI_SHIP, SPHERE_TRACKING))
        {
            home_comm (SPATHI_SHIP, SPATHI_CONVERSATION, 1 << 7);
            return;
        }
        rand_val = DoPlanetaryAnalysis (si, world);
        si->ScanSeed[BIOLOGICAL_SCAN] = rand_val;
        i = SYS_COUNT;
        rand_val = GenerateLifeForms (&i);
        si->ScanSeed[MINERAL_SCAN] = rand_val;
        i = SYS_COUNT;
        GenerateMineralDeposits (&i);
        si->ScanSeed[ENERGY_SCAN] = rand_val;
        si->Weather = 0;
        si->Tectonics = 0;
        si->SurfaceTemperature = 28;
        if (!GET_GAME_STATE (UMGAH_BROADCASTERS))
            sys_disc (DISC_UMGAH_BCS,
                    !GET_GAME_STATE (SPATHI_SHIELDED_SELVES) ? 1 : 0);
        LoadPlanet ();
        return;
    }
    else if (matchWorld (world, 0, MATCH_PLANET))
    {
        rand_val = DoPlanetaryAnalysis (si, world);
        si->ScanSeed[MINERAL_SCAN] = rand_val;
        i = SYS_COUNT;
        rand_val = GenerateMineralDeposits (&i);
        si->ScanSeed[BIOLOGICAL_SCAN] = rand_val;
        si->PlanetRadius = 120;
        si->SurfaceGravity = CalcGravity (si->PlanetDensity, si->PlanetRadius);
        si->Weather = 0;
        si->Tectonics = 0;
        si->SurfaceTemperature = 31;
        LoadPlanet ();
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
spa_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 0, 0))
    {
        if (GET_GAME_STATE (UMGAH_BROADCASTERS))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    return 0;
}
#endif

#if ORB
static ph_u8
spa_life (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
#define NUM_EVIL_ONES 32
        GenerateRandomNodes (BIOLOGICAL_SCAN, NUM_EVIL_ONES,
                NUM_CREATURE_TYPES, &which);
        return which;
    }
    return 0;
}
#endif
#endif

/* --- gensup.c ------------------------------------------------------- */
#if IN (GRP_SUP)

static void
sup_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = WATER_WORLD;
    g_sys.planet[0].NumPlanets = 2;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 152L / 100);
}

#if ORB
static void
sup_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (SUPOX_SHIP, SPHERE_TRACKING))
        {
            home_comm (SUPOX_SHIP, SUPOX_CONVERSATION, 1 << 7);
            return;
        }
        sys_disc (DISC_SUPOX_RUINS,
                GET_GAME_STATE (ULTRON_CONDITION) ? 1 : 0);
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- gensyr.c ------------------------------------------------------- */
#if IN (GRP_SYR)

static void
syr_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = WATER_WORLD | PLANET_SHIELDED;
    g_sys.planet[0].NumPlanets = 1;
}

static void
syr_moons (sys_desc *planet)
{
    GenerateDefault_generateMoons (planet);
    if (matchWorld (planet, 0, MATCH_PLANET))
    {
        g_sys.moon[0].data_index = HIERARCHY_STARBASE;
        g_sys.moon[0].radius = MIN_MOON_RADIUS;
        place (&g_sys.moon[0], QUADRANT);
    }
}

#if ORB
static void
syr_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        GenerateDefault_generateOrbital (world);
        g_sys.info.SurfaceTemperature = 19;
        g_sys.info.Tectonics = 0;
        g_sys.info.Weather = 0;
        g_sys.info.AtmoDensity = EARTH_ATMOSPHERE * 9 / 10;
        return;
    }
    if (matchWorld (world, 0, 0))
    {
        InitCommunication (SYREEN_CONVERSATION);
        g_sys.resume = R_NONE;
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- genthrad.c ----------------------------------------------------- */
#if IN (GRP_THR)

static void
thr_planets (void)
{
    sys_desc *p = &g_sys.planet[0];

    GenerateDefault_generatePlanets ();
    if (IDX == AQUA_HELIX_DEFINED)
    {
        p->data_index = PRIMORDIAL_WORLD;
        reorbit (p, EARTH_RADIUS * 65L / 100);
    }
    else
    {
        p->data_index = WATER_WORLD;
        p->NumPlanets = 0;
        reorbit (p, EARTH_RADIUS * 98L / 100);
    }
}

#if ORB
/* the Thraddash guard the helix */
static ph_u8
thr_guard (void)
{
    return IDX == THRADD_DEFINED
            || (!GET_GAME_STATE (HELIX_UNPROTECTED)
            && (ph_u8) (GET_GAME_STATE (THRADD_MISSION) - 1) >= 3);
}
#endif

#if ORB
static void
thr_rest (sys_desc *world)
{
    if (IDX == AQUA_HELIX_DEFINED && !GET_GAME_STATE (AQUA_HELIX))
        sys_disc (DISC_AQUA, 0);
    else if (IDX == THRADD_DEFINED)
        sys_disc (DISC_RUINS, 0);
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static void
thr_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (THRADDASH_SHIP, SPHERE_TRACKING)
                && thr_guard ())
        {
            NotifyOthers (THRADDASH_SHIP, IPNL_ALL_CLEAR);
            sys_groups_save ();
            sys_groups_reinit ();
            CloneShipFragment (THRADDASH_SHIP, INFINITE_FLEET);
            g_uqm.activity |= START_INTERPLANETARY;
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA,
                    IDX == THRADD_DEFINED ? 1 << 7 : 1 << 6);
            InitCommunication (THRADD_CONVERSATION);
            g_sys.resume = R_THRADD;
            return;
        }
        thr_rest (world);
        return;
    }
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
thr_energy (sys_desc *world, ph_u8 which)
{
    if (IDX == THRADD_DEFINED && matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    if (IDX == AQUA_HELIX_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        if (GET_GAME_STATE (AQUA_HELIX))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    return 0;
}
#endif
#endif

/* --- gentrap.c ------------------------------------------------------ */
#if IN (GRP_TRAP)

static void
trap_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = TELLURIC_WORLD;
    g_sys.planet[0].NumPlanets = 1;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 203L / 100);
}

#if ORB
static void
trap_orbital (sys_desc *world)
{
    GenerateDefault_generateOrbital (world);
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        g_sys.info.AtmoDensity = EARTH_ATMOSPHERE * 2;
        g_sys.info.SurfaceTemperature = 35;
        g_sys.info.Weather = 3;
        g_sys.info.Tectonics = 1;
    }
}
#endif
#endif

/* --- genutw.c ------------------------------------------------------- */
#if IN (GRP_UTW)

static void
utw_planets (void)
{
    GenerateDefault_generatePlanets ();
    if (IDX == UTWIG_DEFINED)
    {
        g_sys.planet[0].data_index = WATER_WORLD;
        g_sys.planet[0].NumPlanets = 1;
        reorbit (&g_sys.planet[0], EARTH_RADIUS * 174L / 100);
    }
}

#if ORB
static void
utw_end (sys_desc *world)
{
    GenerateDefault_generateOrbital (world);
    if (IDX == UTWIG_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        g_sys.info.Weather = 1;
        g_sys.info.Tectonics = 1;
    }
}
#endif

#if ORB
static void
utw_rest (sys_desc *world)
{
    if (IDX == BOMB_DEFINED)
        sys_disc (DISC_BOMB, 0);
    else
        sys_disc (DISC_RUINS, 0);
    utw_end (world);
}
#endif

#if ORB
static void
utw_orbital (sys_desc *world)
{
    if ((IDX == UTWIG_DEFINED && matchWorld (world, 0, MATCH_PLANET))
            || (IDX == BOMB_DEFINED && matchWorld (world, 5, 1)
            && !GET_GAME_STATE (UTWIG_BOMB)))
    {
        if ((IDX == UTWIG_DEFINED || !GET_GAME_STATE (UTWIG_HAVE_ULTRON))
                && ActivateStarShip (UTWIG_SHIP, SPHERE_TRACKING))
        {
            home_comm (UTWIG_SHIP, UTWIG_CONVERSATION,
                    IDX == UTWIG_DEFINED ? 1 << 7 : 1 << 6);
            return;
        }
        if (IDX == BOMB_DEFINED && !GET_GAME_STATE (BOMB_UNPROTECTED)
                && ActivateStarShip (DRUUGE_SHIP, SPHERE_TRACKING))
        {
            ph_u8 i;

            sys_groups_save ();
            sys_groups_reinit ();
            for (i = 0; i < 5; ++i)
                CloneShipFragment (DRUUGE_SHIP, 0);
            g_uqm.activity |= START_INTERPLANETARY;
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 6);
            InitCommunication (DRUUGE_CONVERSATION);
            g_sys.resume = R_UTWIG_BOMB;
            return;
        }
        utw_rest (world);
        return;
    }
    utw_end (world);
}
#endif

#if ORB
static ph_u8
utw_energy (sys_desc *world, ph_u8 which)
{
    if (IDX == UTWIG_DEFINED && matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    if (IDX == BOMB_DEFINED && matchWorld (world, 5, 1))
    {
        if (GET_GAME_STATE (UTWIG_BOMB))
            return 0;
        return GenerateDefault_generateArtifact (which);
    }
    return 0;
}
#endif
#endif

/* --- genvault.c ----------------------------------------------------- */
#if IN (GRP_VAULT)

#if ORB
static void
vault_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, 0))
        sys_disc (DISC_VAULT, GET_GAME_STATE (SHIP_VAULT_UNLOCKED) ? 2
                : GET_GAME_STATE (SYREEN_SHUTTLE_ON_SHIP) ? 1 : 0);
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
vault_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 0, 0))
        return GenerateDefault_generateArtifact (which);
    return 0;
}
#endif
#endif

/* --- genvux.c ------------------------------------------------------- */
#if IN (GRP_VUX)

static void
vux_planets (void)
{
    GenerateDefault_generatePlanets ();
    if (IDX == MAIDENS_DEFINED)
    {
        GenerateDefault_generatePlanets ();
        g_sys.planet[0].data_index = REDUX_WORLD;
        reorbit (&g_sys.planet[0], EARTH_RADIUS * 212L / 100);
    }
    else if (IDX == VUX_DEFINED)
    {
        sys_desc *p = &g_sys.planet[0];

        p->data_index = REDUX_WORLD;
        p->NumPlanets = 1;
        p->radius = EARTH_RADIUS * 42L / 100;
        place (p, HALF_CIRCLE + OCTANT);
        p->rand_seed = MAKE_DWORD (p->x, p->y);
    }
    else    /* the beast */
        first_planet (WATER_WORLD, EARTH_RADIUS * 110L / 100,
                HALF_CIRCLE - OCTANT);
}

#if ORB
static void
vux_rest (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (IDX == MAIDENS_DEFINED)
        {
            if (!GET_GAME_STATE (SHOFIXTI_MAIDENS))
                sys_disc (DISC_MAIDENS, 0);
        }
        else if (IDX == VUX_BEAST_DEFINED)
        {
            if (!GET_GAME_STATE (VUX_BEAST))
                sys_disc (DISC_BEAST, 0);
        }
        else
            sys_disc (DISC_RUINS, 0);
    }
    GenerateDefault_generateOrbital (world);
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        g_sys.info.Weather = 2;
        g_sys.info.Tectonics = 0;
    }
}
#endif

#if ORB
static void
vux_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET)
            && (IDX == VUX_DEFINED
            || (IDX == MAIDENS_DEFINED && !GET_GAME_STATE (ZEX_IS_DEAD)))
            && ActivateStarShip (VUX_SHIP, SPHERE_TRACKING))
    {
        NotifyOthers (VUX_SHIP, IPNL_ALL_CLEAR);
        sys_groups_save ();
        sys_groups_reinit ();
        CloneShipFragment (VUX_SHIP, INFINITE_FLEET);
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA,
                IDX == VUX_DEFINED ? 1 << 7 : 1 << 6);
        g_uqm.activity |= START_INTERPLANETARY;
        InitCommunication (VUX_CONVERSATION);
        g_sys.resume = R_VUX;
        return;
    }
    vux_rest (world);
}
#endif

#if ORB
static ph_u8
vux_energy (sys_desc *world, ph_u8 which)
{
    if (IDX == MAIDENS_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        if (GET_GAME_STATE (SHOFIXTI_MAIDENS))
            return 0;
        g_sys.info.CurPt_x = MAP_WIDTH / 3;
        g_sys.info.CurPt_y = MAP_HEIGHT * 5 / 8;
        return 1;
    }
    if (IDX == VUX_DEFINED && matchWorld (world, 0, MATCH_PLANET))
        return GenerateDefault_generateRuins (which);
    return 0;
}
#endif

#if ORB
static ph_u8
vux_life (sys_desc *world, ph_u8 which)
{
    ph_u32 old_rand;
    ph_u8 i;

    if (IDX == MAIDENS_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        old_rand = TFB_SeedRandom (g_sys.info.ScanSeed[BIOLOGICAL_SCAN]);
        for (i = 0; i <= which && i < 12; ++i)
        {
            GenerateRandomLocation ();
            g_sys.info.CurType = i < 4 ? 9 : i < 8 ? 14 : 18;
        }
        TFB_SeedRandom (old_rand);
        return 12;
    }
    if (IDX == VUX_BEAST_DEFINED && matchWorld (world, 0, MATCH_PLANET))
    {
        old_rand = TFB_SeedRandom (g_sys.info.ScanSeed[BIOLOGICAL_SCAN]);
        for (i = 0; i <= which && i < 11; ++i)
        {
            GenerateRandomLocation ();
            g_sys.info.CurType = i == 0 ? NUM_CREATURE_TYPES + 2
                    : i <= 5 ? 3 : 8;
        }
        TFB_SeedRandom (old_rand);
        return 11;
    }
    return GenerateDefault_generateLife (world, which);
}
#endif
#endif

/* --- genwreck.c ----------------------------------------------------- */
#if IN (GRP_WRECK)

#if ORB
static void
wreck_orbital (sys_desc *world)
{
    if (matchWorld (world, 6, MATCH_PLANET))
        sys_disc (DISC_WRECK, GET_GAME_STATE (PORTAL_KEY) ? 1 : 0);
    GenerateDefault_generateOrbital (world);
}
#endif

#if ORB
static ph_u8
wreck_energy (sys_desc *world, ph_u8 which)
{
    if (matchWorld (world, 6, MATCH_PLANET))
        return GenerateDefault_generateArtifact (which);
    return 0;
}
#endif
#endif

/* --- genyeh.c ------------------------------------------------------- */
#if IN (GRP_YEH)

static void
yeh_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = WATER_WORLD;
    g_sys.planet[0].NumPlanets = 1;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 106L / 100);
}

#if ORB
static void
yeh_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (YEHAT_SHIP, SPHERE_TRACKING))
        {
            home_comm (YEHAT_SHIP, YEHAT_CONVERSATION, 1 << 7);
            return;
        }
        sys_disc (DISC_RUINS, 0);
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- genzoq.c ------------------------------------------------------- */
#if IN (GRP_ZOQ)

static void
zoq_planets (void)
{
    GenerateDefault_generatePlanets ();
    g_sys.planet[0].data_index = REDUX_WORLD;
    g_sys.planet[0].NumPlanets = 1;
    reorbit (&g_sys.planet[0], EARTH_RADIUS * 138L / 100);
}

#if ORB
/* the Zoq-Fot-Pik themselves (after the Kohr-Ah, if they were there) */
static void
zoq_main (void)
{
    CloneShipFragment (ZOQFOTPIK_SHIP, INFINITE_FLEET);
    g_uqm.activity |= START_INTERPLANETARY;
    SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
    InitCommunication (ZOQFOTPIK_CONVERSATION);
    g_sys.resume = R_END;
}
#endif

#if ORB
static void
zoq_orbital (sys_desc *world)
{
    if (matchWorld (world, 0, MATCH_PLANET))
    {
        if (ActivateStarShip (ZOQFOTPIK_SHIP, SPHERE_TRACKING))
        {
            sys_groups_save ();
            sys_groups_reinit ();
            if (GET_GAME_STATE (ZOQFOT_DISTRESS))
            {
                CloneShipFragment (BLACK_URQUAN_SHIP, 0);
                g_uqm.activity |= START_INTERPLANETARY;
                SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 1 << 7);
                InitCommunication (BLACKURQ_CONVERSATION);
                g_sys.resume = R_ZOQ_DISTRESS;
                return;
            }
            zoq_main ();
            return;
        }
        sys_disc (DISC_RUINS, 0);
    }
    GenerateDefault_generateOrbital (world);
}
#endif
#endif

/* --- after a conversation ------------------------------------------- */

/* (in a build with generators: each group's own, its cases) */
#if !defined (SS_OVL_MAIN) && ORB

static void
spec_after (sys_desc *world)
{
    ph_u8 survivors;

    (void) world;
    (void) survivors;
    switch (g_sys.resume)
    {
        case R_END:
            sys_comm_end ();
            break;
#if IN (GRP_CHMMR)
        case R_CHMMR:
            if (GET_GAME_STATE (CHMMR_BOMB_STATE) == 2)
                g_uqm.activity |= END_INTERPLANETARY;
            break;
#endif
#if IN (GRP_MYC)
        case R_MYCON:
            if (comm_survivors ())      /* (0xFF: aborted) */
                break;
            SET_GAME_STATE (SUN_DEVICE_UNGUARDED, 1);
            RepairSISBorder ();
            myc_rest (world);
            break;
#endif
#if IN (GRP_ORZ)
        case R_ORZ:
            if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
                break;
            survivors = npc_ships () && (IDX == ORZ_DEFINED
                    || !GET_GAME_STATE (TAALO_UNPROTECTED));
            g_uqm.activity &= ~START_INTERPLANETARY;
            npc_reinit ();
            sys_groups_load ();
            if (survivors)
                break;
            RepairSISBorder ();
            orz_rest (world);
            break;
#endif
#if IN (GRP_PET)
        case R_PET_B:
            pet_b ();
            break;
        case R_PET_C:
            npc_reinit ();
            sys_groups_load ();
            break;
#endif
#if IN (GRP_SAM)
        case R_SAMATRA:
            sam_after ();
            break;
#endif
#if IN (GRP_THR)
        case R_THRADD:
            if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
                break;
            g_uqm.activity &= ~START_INTERPLANETARY;
            npc_reinit ();
            sys_groups_load ();
            if (thr_guard ())
                break;
            RepairSISBorder ();
            thr_rest (world);
            break;
#endif
#if IN (GRP_UTW)
        case R_UTWIG_BOMB:
            if (comm_survivors ())
                break;
            RepairSISBorder ();
            SET_GAME_STATE (BOMB_UNPROTECTED, 1);
            utw_rest (world);
            break;
#endif
#if IN (GRP_VUX)
        case R_VUX:
            if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
                break;
            g_uqm.activity &= ~START_INTERPLANETARY;
            npc_reinit ();
            sys_groups_load ();
            if (IDX == VUX_DEFINED || !GET_GAME_STATE (ZEX_IS_DEAD))
                break;
            RepairSISBorder ();
            vux_rest (world);
            break;
#endif
#if IN (GRP_ZOQ)
        case R_ZOQ_DISTRESS:
            if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
                break;
            if (npc_ships ())
            {
                g_uqm.activity &= ~START_INTERPLANETARY;
                npc_reinit ();
                sys_groups_load ();
                break;
            }
            zoq_main ();
            break;
#endif
    }
}

#endif /* !SS_OVL_MAIN && ORB */

/* --- gendef.c ------------------------------------------------------- */

#define D_PLANETS GenerateDefault_generatePlanets
#define D_MOONS GenerateDefault_generateMoons
#define D_NAME GenerateDefault_generateName
#define D_ORBITAL GenerateDefault_generateOrbital
#define D_MINERALS GenerateDefault_generateMinerals
#define D_ENERGY GenerateDefault_generateEnergy
#define D_LIFE GenerateDefault_generateLife

/* the generators */
#define G_AND 0
#define G_BURV 1
#define G_CHMMR 2
#define G_COL 3
#define G_DRU 4
#define G_ILW 5
#define G_MYC 6
#define G_ORZ 7
#define G_PET 8
#define G_PKU 9
#define G_RAIN 10
#define G_SAM 11
#define G_SHOF 12
#define G_SLY 13
#define G_SOL 14
#define G_SPA 15
#define G_SUP 16
#define G_SYR 17
#define G_THR 18
#define G_TRAP 19
#define G_UTW 20
#define G_VAULT 21
#define G_VUX 22
#define G_WRECK 23
#define G_YEH 24
#define G_ZOQ 25

#if !defined (SS_OVL_MAIN)

#if IN (GRP_AND)
static const sys_funcs f_and =
    { and_planets, D_MOONS, D_NAME,
      O (and_orbital), O (D_MINERALS),
      O (and_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_BURV)
static const sys_funcs f_burv =
    { burv_planets, burv_moons, D_NAME,
      O (burv_orbital), O (D_MINERALS),
      O (burv_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_CHMMR)
static const sys_funcs f_chmmr =
    { chmmr_planets, chmmr_moons, D_NAME,
      O (chmmr_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_COL)
static const sys_funcs f_col =
    { col_planets, D_MOONS, D_NAME,
      O (col_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_DRU)
static const sys_funcs f_dru =
    { dru_planets, D_MOONS, D_NAME,
      O (dru_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_ILW)
static const sys_funcs f_ilw =
    { ilw_planets, D_MOONS, D_NAME,
      O (ilw_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_MYC)
static const sys_funcs f_myc =
    { myc_planets, D_MOONS, D_NAME,
      O (myc_orbital), O (D_MINERALS),
      O (myc_energy), O (no_life),
      O (spec_after) };
#endif
#if IN (GRP_ORZ)
static const sys_funcs f_orz =
    { orz_planets, D_MOONS, D_NAME,
      O (orz_orbital), O (D_MINERALS),
      O (orz_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_PET)
static const sys_funcs f_pet =
    { pet_planets, D_MOONS, D_NAME,
      O (pet_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_PKU)
static const sys_funcs f_pku =
    { pku_planets, D_MOONS, D_NAME,
      O (pku_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_RAIN)
static const sys_funcs f_rain =
    { rain_planets, D_MOONS, D_NAME,
      O (rain_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_SAM)
static const sys_funcs f_sam =
    { sam_planets, sam_moons, D_NAME,
      O (sam_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_SHOF)
static const sys_funcs f_shof =
    { shof_planets, D_MOONS, D_NAME,
      O (D_ORBITAL), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_SLY)
static const sys_funcs f_sly =
    { sly_planets, D_MOONS, D_NAME,
      O (sly_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_SOL)
static const sys_funcs f_sol =
    { sol_planets, sol_moons_, sol_name,
      O (sol_orbital), O (D_MINERALS),
      O (sol_energy), O (sol_life),
      O (spec_after) };
#endif
#if IN (GRP_SPA)
static const sys_funcs f_spa =
    { spa_planets, spa_moons, D_NAME,
      O (spa_orbital), O (D_MINERALS),
      O (spa_energy), O (spa_life),
      O (spec_after) };
#endif
#if IN (GRP_SUP)
static const sys_funcs f_sup =
    { sup_planets, D_MOONS, D_NAME,
      O (sup_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_SYR)
static const sys_funcs f_syr =
    { syr_planets, syr_moons, D_NAME,
      O (syr_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_THR)
static const sys_funcs f_thr =
    { thr_planets, D_MOONS, D_NAME,
      O (thr_orbital), O (D_MINERALS),
      O (thr_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_TRAP)
static const sys_funcs f_trap =
    { trap_planets, D_MOONS, D_NAME,
      O (trap_orbital), O (D_MINERALS),
      O (D_ENERGY), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_UTW)
static const sys_funcs f_utw =
    { utw_planets, D_MOONS, D_NAME,
      O (utw_orbital), O (D_MINERALS),
      O (utw_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_VAULT)
static const sys_funcs f_vault =
    { D_PLANETS, D_MOONS, D_NAME,
      O (vault_orbital), O (D_MINERALS),
      O (vault_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_VUX)
static const sys_funcs f_vux =
    { vux_planets, D_MOONS, D_NAME,
      O (vux_orbital), O (D_MINERALS),
      O (vux_energy), O (vux_life),
      O (spec_after) };
#endif
#if IN (GRP_WRECK)
static const sys_funcs f_wreck =
    { D_PLANETS, D_MOONS, D_NAME,
      O (wreck_orbital), O (D_MINERALS),
      O (wreck_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_YEH)
static const sys_funcs f_yeh =
    { yeh_planets, D_MOONS, D_NAME,
      O (yeh_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif
#if IN (GRP_ZOQ)
static const sys_funcs f_zoq =
    { zoq_planets, D_MOONS, D_NAME,
      O (zoq_orbital), O (D_MINERALS),
      O (ruins0_energy), O (D_LIFE),
      O (spec_after) };
#endif

/* generator g's functions (in an overlay: first in the slot, through
 * ssovl_c64.s's jump) */
#if defined (SS_GROUP)
const sys_funcs *spec_get (ph_u8 g);
const sys_funcs *
#else
static const sys_funcs *
#endif
spec_get (ph_u8 g)
{
    switch (g)
    {
#if IN (GRP_AND)
        case G_AND: return &f_and;
#endif
#if IN (GRP_BURV)
        case G_BURV: return &f_burv;
#endif
#if IN (GRP_CHMMR)
        case G_CHMMR: return &f_chmmr;
#endif
#if IN (GRP_COL)
        case G_COL: return &f_col;
#endif
#if IN (GRP_DRU)
        case G_DRU: return &f_dru;
#endif
#if IN (GRP_ILW)
        case G_ILW: return &f_ilw;
#endif
#if IN (GRP_MYC)
        case G_MYC: return &f_myc;
#endif
#if IN (GRP_ORZ)
        case G_ORZ: return &f_orz;
#endif
#if IN (GRP_PET)
        case G_PET: return &f_pet;
#endif
#if IN (GRP_PKU)
        case G_PKU: return &f_pku;
#endif
#if IN (GRP_RAIN)
        case G_RAIN: return &f_rain;
#endif
#if IN (GRP_SAM)
        case G_SAM: return &f_sam;
#endif
#if IN (GRP_SHOF)
        case G_SHOF: return &f_shof;
#endif
#if IN (GRP_SLY)
        case G_SLY: return &f_sly;
#endif
#if IN (GRP_SOL)
        case G_SOL: return &f_sol;
#endif
#if IN (GRP_SPA)
        case G_SPA: return &f_spa;
#endif
#if IN (GRP_SUP)
        case G_SUP: return &f_sup;
#endif
#if IN (GRP_SYR)
        case G_SYR: return &f_syr;
#endif
#if IN (GRP_THR)
        case G_THR: return &f_thr;
#endif
#if IN (GRP_TRAP)
        case G_TRAP: return &f_trap;
#endif
#if IN (GRP_UTW)
        case G_UTW: return &f_utw;
#endif
#if IN (GRP_VAULT)
        case G_VAULT: return &f_vault;
#endif
#if IN (GRP_VUX)
        case G_VUX: return &f_vux;
#endif
#if IN (GRP_WRECK)
        case G_WRECK: return &f_wreck;
#endif
#if IN (GRP_YEH)
        case G_YEH: return &f_yeh;
#endif
#if IN (GRP_ZOQ)
        case G_ZOQ: return &f_zoq;
#endif
    }
    return &generateDefaultFunctions;
}

#endif /* !SS_OVL_MAIN */

#if !defined (SS_GROUP)

#if defined (SS_OVL_MAIN)
/* each generator's group (the overlay file ssgen<group>, ssfl<group>) */
static const ph_u8 spec_grp[] =
{
    GRP_AND, GRP_BURV, GRP_CHMMR, GRP_COL, GRP_DRU, GRP_ILW, GRP_MYC,
    GRP_ORZ, GRP_PET, GRP_PKU, GRP_RAIN, GRP_SAM, GRP_SHOF, GRP_SLY,
    GRP_SOL, GRP_SPA, GRP_SUP, GRP_SYR, GRP_THR, GRP_TRAP, GRP_UTW,
    GRP_VAULT, GRP_VUX, GRP_WRECK, GRP_YEH, GRP_ZOQ
};

/* the slot and the files: SOLARSYS's flight parts (SS_FLIGHT) in
 * $C800-$CBFF ($C400: the flagship's sprites), ORBIT's whole
 * generators in $C400-$CFFF (tools/mkssovl.sh) */
#ifdef SS_FLIGHT
#define SPEC_SLOT 0xC800
#define SPEC_FILE "ssfl0"
#else
#define SPEC_SLOT 0xC400
#define SPEC_FILE "ssgen0"
#endif

#ifndef __CC65__
#define __fastcall__
#endif
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);

/* the group in the slot (0: none) */
static ph_u8 slot_grp;

/* generator g's functions from its group's overlay, loaded unless it
 * is the one in the slot (the screen blank while it loads; the bitmap's
 * first 768 bytes hold the loader's save: whoever loads a system draws
 * it anew) */
static const sys_funcs *
spec_get (ph_u8 g)
{
    static char name[] = SPEC_FILE;
    ph_u8 grp = spec_grp[g];
    ph_u8 d011;

    if (slot_grp != grp)
    {
        name[sizeof name - 2] = (char) ('0' + grp);
        d011 = *(volatile ph_u8 *) 0xD011;
        *(volatile ph_u8 *) 0xD011 = (ph_u8) (d011 & ~0x10);
        while (disk_load (name, 0) != 0)
            *(volatile ph_u8 *) 0xD020 = 2;
        *(volatile ph_u8 *) 0xD020 = 0;
        *(volatile ph_u8 *) 0xD011 = d011;
        slot_grp = grp;
    }
    return ((const sys_funcs *(*) (ph_u8)) SPEC_SLOT) (g);
}

#ifdef PRG_ORBIT
/* the slot's RAM taken (the turning planet: game/orbsph64.h) */
void
spec_forget (void)
{
    slot_grp = 0;
}
#endif
#endif

/* the generator of each special system (*_DEFINED), 0xFF: the default
 * (the Melnorme and the Zoq-Fot-Pik scout differ in their NPCs only) */
static const ph_u8 spec_of[] =
{
    0xFF,       /* 0 */
    G_SOL, G_SHOF, G_VUX /* MAIDENS */, G_COL, G_SPA, G_ZOQ,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, /* MELNORME */
    G_PET, G_CHMMR, G_SYR, G_BURV, G_SLY, G_DRU, G_UTW /* BOMB */,
    G_THR /* AQUA_HELIX */, G_MYC /* SUN_DEVICE */, G_ORZ /* TAALO */,
    G_VAULT, G_WRECK, G_VUX /* VUX_BEAST */, G_SAM, 0xFF /* ZOQ_SCOUT */,
    G_MYC, G_MYC, G_MYC, G_MYC /* MYCON, EGG_CASE0..2 */,
};

const sys_funcs *
getGenerateFunctions (ph_u8 index)
{
    ph_u8 g;

    switch (index)
    {
        case MYCON_TRAP_DEFINED:    g = G_TRAP; break;
        case ANDROSYNTH_DEFINED:    g = G_AND; break;
        case ORZ_DEFINED:           g = G_ORZ; break;
        case UTWIG_DEFINED:         g = G_UTW; break;
        case THRADD_DEFINED:        g = G_THR; break;
        case VUX_DEFINED:           g = G_VUX; break;
        case YEHAT_DEFINED:         g = G_YEH; break;
        case PKUNK_DEFINED:         g = G_PKU; break;
        case SUPOX_DEFINED:         g = G_SUP; break;
        case RAINBOW_DEFINED:       g = G_RAIN; break;
        case ILWRATH_DEFINED:       g = G_ILW; break;
        default:
            g = index < sizeof spec_of ? spec_of[index] : 0xFF;
    }
    return g == 0xFF ? &generateDefaultFunctions : spec_get (g);
}

#endif /* !SS_GROUP */
