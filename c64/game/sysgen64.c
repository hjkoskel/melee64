/*
 *  sysgen64.c - generating a solar system (sysgen64.h): UQM's
 *  planets/orbits.c, calc.c, surface.c, generate/gendefault.c and the
 *  walk of planets/solarsys.c, statement for statement where the
 *  random numbers are drawn (the solar system oracle, tools/sysoracle,
 *  holds them to UQM's on every star).
 *
 *  Strict C89.
 */

#include <string.h>

#define FLEET64_CREW                /* fleet_crew: sys_crew_level */
#include "sysgen64.h"

sys_state g_sys;

/* --- libs/math/random.c --------------------------------------------- */

#define RAND_M 2147483647uL

ph_u32
TFB_SeedRandom (ph_u32 new_seed)
{
    ph_u32 old_seed = g_uqm.seed;

    if (!new_seed)
        new_seed = 1;
    else if (new_seed > RAND_M)
        new_seed -= RAND_M;
    g_uqm.seed = new_seed;
    return old_seed;
}

/* --- solarsys.c ----------------------------------------------------- */

#ifdef __CC65__
/* (cc65's sys_desc: 14 bytes) */
typedef char sys_desc_14[1 / !(sizeof (sys_desc) - 14)];
#endif

ph_u8
planetIndex (const sys_desc *world)
{
    const sys_desc *planet = worldIsPlanet (world)
            ? world : (const sys_desc *) world->prev;
#ifdef __CC65__
    static ph_u8 d;

    /* (planet - g_sys.planet without cc65's division: the bytes 14 k,
     * k < MAX_PLANETS; 7 k * 37 >> 8 is k for k < 86) */
    d = (ph_u8) ((ph_u8) ((const ph_u8 *) planet
            - (const ph_u8 *) g_sys.planet) >> 1);
    return (ph_u8) (((ph_u16) d + ((ph_u16) d << 2) + ((ph_u16) d << 5))
            >> 8);
#else
    return (ph_u8) (planet - g_sys.planet);
#endif
}

ph_u8
matchWorld (const sys_desc *world, ph_u8 planetI, ph_u8 moonI)
{
    if (planetIndex (world) != planetI)
        return 0;
    if (moonI == MATCH_PLANET)
        return worldIsPlanet (world);
    return worldIsMoon (world) && moonIndex (world) == moonI;
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
void
sys_load (ph_u16 k)
{
    const star64 *star = STAR_REC (k);
    ph_u32 old_seed;
    ph_u8 i;

    memset (&g_sys, 0, sizeof g_sys);
    g_sys.star = star;
    g_sys.star_k = k;
    g_sys.comm = SYS_NO_COMM;
    g_sys.enc_race = -1;

    /* seedRandomForSolarSys */
    old_seed = TFB_SeedRandom (MAKE_DWORD (star->x, star->y));
    g_sys.sun.rand_seed = TFB_Random ();
    g_sys.sun.data_index = STAR_TYPE (star->type);
    g_sys.gen = getGenerateFunctions (star->index);
    g_sys.gen->planets ();
    for (i = 0; i < MAX_PLANETS; ++i)
        g_sys.planet[i].prev = &g_sys.sun;
    TFB_SeedRandom (old_seed);
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

void
sys_moons (sys_desc *planet)
{
    ph_u32 old_seed;
    ph_u8 i;

    old_seed = TFB_SeedRandom (planet->rand_seed);
    g_sys.gen->name (planet);
    g_sys.gen->moons (planet);
    for (i = 0; i < MAX_MOONS; ++i)
        g_sys.moon[i].prev = planet;
    TFB_SeedRandom (old_seed);
}

#ifndef SS_FLIGHT                   /* the orbit (ORBIT) */
void (*sys_side_hook) (sys_desc *world);
void (*sys_node_hook) (ph_u8 i);

/* the world in orbit (pSolarSysState->pOrbitalDesc) */
static sys_desc *orb_world;

void
sys_load_planet (void)
{
    g_sys.orbit = 1;
    if (sys_side_hook)
        sys_side_hook (orb_world);
}

/* sys_enter_orbit but the generator */
void
sys_orbit_again (sys_desc *world)
{
    orb_world = world;
    memset (&g_sys.info, 0, sizeof g_sys.info);
    memcpy (g_sys.info.ScanRetrieveMask, g_sys.retrieved,
            sizeof g_sys.retrieved);
    npc_reinit ();                  /* (empty here in UQM: asserted) */
    g_sys.enc_group = 0;
    g_sys.enc_race = -1;
    g_sys.orbit = 0;
    g_sys.comm = SYS_NO_COMM;
    g_sys.resume = 0;
    g_sys.shown = g_sys.shown_index = 0;
}

void
sys_enter_orbit (sys_desc *world)
{
    sys_orbit_again (world);
    g_sys.gen->orbital (world);
}

void
sys_comm_over (sys_desc *world)
{
    orb_world = world;
    g_sys.comm = SYS_NO_COMM;
    g_sys.gen->after (world);
}

#endif

/* (the IP groups', game/grp64.c, in the flight too) */
ph_u8
sys_crew_level (ph_u8 race)
{
    return fleet_crew[race][0];
}

/* build.c: the SpeciesID (the Yehat rebels' is the Yehat's) */
#define species(r) ((r) == YEHAT_REBEL_SHIP ? YEHAT_SHIP : (r))

/* NameCaptain: a name no ship of the species in the queue has */
static ph_u8
name_captain (ph_u8 race)
{
    ph_u8 name, i, sp = species (race);

    do
    {
        name = (ph_u8) (((ph_u16) TFB_Random () & (16 - 1)) + 5);
        for (i = 0; i < g_sys.npc_n; ++i)   /* PickCaptainName */
            if (species (g_sys.npc_race[i]) == sp
                    && g_sys.npc_name[i] == name)
                break;
    } while (i < g_sys.npc_n);
    return name;
}

void
CloneShipFragment (ph_u8 race, ph_u16 crew_level)
{
    ph_u8 name = race == SAMATRA_SHIP ? 0 : name_captain (race);

    if (g_sys.npc_n < SYS_NPC_MAX)
    {
        g_sys.npc_race[g_sys.npc_n] = race;
        g_sys.npc_infinite[g_sys.npc_n] = crew_level == INFINITE_FLEET;
        g_sys.npc_crew[g_sys.npc_n] = (ph_u8) (crew_level
                == INFINITE_FLEET ? 0 : crew_level ? crew_level
                : sys_crew_level (race));
        g_sys.npc_name[g_sys.npc_n] = name;
        ++g_sys.npc_n;
    }
}

#ifndef SS_FLIGHT                   /* the orbit (ORBIT) */
void
sys_comm_end (void)
{
    if (!(g_uqm.activity & (CHECK_ABORT | CHECK_LOAD)))
    {
        g_uqm.activity &= ~START_INTERPLANETARY;
        npc_reinit ();
        sys_groups_load ();
    }
}

void
sys_after_none (sys_desc *world)
{
    (void) world;
}

#endif

/* --- orbits.c ------------------------------------------------------- */

void
FillOrbits (ph_u8 NumPlanets, sys_desc *pBaseDesc, ph_u8 TypesDefined)
{
    static const ph_u16 rock_dist[3] =
            { DWARF_ROCK_DIST, GIANT_ROCK_DIST, SUPERGIANT_ROCK_DIST };
    static const ph_u16 gasg_dist[3] =
            { DWARF_GASG_DIST, GIANT_GASG_DIST, SUPERGIANT_GASG_DIST };
    ph_u8 StarColor, PlanetCount, MaxPlanet, GeneratingMoons, StarSize;
    sys_desc *pPD, *pLocPD;
    ph_u8 i, j;

    pPD = pBaseDesc;
    StarSize = g_sys.sun.data_index;
    StarColor = STAR_COLOR (g_sys.star->type);

    if (NumPlanets == 0xFF)
    {
        while ((NumPlanets = (ph_u8) (LOWORD (TFB_Random ())
                % MAX_GENERATED_PLANETS)) == 0)
            ;
        g_sys.sun.NumPlanets = NumPlanets;
    }

    GeneratingMoons = pBaseDesc == g_sys.moon;
    MaxPlanet = GeneratingMoons ? FIRST_LARGE_ROCKY_WORLD
            : NUMBER_OF_PLANET_TYPES;
    PlanetCount = NumPlanets;
    while (NumPlanets--)
    {
        ph_u32 rand_val;
        ph_u16 min_radius;
        ph_i16 delta_r;
        ph_u8 angle;

        do
        {
            rand_val = TFB_Random ();
            if (TypesDefined)
                rand_val = 0;
            else
                pPD->data_index =
                        (ph_u8) (HIBYTE (LOWORD (rand_val)) % MaxPlanet);
        } while (LOBYTE (rand_val) >= PLAN_DIST (StarColor, pPD->data_index));

        min_radius = pPD->data_index < FIRST_GAS_GIANT
                ? rock_dist[StarSize] : gasg_dist[StarSize];
RelocatePlanet:
        rand_val = TFB_Random ();
        if (GeneratingMoons)
        {
            pPD->radius = (ph_i16) (MIN_MOON_RADIUS
                    + (LOWORD (rand_val) % MAX_MOONS) * MOON_DELTA);
            for (pLocPD = pPD; pLocPD != pBaseDesc; )
            {
                --pLocPD;
                if (pPD->radius == pLocPD->radius)
                    goto RelocatePlanet;
            }
            pPD->NumPlanets = 0;
        }
        else
        {
            pPD->radius = (ph_i16) ((LOWORD (rand_val)
                    % (MAX_PLANET_RADIUS - min_radius)) + min_radius);
            for (pLocPD = pPD; pLocPD != pBaseDesc; )
            {
                --pLocPD;
                delta_r = UNSCALE_RADIUS (pLocPD->radius) / 5
                        - UNSCALE_RADIUS (pPD->radius) / 5;
                if (delta_r < 0)
                    delta_r = -delta_r;
                if (delta_r <= 1)
                    goto RelocatePlanet;
            }
        }

        rand_val = TFB_Random ();
        angle = NORMALIZE_ANGLE (LOWORD (rand_val));
        pPD->x = COSINE (angle, pPD->radius);
        pPD->y = SINE (angle, pPD->radius);
        pPD->rand_seed = MAKE_DWORD (pPD->x, pPD->y);

        ++pPD;
    }

    /* the planets in order of their orbits */
    for (i = 0; i < PlanetCount; ++i)
    {
        for (j = (ph_u8) (PlanetCount - 1); j > i; --j)
        {
            if (pBaseDesc[i].radius > pBaseDesc[j].radius)
            {
                sys_desc temp;

                temp = pBaseDesc[i];
                pBaseDesc[i] = pBaseDesc[j];
                pBaseDesc[j] = temp;
            }
        }
    }
}

/* --- calc.c --------------------------------------------------------- */

/* the star's intensity by colour (BLUE_BODY .. YELLOW_BODY): calc.c's
 * BLUE_SUN_INTENSITY .. */
static const ph_u8 sun_intensity[6] = { 4, 3, 1, 0, 5, 2 };
static const ph_u8 sun_energy[3] =
        { DWARF_ENERGY, GIANT_ENERGY, SUPERGIANT_ENERGY };
#define YELLOW_SUN_INTENSITY 2

static void
CalcSysInfo (sys_info *si)
{
    si->StarSize = g_sys.sun.data_index;
    si->StarIntensity = sun_intensity[STAR_COLOR (g_sys.star->type)];
    si->StarEnergy = (ph_u16) ((si->StarIntensity + 1)
            * sun_energy[STAR_TYPE (g_sys.star->type)]);
}

static ph_u16
GeneratePlanetComposition (sys_info *si, ph_i16 SurfaceTemp, ph_i16 radius)
{
    ph_u8 range;
    ph_u16 atmo;

    if (PLANSIZE (si->plan->type) == GAS_GIANT)
    {
        si->Weather = 7 << 5;
        return GAS_GIANT_ATMOSPHERE;
    }
    si->Weather = 0;
    atmo = 0;
    if ((range = HINIBBLE (si->plan->atmo_density)) <= HEAVY)
    {
        if (SurfaceTemp < COLD_THRESHOLD)
            --range;
        else if (SurfaceTemp > HOT_THRESHOLD)
            ++range;
        if (range <= HEAVY + 1)
        {
            switch (range)
            {
                case LIGHT:
                    atmo = THIN_ATMOSPHERE;
                    si->Weather = 1 << 5;
                    break;
                case MEDIUM:
                    atmo = NORMAL_ATMOSPHERE;
                    si->Weather = 2 << 5;
                    break;
                case HEAVY:
                    atmo = THICK_ATMOSPHERE;
                    si->Weather = 4 << 5;
                    break;
                default:
                    atmo = SUPER_THICK_ATMOSPHERE;
                    si->Weather = 6 << 5;
                    break;
            }
            radius /= EARTH_RADIUS;
            if (radius < 2)
                si->Weather += 1 << 5;
            else if (radius > 10)
                si->Weather -= 1 << 5;
            atmo = CalcFromBase (atmo, (atmo >> 1) + 1);
        }
    }
    return atmo;
}

/* the analysis at entering the orbit (si is g_sys.info) is a little
 * warmer than the outer view's (calc.c says so too) */
static ph_i16
CalcTemp (sys_info *si, ph_i16 radius)
{
#define GENERIC_ALBEDO 33
#define ADJUST_FOR_KELVIN 273
#define PLANET_TEMP_CONSTANT 277uL
#define COLD_BONUS 20
#define HOT_BONUS 200
    ph_u32 alb;
    ph_i16 centigrade, bonus;

    alb = 100 - GENERIC_ALBEDO;
    alb = square_root (square_root (alb * 100 * 10000))
            * PLANET_TEMP_CONSTANT * si->StarEnergy
            / ((YELLOW_SUN_INTENSITY + 1) * DWARF_ENERGY);
    centigrade = (ph_i16) (alb / square_root ((ph_u32) radius * 10000uL
            / EARTH_RADIUS)) - ADJUST_FOR_KELVIN;

    bonus = 0;
    if (si == &g_sys.info && HINIBBLE (si->plan->atmo_density) <= HEAVY)
    {
        if (centigrade >= HOT_THRESHOLD)
            bonus = HOT_BONUS;
        else if (centigrade >= COLD_THRESHOLD)
            bonus = COLD_BONUS;
        bonus <<= HINIBBLE (si->plan->atmo_density);
        bonus = (ph_i16) CalcFromBase (bonus, (bonus >> 1) + 1);
    }
    return (ph_i16) (centigrade + bonus);
}

static ph_u16
CalcRotation (sys_info *si)
{
    if (PLANSIZE (si->plan->type) == GAS_GIANT)
        return CalcFromBase (80, 80);
    else if ((ph_u8) TFB_Random () % 10 == 0)
        return CalcFromBase ((ph_u16) 50 * 240, (ph_u16) 200 * 240);
    else
        return CalcFromBase (150, 150);
}

static ph_i16
CalcTilt (void)
{
#define NUM_TOSSES 10
#define TILT_RANGE 180
    ph_i16 tilt;
    ph_u8 i;

    tilt = -(TILT_RANGE / 2);
    i = NUM_TOSSES;
    do  /* a bell curve */
    {
        tilt += (ph_u16) TFB_Random () % ((TILT_RANGE / NUM_TOSSES) + 1);
    } while (--i);
    return tilt;
}

/* leaves the random numbers as it found them */
ph_u32
DoPlanetaryAnalysis (sys_info *si, sys_desc *world)
{
#define SMALL_RADIUS 25
#define LARGE_RADIUS 75
#define MIN_GAS_RADIUS 300
#define MAX_GAS_RADIUS 1500
#define MAX_TECTONICS 255
    ph_u32 old_seed;
    ph_i16 radius;

    if (world->data_index == HIERARCHY_STARBASE)
        return 0;

    old_seed = TFB_SeedRandom (world->rand_seed);
    CalcSysInfo (si);

    si->plan = plan_get (&si->plan_copy, world->data_index & ~PLANET_SHIELDED);
    radius = worldIsPlanet (world) ? world->radius : world->prev->radius;
    si->PlanetToSunDist = (ph_u16) radius;
    si->SurfaceTemperature = CalcTemp (si, radius);
    switch (LONIBBLE (si->plan->atmo_density))
    {
        case GAS_DENSITY:
            si->PlanetDensity = 20;
            break;
        case LIGHT_DENSITY:
            si->PlanetDensity = 33;
            break;
        case LOW_DENSITY:
            si->PlanetDensity = 60;
            break;
        case NORMAL_DENSITY:
            si->PlanetDensity = 100;
            break;
        case HIGH_DENSITY:
            si->PlanetDensity = 150;
            break;
        case SUPER_DENSITY:
            si->PlanetDensity = 200;
            break;
    }
    si->PlanetDensity += (si->PlanetDensity / 20)
            - ((ph_u16) TFB_Random () % (si->PlanetDensity / 10));
    switch (PLANSIZE (si->plan->type))
    {
        case SMALL_ROCKY_WORLD:
            si->PlanetRadius = CalcFromBase (SMALL_RADIUS,
                    (SMALL_RADIUS >> 1) + 1);
            break;
        case LARGE_ROCKY_WORLD:
            si->PlanetRadius = CalcFromBase (LARGE_RADIUS,
                    (LARGE_RADIUS >> 1) + 1);
            break;
        case GAS_GIANT:
            si->PlanetRadius = CalcFromBase (MIN_GAS_RADIUS,
                    MAX_GAS_RADIUS - MIN_GAS_RADIUS);
            break;
    }
    si->RotationPeriod = CalcRotation (si);
    si->SurfaceGravity = CalcGravity (si->PlanetDensity, si->PlanetRadius);
    si->AxialTilt = CalcTilt ();
    if ((si->Tectonics = CalcFromBase (si->plan->tectonics, 3 << 5))
            > MAX_TECTONICS)
        si->Tectonics = MAX_TECTONICS;
    si->AtmoDensity = GeneratePlanetComposition (si, si->SurfaceTemperature,
            radius);
    si->Tectonics >>= 5;
    si->Weather >>= 5;

    return TFB_SeedRandom (old_seed);
}

#ifndef SS_FLIGHT                   /* the orbit (ORBIT) */
/* --- surface.c ------------------------------------------------------ */

#define MEDIUM_DEPOSIT_THRESHOLD 150
#define LARGE_DEPOSIT_THRESHOLD 225
#define MIN_LIFE_CHANCE 10
#define DEPOSIT_QUANTITY(md) LONIBBLE (md)
#define DEPOSIT_QUALITY(md) HINIBBLE (md)

void
GenerateRandomLocation (void)
{
    ph_u16 rand_val;

    rand_val = (ph_u16) TFB_Random ();
    g_sys.info.CurPt_x = (ph_u8) ((LOBYTE (rand_val) % (MAP_WIDTH - (8 << 1)))
            + 8);
    g_sys.info.CurPt_y = (ph_u8) ((HIBYTE (rand_val) % (MAP_HEIGHT - (8 << 1)))
            + 8);
}

static ph_u8
CalcMineralDeposits (ph_u8 which_deposit)
{
    sys_info *si = &g_sys.info;
    const ph_u8 *eptr;
    ph_u8 j, num_deposits, num_possible;
    ph_u16 fine, gross;

    eptr = si->plan->elem[0];
    num_deposits = 0;
    j = NUM_USEFUL_ELEMENTS;
    do
    {
        num_possible = (ph_u8) ((ph_u8) TFB_Random ()
                % (DEPOSIT_QUANTITY (eptr[1]) + 1));
        while (num_possible--)
        {
            fine = ((ph_u16) TFB_Random () % 100)
                    + (DEPOSIT_QUALITY (eptr[1]) + si->StarSize) * 50;
            if (fine < MEDIUM_DEPOSIT_THRESHOLD)
                gross = 0;
            else if (fine < LARGE_DEPOSIT_THRESHOLD)
                gross = 1;
            else
                gross = 2;
            GenerateRandomLocation ();
            si->CurDensity = MAKE_WORD (gross, fine / 10 + 1);
            si->CurType = eptr[0];
            if (sys_node_hook)
                sys_node_hook (num_deposits);
            if (num_deposits >= which_deposit || ++num_deposits == 32)
                return num_deposits;
        }
        eptr += 2;
    } while (--j);
    return num_deposits;
}

ph_u32
GenerateMineralDeposits (ph_u8 *which)
{
    ph_u32 old_rand;

    old_rand = TFB_SeedRandom (g_sys.info.ScanSeed[MINERAL_SCAN]);
    *which = CalcMineralDeposits (*which);
    return TFB_SeedRandom (old_rand);
}

static ph_u8
CalcLifeForms (ph_u8 which_life)
{
    sys_info *si = &g_sys.info;
    ph_u8 num_life_forms = 0;
    ph_i16 life_var;
    ph_i16 t;
    ph_u16 a;

    if (PLANSIZE (si->plan->type) == GAS_GIANT)
    {
        si->LifeChance = -1;
        return 0;
    }

    t = si->SurfaceTemperature;
    if (t < -151)
        life_var = -300;
    else if (t < -51)
        life_var = -100;
    else if (t < 0)
        life_var = 100;
    else if (t < 50)
        life_var = 300;
    else if (t < 150)
        life_var = 50;
    else if (t < 250)
        life_var = -100;
    else if (t < 500)
        life_var = -400;
    else
        life_var = -800;

    a = si->AtmoDensity;
    if (a == 0)
        life_var -= 1000;
    else if (a < 15)
        life_var += 100;
    else if (a < 30)
        life_var += 200;
    else if (a < 100)
        life_var += 300;
    else if (a < 1000)
        life_var += 150;
    else if (a < 2500)
        ;
    else
        life_var -= 100;

    life_var += 200 + 80 + 80;      /* gravity, tectonics, weather: NOTYET */

    si->LifeChance = life_var;
    life_var = (ph_i16) ((ph_u16) TFB_Random () & 1023);
    if (life_var < si->LifeChance
            || (si->LifeChance < MIN_LIFE_CHANCE
            && life_var < MIN_LIFE_CHANCE))
    {
        ph_u8 num_types;

        num_types = (ph_u8) (((ph_u8) TFB_Random () % MAX_LIFE_VARIATION) + 1);
        do
        {
            ph_u8 index, num_creatures;
            ph_u16 rand_val;

            rand_val = (ph_u16) TFB_Random ();
            index = LOBYTE (rand_val) % NUM_CREATURE_TYPES;
            num_creatures = (ph_u8) ((HIBYTE (rand_val) % 10) + 1);
            do
            {
                GenerateRandomLocation ();
                si->CurType = index;
                if (sys_node_hook)
                    sys_node_hook (num_life_forms);
                if (num_life_forms >= which_life
                        || ++num_life_forms == 32)
                {
                    num_types = 1;
                    break;
                }
            } while (--num_creatures);
        } while (--num_types);
    }
    return num_life_forms;
}

ph_u32
GenerateLifeForms (ph_u8 *which)
{
    ph_u32 old_rand;

    old_rand = TFB_SeedRandom (g_sys.info.ScanSeed[BIOLOGICAL_SCAN]);
    *which = CalcLifeForms (*which);
    return TFB_SeedRandom (old_rand);
}

ph_u32
GenerateRandomNodes (ph_u8 scan, ph_u8 numNodes, ph_u8 type, ph_u8 *which)
{
    ph_u32 old_rand;
    ph_u8 i;

    old_rand = TFB_SeedRandom (g_sys.info.ScanSeed[scan]);
    for (i = 0; i < numNodes; ++i)
    {
        GenerateRandomLocation ();
        g_sys.info.CurType = type;
        g_sys.info.CurDensity = 0;
        if (sys_node_hook)
            sys_node_hook (i);
        if (i >= *which)
            break;
    }
    *which = i;
    return TFB_SeedRandom (old_rand);
}

#endif

/* --- generate/gendefault.c ------------------------------------------ */

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
/* the moons by planet size */
static void
GeneratePlanets (void)
{
    sys_desc *planet;
    ph_u8 i, byte_val, num_moons;

    for (i = g_sys.sun.NumPlanets, planet = g_sys.planet; i; --i, ++planet)
    {
        byte_val = LOBYTE (TFB_Random ());
        num_moons = 0;
        switch (PLANSIZE (PLAN_TYPE (planet->data_index
                & ~PLANET_SHIELDED)))
        {
            case LARGE_ROCKY_WORLD:
                if (byte_val < 0x00FF * 25 / 100)
                {
                    if (byte_val < 0x00FF * 5 / 100)
                        ++num_moons;
                    ++num_moons;
                }
                break;
            case GAS_GIANT:
                if (byte_val < 0x00FF * 90 / 100)
                {
                    if (byte_val < 0x00FF * 75 / 100)
                    {
                        if (byte_val < 0x00FF * 50 / 100)
                        {
                            if (byte_val < 0x00FF * 25 / 100)
                                ++num_moons;
                            ++num_moons;
                        }
                        ++num_moons;
                    }
                    ++num_moons;
                }
                break;
        }
        planet->NumPlanets = num_moons;
    }
}

void
GenerateDefault_generatePlanets (void)
{
    FillOrbits (0xFF, g_sys.planet, 0);
    GeneratePlanets ();
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

void
GenerateDefault_generateMoons (sys_desc *planet)
{
    FillOrbits (planet->NumPlanets, g_sys.moon, 0);
}

/* the name is GAME_STRING (PLANET_NUMBER_BASE + 16 + planet) */
void
GenerateDefault_generateName (sys_desc *world)
{
    SET_GAME_STATE (BATTLE_PLANET, world->data_index);
}

#ifndef SS_FLIGHT                   /* the orbit (ORBIT) */
void
GenerateDefault_generateOrbital (sys_desc *world)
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
    /* (sic: UQM seeds the energy scan with the minerals' seed) */
    si->ScanSeed[ENERGY_SCAN] = rand_val;
    LoadPlanet ();
}

ph_u8
GenerateDefault_generateMinerals (sys_desc *world, ph_u8 which)
{
    (void) world;
    GenerateMineralDeposits (&which);
    return which;
}

ph_u8
GenerateDefault_generateEnergy (sys_desc *world, ph_u8 which)
{
    (void) world;
    (void) which;
    return 0;
}

ph_u8
GenerateDefault_generateLife (sys_desc *world, ph_u8 which)
{
    (void) world;
    GenerateLifeForms (&which);
    return which;
}

/* an energy node at a random place */
ph_u8
GenerateDefault_generateArtifact (ph_u8 which)
{
    GenerateRandomNodes (ENERGY_SCAN, 1, 0, &which);
    return which;
}

/* the city ruins of a destroyed civilization */
ph_u8
GenerateDefault_generateRuins (ph_u8 which)
{
    GenerateRandomNodes (ENERGY_SCAN, NUM_RACE_RUINS, 0, &which);
    return which;
}

#endif

#ifdef SS_FLIGHT
#define O(f) 0                      /* (the orbit's: ORBIT) */
#else
#define O(f) f
#endif

const sys_funcs generateDefaultFunctions =
{
    GenerateDefault_generatePlanets,
    GenerateDefault_generateMoons,
    GenerateDefault_generateName,
    O (GenerateDefault_generateOrbital),
    O (GenerateDefault_generateMinerals),
    O (GenerateDefault_generateEnergy),
    O (GenerateDefault_generateLife),
    O (sys_after_none),
};
