/*
 *  sysuqm.c - the oracle side of the solar system oracle (sysside.h):
 *  UQM's own planets/orbits.c, calc.c, surface.c, plandata.c and the
 *  generators (planets/generate/, gendef.c), linked with the event
 *  oracle's UQM side (tools/evoracle/evuqm.c: the game state, the
 *  fleets, ActivateStarShip), UQM's grpinfo.c and state.c (the IP
 *  groups, their state files), build.c's and solarsys.c's parts copied
 *  below, and stubs for what generating does not need (graphics,
 *  sound).  The walk is the game's: LoadSolarSys, then a planet's inner
 *  system (GenerateMoons), its orbit, its moons' orbits; then (-g) the
 *  system's IP groups (sysside.h).
 *
 *  A conversation (InitCommunication) is recorded, and its ships
 *  (npc_built_ship_q, a real queue here) destroyed in it or not as
 *  sys_mode says.  The discovery strings are tracked as (table, index),
 *  the tables' sizes read from UQM's content (UQM_CONTENT).
 *
 *  Host only; needs ../uqm.
 */

#include "planets/planets.h"
#include "planets/generate.h"
#include "planets/lander.h"
#include "planets/scan.h"
#include "gendef.h"
#include "globdata.h"
#include "encount.h"
#include "build.h"
#include "comm.h"
#include "grpinfo.h"
#include "state.h"
#include "sis.h"
#include "libs/mathlib.h"
#include "element.h"
#include "process.h"
#include "collide.h"
#include "ipdisp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sysside.h"
#include "planets/lifeform.h"
#include "evside.h"

SOLARSYS_STATE *pSolarSysState;
extern STAR_DESC starmap_array[];
extern const PlanetFrame planet_array[];
extern const BYTE element_array[];
extern STAR_DESC *CurStarDescPtr;

unsigned char sys_mode;
unsigned sys_fleet_crew (unsigned r, unsigned k);     /* syscrew.c */
static BYTE comms[8];
static unsigned n_comms;
static int orbit;

/* --- stubs: what generating calls but does not need ------------------ */

/* -p: scan.c's GeneratePlanetSide and generateBioNode, the parts that
 * decide where the nodes are, transcribed (scan.c needs the display
 * list, the graphics and the menus): on UQM's generators, its
 * isNodeRetrieved masks, TFB_Random and lander.c's CreatureData
 * (sys_creature.c, from the Makefile) */
unsigned char sys_side;
extern const LIFEFORM_DESC CreatureData[];
static unsigned side_calls, side_n;
static unsigned char side_rec[NUM_SCAN_TYPES * 32 * 5];
static SOLARSYS_STATE sys;     /* (below: the system) */

static COUNT
side_gen (PLANET_DESC *w, BYTE scan, COUNT which)
{
    switch (scan)
    {
        case MINERAL_SCAN:
            return (*sys.genFuncs->generateMinerals) (&sys, w, which);
        case ENERGY_SCAN:
            return (*sys.genFuncs->generateEnergy) (&sys, w, which);
    }
    return (*sys.genFuncs->generateLife) (&sys, w, which);
}

static void
side_uqm (void)
{
    PLANET_DESC *w = sys.pOrbitalDesc;
    PLANET_INFO *pi = &sys.SysInfo.PlanetInfo;
    SIZE scan;

    ++side_calls;
    side_n = 0;
    if (w->data_index & PLANET_SHIELDED)
        return;
    for (scan = BIOLOGICAL_SCAN; scan >= MINERAL_SCAN; --scan)
    {
        COUNT num_nodes = side_gen (w, (BYTE) scan, (COUNT) ~0);

        while (num_nodes--)
        {
            unsigned char *r;

            if (pi->ScanRetrieveMask[scan] & ((DWORD) 1 << num_nodes))
                continue;
            side_gen (w, (BYTE) scan, num_nodes);
            r = side_rec + side_n++ * 5;
            r[0] = (unsigned char) (scan << 5 | num_nodes);
            r[1] = (unsigned char) pi->CurPt.x;
            r[2] = (unsigned char) pi->CurPt.y;
            r[3] = 0;
            r[4] = 0;
            if (scan == MINERAL_SCAN)
            {
                r[3] = (unsigned char) pi->CurType;
                r[4] = LOBYTE (pi->CurDensity);
            }
            else if (scan == BIOLOGICAL_SCAN)
            {
                COUNT i;

                r[3] = (unsigned char) pi->CurType;
                if (CreatureData[pi->CurType].Attributes & SPEED_MASK)
                {
                    i = (COUNT) TFB_Random ();
                    r[1] = (unsigned char) ((LOBYTE (i)
                            % (MAP_WIDTH - (8 << 1))) + 8);
                    r[2] = (unsigned char) ((HIBYTE (i)
                            % (MAP_HEIGHT - (8 << 1))) + 8);
                }
                (void) TFB_Random ();
            }
        }
    }
}

void LoadPlanet (FRAME SurfDefFrame)
{
    (void) SurfDefFrame;
    orbit = 1;
    if (sys_side)
        side_uqm ();
}
COUNT InitCommunication (CONVERSATION which)
{
    if (n_comms < sizeof comms)
        comms[n_comms] = (BYTE) which;
    ++n_comms;
    if (sys_mode == SYS_KILLED)
        ReinitQueue (&GLOBAL (npc_built_ship_q));
    return 0;
}
void LoadStdLanderFont (PLANET_INFO *info) { (void) info; }
FRAME CaptureDrawable (DRAWABLE d) { (void) d; return 0; }
BOOLEAN DestroyDrawable (DRAWABLE d) { (void) d; return TRUE; }
DRAWABLE ReleaseDrawable (FRAME f) { (void) f; return 0; }

/* the string tables: a STRING is &str_cell[table][index] */
#define STR_MAX 32
static char str_cell[SYS_STR_COUNT][STR_MAX];
static COUNT str_count[SYS_STR_COUNT];
static const char *const str_res[SYS_STR_COUNT] =
{
    "",
    ANDROSYNTH_RUINS_STRTAB, AQUA_STRTAB, BEAST_STRTAB, BOMB_STRTAB,
    BURV_BCS_STRTAB, BURV_RUINS_STRTAB, CHMMR_BASE_STRTAB,
    DRUUGE_RUINS_STRTAB, EGG_CASE_STRTAB, MAIDENS_STRTAB, MOONBASE_STRTAB,
    PKUNK_RUINS_STRTAB, RUINS_STRTAB, SPAPLUTO_STRTAB, SUN_DEVICE_STRTAB,
    SUPOX_RUINS_STRTAB, TAALO_DEVICE_STRTAB, UMGAH_BCS_STRTAB, VAULT_STRTAB,
    WRECK_STRTAB,
};

/* the number of strings of a table: its file's "#(" lines (uqm.rmp) */
static COUNT
str_file_count (const char *res)
{
    char line[512], path[600];
    FILE *f;
    size_t n = strlen (res);
    COUNT count = 0;

    f = fopen (UQM_CONTENT "/uqm.rmp", "r");
    if (!f)
        abort ();
    path[0] = 0;
    while (fgets (line, sizeof line, f))
    {
        if (!strncmp (line, res, n) && line[n] == ' '
                && strstr (line, "STRTAB:"))
        {
            char *e;
            sprintf (path, UQM_CONTENT "/%s", strstr (line, "STRTAB:") + 7);
            e = path + strlen (path);
            while (e > path && (e[-1] == '\n' || e[-1] == '\r'
                    || e[-1] == ' '))
                *--e = 0;
            break;
        }
    }
    fclose (f);
    if (!path[0] || !(f = fopen (path, "r")))
    {
        fprintf (stderr, "sysuqm: no strings for %s\n", res);
        abort ();
    }
    while (fgets (line, sizeof line, f))
        if (line[0] == '#' && line[1] == '(')
            ++count;
    fclose (f);
    if (!count || count > STR_MAX)
        abort ();
    return count;
}

/* nameref.h: LoadStringTable */
STRING_TABLE LoadStringTableInstance (RESOURCE r)
{
    int k;
    for (k = 1; k < SYS_STR_COUNT; ++k)
        if (!strcmp (r, str_res[k]))
        {
            if (!str_count[k])
                str_count[k] = str_file_count (r);
            return (STRING_TABLE) str_cell[k];
        }
    fprintf (stderr, "sysuqm: unknown string table %s\n", r);
    abort ();
}
STRING CaptureStringTable (STRING_TABLE t) { return (STRING) t; }
static int str_table (STRING s) { return ((char *) s - str_cell[0]) / STR_MAX; }
COUNT GetStringTableIndex (STRING s) { return ((char *) s - str_cell[0]) % STR_MAX; }
COUNT GetStringTableCount (STRING s) { return s ? str_count[str_table (s)] : 0; }
STRING SetAbsStringTableIndex (STRING s, COUNT i)
{
    if (!s)                         /* GameStrings: not loaded */
        return s;
    return (STRING) &str_cell[str_table (s)][i % str_count[str_table (s)]];
}
STRING SetRelStringTableIndex (STRING s, SIZE i)
{
    return SetAbsStringTableIndex (s, (COUNT) (GetStringTableIndex (s)
            + str_count[str_table (s)] + i));
}
STRING_TABLE ReleaseStringTable (STRING s) { (void) s; return 0; }
BOOLEAN DestroyStringTable (STRING_TABLE t) { (void) t; return TRUE; }
void SetLanderTakeoff (void) { }
void UnbatchGraphics (void) { }
void BatchGraphics (void) { }
/* memlib.h (state.c's files grow) */
void *HRealloc (void *p, int size) { return realloc (p, size ? size : 1); }

/* --- build.c: Build, NameCaptain, CloneShipFragment ------------------ */

HLINK
Build (QUEUE *pQueue, SPECIES_ID SpeciesID)
{
    HLINK hNewShip;
    SHIP_BASE *ShipPtr;

    hNewShip = AllocLink (pQueue);
    if (!hNewShip)
        return 0;
    ShipPtr = (SHIP_BASE *) LockLink (pQueue, hNewShip);
    memset (ShipPtr, 0, GetLinkSize (pQueue));
    ShipPtr->SpeciesID = SpeciesID;
    UnlockLink (pQueue, hNewShip);
    PutQueue (pQueue, hNewShip);
    return hNewShip;
}

BYTE
NameCaptain (QUEUE *pQueue, SPECIES_ID SpeciesID)
{
    BYTE name_index;
    HLINK hStarShip;

    do
    {
        HLINK hNextShip;

        name_index = PickCaptainName ();
        for (hStarShip = GetHeadLink (pQueue); hStarShip;
                hStarShip = hNextShip)
        {
            SHIP_BASE *ShipPtr;
            BYTE test_name_index = -1;

            ShipPtr = (SHIP_BASE *) LockLink (pQueue, hStarShip);
            hNextShip = _GetSuccLink (ShipPtr);
            if (ShipPtr->SpeciesID == SpeciesID)
                test_name_index = ShipPtr->captains_name_index;
            UnlockLink (pQueue, hStarShip);
            if (name_index == test_name_index)
                break;
        }
    } while (hStarShip);
    return name_index;
}

HSHIPFRAG
CloneShipFragment (COUNT shipIndex, QUEUE *pDstQueue, COUNT crew_level)
{
    HFLEETINFO hFleet;
    HSHIPFRAG hBuiltShip;
    FLEET_INFO *TemplatePtr;
    BYTE captains_name_index;

    hFleet = GetStarShipFromIndex (&GLOBAL (avail_race_q), shipIndex);
    if (!hFleet)
        return 0;
    TemplatePtr = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
    if (shipIndex == SAMATRA_SHIP)
        captains_name_index = 0;
    else
        captains_name_index = NameCaptain (pDstQueue,
                TemplatePtr->SpeciesID);
    hBuiltShip = Build (pDstQueue, TemplatePtr->SpeciesID);
    if (hBuiltShip)
    {
        SHIP_FRAGMENT *ShipFragPtr;

        ShipFragPtr = LockShipFrag (pDstQueue, hBuiltShip);
        ShipFragPtr->captains_name_index = captains_name_index;
        if (crew_level)
            ShipFragPtr->crew_level = crew_level;
        else
            ShipFragPtr->crew_level = TemplatePtr->crew_level;
        ShipFragPtr->max_crew = TemplatePtr->max_crew;
        ShipFragPtr->energy_level = 0;
        ShipFragPtr->max_energy = TemplatePtr->max_energy;
        ShipFragPtr->race_id = (BYTE) shipIndex;
        ShipFragPtr->index = 0;
        UnlockShipFrag (pDstQueue, hBuiltShip);
    }
    UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
    return hBuiltShip;
}
UNICODE *GetStringAddress (STRING s) { (void) s; return (UNICODE *) ""; }
unsigned char *utf8StringCopy (UNICODE *dst, size_t size,
        const UNICODE *src)
{
    (void) size; (void) src;
    return (unsigned char *) dst;
}

void *LoadGraphicInstance (RESOURCE res) { (void) res; return 0; }
Mutex GraphicsLock;
int ScreenWidth = 320, ScreenHeight = 240;
SOUND MenuSounds;
SIZE EncounterRace = -1;
BYTE EncounterGroup;
STRING GameStrings;
STAR_DESC *star_array;
void RepairSISBorder (void) { }
/* sis.c: the fuel part of DeltaSISGauges (GetFuelTankCapacity) */
void DeltaSISGauges (SIZE crew, SIZE fuel_delta, int resunits)
{
    (void) crew; (void) resunits;
    if (fuel_delta == 0)
        return;
    if (fuel_delta < 0 && GLOBAL_SIS (FuelOnBoard) <= (DWORD) -fuel_delta)
        GLOBAL_SIS (FuelOnBoard) = 0;
    else
    {
        DWORD capacity = FUEL_RESERVE;
        COUNT slotI;

        for (slotI = 0; slotI < NUM_MODULE_SLOTS; slotI++)
        {
            BYTE moduleType = GLOBAL_SIS (ModuleSlots[slotI]);
            if (moduleType == FUEL_TANK)
                capacity += FUEL_TANK_CAPACITY;
            else if (moduleType == HIGHEFF_FUELSYS)
                capacity += HEFUEL_TANK_CAPACITY;
        }
        GLOBAL_SIS (FuelOnBoard) += fuel_delta;
        if (GLOBAL_SIS (FuelOnBoard) > capacity)
            GLOBAL_SIS (FuelOnBoard) = capacity;
    }
}
void SleepThreadUntil (TimeCount t) { (void) t; }
bool KillLanderCrewSeq (COUNT n, DWORD period) { (void) n; (void) period; return false; }
void FreeLanderFont (PLANET_INFO *info) { (void) info; }
DWORD FadeScreen (ScreenFadeType t, SIZE interval) { (void) t; (void) interval; return 0; }
void DrawSISMessage (const UNICODE *s) { (void) s; }
void DrawHyperCoords (POINT p) { (void) p; }

/* --- solarsys.c: the outer view's geometry (the IP groups' places) --- */

#define DISPLAY_TO_LOC  (DISPLAY_FACTOR >> 1)

POINT
locationToDisplay (POINT pt, SIZE scaleRadius)
{
    POINT out;

    out.x = (SIS_SCREEN_WIDTH >> 1)
            + (long)pt.x * DISPLAY_TO_LOC / scaleRadius;
    out.y = (SIS_SCREEN_HEIGHT >> 1)
            + (long)pt.y * DISPLAY_TO_LOC / scaleRadius;
    return out;
}

POINT
displayToLocation (POINT pt, SIZE scaleRadius)
{
    POINT out;

    out.x = ((long)pt.x - (SIS_SCREEN_WIDTH >> 1))
            * scaleRadius / DISPLAY_TO_LOC;
    out.y = ((long)pt.y - (SIS_SCREEN_HEIGHT >> 1))
            * scaleRadius / DISPLAY_TO_LOC;
    return out;
}

POINT
planetOuterLocation (COUNT planetI)
{
    SIZE scaleRadius = pSolarSysState->SunDesc[0].radius;
    return displayToLocation (pSolarSysState->PlanetDesc[planetI].image.origin,
            scaleRadius);
}

void
XFormIPLoc (POINT *pIn, POINT *pOut, BOOLEAN ToDisplay)
{
    if (ToDisplay)
        *pOut = locationToDisplay (*pIn, pSolarSysState->SunDesc[0].radius);
    else
        *pOut = displayToLocation (*pIn, pSolarSysState->SunDesc[0].radius);
}

static void
GetOrbitRect (RECT *pRect, COORD dx, COORD dy, SIZE radius,
        int xnumer, int ynumer, int denom)
{
    pRect->corner.x = (SIS_SCREEN_WIDTH >> 1) + (long)-dx * xnumer / denom;
    pRect->corner.y = (SIS_SCREEN_HEIGHT >> 1) + (long)-dy * ynumer / denom;
    pRect->extent.width = (long)radius * (xnumer << 1) / denom;
    pRect->extent.height = pRect->extent.width >> 1;
}

static SIZE
FindRadius (POINT shipLoc, SIZE fromRadius)
{
    RECT scaleRect;
    SIZE nextRadius;
    POINT displayLoc;

    do
    {
        fromRadius >>= 1;
        if (fromRadius > MIN_ZOOM_RADIUS)
            nextRadius = fromRadius >> 1;
        else
            nextRadius = 0;
        GetOrbitRect (&scaleRect, nextRadius, nextRadius, nextRadius,
                DISPLAY_FACTOR, DISPLAY_FACTOR >> 2, fromRadius);
        displayLoc = locationToDisplay (shipLoc, fromRadius);
    } while (pointWithinRect (scaleRect, displayLoc));
    return fromRadius;
}

/* ValidateOrbit's image.origin, the outer view's (sizeNumer
 * DISPLAY_FACTOR, dyNumer DISPLAY_FACTOR / 4) */
static void
ValidateOrbitOrigins (void)
{
    COUNT i;
    PLANET_DESC *planet;
    int denom = pSolarSysState->SunDesc[0].radius;

    for (i = pSolarSysState->SunDesc[0].NumPlanets,
            planet = &pSolarSysState->PlanetDesc[0]; i; --i, ++planet)
    {
        RECT r;

        GetOrbitRect (&r, planet->radius, planet->radius, planet->radius,
                DISPLAY_FACTOR, DISPLAY_FACTOR / 4, denom);
        r.corner.x += (r.extent.width >> 1);
        r.corner.y += (r.extent.height >> 1);
        r.corner.x += (long)planet->location.x * DISPLAY_FACTOR / denom;
        r.corner.y += (long)planet->location.y * (DISPLAY_FACTOR / 2) / denom;
        planet->image.origin = r.corner;
    }
}

/* scan.c */
bool
isNodeRetrieved (PLANET_INFO *planetInfo, BYTE scanType, BYTE nodeNr)
{
    return (planetInfo->ScanRetrieveMask[scanType] & ((DWORD) 1 << nodeNr))
            != 0;
}

COUNT
countNodesRetrieved (PLANET_INFO *planetInfo, BYTE scanType)
{
    COUNT count;
    DWORD mask = planetInfo->ScanRetrieveMask[scanType];
    for (count = 0; mask != 0; mask >>= 1)
        if (mask & 1)
            ++count;
    return count;
}

void
setNodeRetrieved (PLANET_INFO *planetInfo, BYTE scanType, BYTE nodeNr)
{
    planetInfo->ScanRetrieveMask[scanType] |= ((DWORD) 1 << nodeNr);
}

/* globdata.c */
DWORD
getGameState32 (int startBit)
{
    DWORD v;
    int shift;
    for (v = 0, shift = 0; shift < 32; shift += 8, startBit += 8)
        v |= getGameState (startBit, startBit + 7) << shift;
    return v;
}

void
setGameState32 (int startBit, DWORD val)
{
    DWORD v = val;
    int i;
    for (i = 0; i < 4; ++i, v >>= 8, startBit += 8)
        setGameState (startBit, startBit + 7, v & 0xff);
}

/* solarsys.c */
bool
worldIsPlanet (const SOLARSYS_STATE *solarSys, const PLANET_DESC *world)
{
    return world->pPrevDesc == solarSys->SunDesc;
}

bool
worldIsMoon (const SOLARSYS_STATE *solarSys, const PLANET_DESC *world)
{
    return world->pPrevDesc != solarSys->SunDesc;
}

COUNT
planetIndex (const SOLARSYS_STATE *solarSys, const PLANET_DESC *world)
{
    const PLANET_DESC *planet = worldIsPlanet (solarSys, world) ?
            world : world->pPrevDesc;
    return planet - solarSys->PlanetDesc;
}

COUNT
moonIndex (const SOLARSYS_STATE *solarSys, const PLANET_DESC *moon)
{
    return moon - solarSys->MoonDesc;
}

bool
matchWorld (const SOLARSYS_STATE *solarSys, const PLANET_DESC *world,
        BYTE planetI, BYTE moonI)
{
    if (planetIndex (solarSys, world) != planetI)
        return false;
    if (moonI == MATCH_PLANET)
    {
        if (!worldIsPlanet (solarSys, world))
            return false;
    }
    else
    {
        if (!worldIsMoon (solarSys, world))
            return false;
        if (moonIndex (solarSys, world) != moonI)
            return false;
    }
    return true;
}

/* a report shown at once (not the lander's): recorded */
static STRING shown;
void DoDiscoveryReport (SOUND s) { (void) s; shown = pSolarSysState->SysInfo.PlanetInfo.DiscoveryString; }

/* --- the walk -------------------------------------------------------- */

static SOLARSYS_STATE sys;
static unsigned char *rp;

static void put8 (unsigned v) { *rp++ = (unsigned char) v; }
static void put16 (unsigned v) { put8 (v); put8 (v >> 8); }

/* CRC-16-CCITT */
static unsigned
crc16 (const unsigned char *p, unsigned n)
{
    unsigned crc = 0xFFFF;
    int b;
    while (n--)
    {
        crc ^= (unsigned) *p++ << 8;
        for (b = 0; b < 8; ++b)
            crc = (crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1) & 0xFFFF;
    }
    return crc;
}

void
sys_fuzz_state (const unsigned char *b)
{
    HFLEETINFO hFleet;
    int i;

    for (i = 0; i < SYS_FUZZ_STATE; ++i)
        GLOBAL (GameState[i]) = b[i];
    b += SYS_FUZZ_STATE;
    for (hFleet = GetHeadLink (&GLOBAL (avail_race_q)); hFleet; ++b)
    {
        FLEET_INFO *f = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        HFLEETINFO hNext = _GetSuccLink (f);
        f->allied_state = *b % 3;
        if (*b & 4)
            f->actual_strength = 0;
        UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        hFleet = hNext;
    }
}

static unsigned cur_k;

static void
world (PLANET_DESC *w, unsigned planet, unsigned moon)
{
    unsigned long masks[3];
    static unsigned char ev[EV_REC_SIZE];
    static FLEET_INFO fleets[EV_RACES];
    BYTE saved[sizeof GLOBAL (GameState)];
    ACTIVITY act = GLOBAL (CurrentActivity);
    COUNT n, i;
    PLANET_INFO *pi = &sys.SysInfo.PlanetInfo;
    HFLEETINFO hFleet;
    STRING ds;

    memcpy (saved, GLOBAL (GameState), sizeof saved);
    for (i = 0, hFleet = GetHeadLink (&GLOBAL (avail_race_q)); hFleet;
            ++i, hFleet = _GetSuccLink (fleets + i - 1))
    {
        FLEET_INFO *f = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        fleets[i] = *f;
        UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
    }
    ReinitQueue (&GLOBAL (npc_built_ship_q));
    EncounterGroup = 0;
    EncounterRace = -1;
    memset (&sys.SysInfo, 0, sizeof sys.SysInfo);
    /* GetPlanetInfo: the nodes taken */
    sys_world_masks (cur_k, planet, moon, masks);
    for (i = 0; i < NUM_SCAN_TYPES; ++i)
        pi->ScanRetrieveMask[i] = masks[i];
    sys.pOrbitalDesc = w;
    n_comms = 0;
    orbit = 0;
    shown = 0;

    (*sys.genFuncs->generateOrbital) (&sys, w);

    put8 (n_comms);
    for (i = 0; i < n_comms; ++i)
        put8 (comms[i]);
    put8 (orbit);
    ds = pi->DiscoveryString;
    put8 (ds ? str_table (ds) : 0);
    put8 (ds ? GetStringTableIndex (ds) : 0);
    put8 (shown ? str_table (shown) : 0);
    put8 (shown ? GetStringTableIndex (shown) : 0);
    if (orbit)
    {
        put16 ((unsigned) pi->SurfaceTemperature);
        put16 (pi->PlanetDensity);
        put16 (pi->PlanetRadius);
        put16 (pi->SurfaceGravity);
        put16 (pi->RotationPeriod);
        put16 ((unsigned) pi->AxialTilt);
        put16 (pi->Tectonics);
        put16 (pi->Weather);
        put16 (pi->AtmoDensity);
        put16 ((unsigned) pi->LifeChance);
        put16 (pi->PlanetToSunDist);

        n = (*sys.genFuncs->generateMinerals) (&sys, w, (COUNT) ~0);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            (*sys.genFuncs->generateMinerals) (&sys, w, i);
            put8 (pi->CurPt.x);
            put8 (pi->CurPt.y);
            put8 (pi->CurType);
            put16 (pi->CurDensity);
        }
        n = (*sys.genFuncs->generateEnergy) (&sys, w, (COUNT) ~0);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            (*sys.genFuncs->generateEnergy) (&sys, w, i);
            put8 (pi->CurPt.x);
            put8 (pi->CurPt.y);
        }
        n = (*sys.genFuncs->generateLife) (&sys, w, (COUNT) ~0);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            (*sys.genFuncs->generateLife) (&sys, w, i);
            put8 (pi->CurPt.x);
            put8 (pi->CurPt.y);
            put8 (pi->CurType);
        }
    }
    if (sys_side)
    {
        DWORD seed = TFB_SeedRandom (1);

        TFB_SeedRandom (seed);
        put8 (side_calls);
        put8 (side_n);
        for (i = 0; i < side_n * 5; ++i)
            put8 (side_rec[i]);
        put16 (LOWORD (seed));
        put16 (HIWORD (seed));
        side_calls = 0;
    }
    put8 (EncounterGroup);
    put8 ((BYTE) EncounterRace);
    put16 (LOWORD (GLOBAL_SIS (FuelOnBoard)));
    put16 (HIWORD (GLOBAL_SIS (FuelOnBoard)));
    put16 (LOWORD (GLOBAL_SIS (log_x)));
    put16 (HIWORD (GLOBAL_SIS (log_x)));
    put16 (LOWORD (GLOBAL_SIS (log_y)));
    put16 (HIWORD (GLOBAL_SIS (log_y)));
    put8 (CountLinks (&GLOBAL (encounter_q)));
    {
        HENCOUNTER h = GetHeadEncounter ();
        ENCOUNTER *e;
        if (h)
        {
            LockEncounter (h, &e);
            put8 (e->SD.Type);
            put8 (e->SD.Index);
            put16 ((unsigned) e->origin.x);
            put16 ((unsigned) e->origin.y);
            put16 (e->radius);
            put16 ((unsigned) e->SD.star_pt.x);
            put16 ((unsigned) e->SD.star_pt.y);
            put16 (LOWORD (e->log_x));
            put16 (HIWORD (e->log_x));
            put16 (LOWORD (e->log_y));
            put16 (HIWORD (e->log_y));
            UnlockEncounter (h);
        }
    }
    side_record (ev);
    put16 (crc16 (ev, EV_REC_SIZE));

    memcpy (GLOBAL (GameState), saved, sizeof saved);
    GLOBAL (CurrentActivity) = act;
    for (i = 0, hFleet = GetHeadLink (&GLOBAL (avail_race_q)); hFleet;
            ++i, hFleet = _GetSuccLink (fleets + i - 1))
    {
        FLEET_INFO *f = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        *f = fleets[i];
        UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
    }
}

/* --- the IP groups (-g) ---------------------------------------------- */

unsigned char sys_groups;

/* a group of ip_group_q, as the port's grp_record */
static void
rec_ip_group (BYTE race, const IP_GROUP *g)
{
    put8 (race);
    put16 (g->group_counter);
    put16 ((unsigned) g->loc.x);
    put16 ((unsigned) g->loc.y);
    put8 (g->sys_loc);
    put8 (g->dest_loc);
    put8 (g->task);
    put8 (g->orbit_pos);
    put8 (g->group_id);
    put8 (g->in_system);
}

/* the groups of the header at offset of a state file (grpinfo.c's
 * layout: NumGroups, day, month, pad, star (2), year (2), the offsets
 * (4 each)) */
static void
rec_header (GAME_STATE_FILE *fp, DWORD offset)
{
    BYTE ng, b, n, i;
    DWORD go[NUM_SAVED_BATTLE_GROUPS + 1];

    SeekStateFile (fp, offset, SEEK_SET);
    sread_8 (fp, &ng);
    sread_8 (fp, NULL);
    sread_8 (fp, NULL);
    sread_8 (fp, NULL);
    sread_16 (fp, NULL);
    sread_16 (fp, NULL);
    sread_a32 (fp, go, NUM_SAVED_BATTLE_GROUPS + 1);
    put8 (ng);
    for (i = 1; i <= ng; ++i)
    {
        if (!go[i])
        {
            put8 (0);
            put8 (0x20);            /* GF_GONE */
            continue;
        }
        SeekStateFile (fp, go[i], SEEK_SET);
        sread_8 (fp, &b);
        sread_8 (fp, &n);
        put8 (n ? b : 0);
        put8 (n);
        while (n--)
        {
            BYTE name, crew;

            sread_8 (fp, NULL);     /* its race */
            sread_16 (fp, NULL);
            sread_8 (fp, &name);
            sread_8 (fp, NULL);
            sread_16 (fp, NULL);
            sread_8 (fp, NULL);
            sread_8 (fp, NULL);
            sread_8 (fp, &crew);
            sread_8 (fp, NULL);
            sread_8 (fp, NULL);
            sread_8 (fp, NULL);
            sread_16 (fp, NULL);
            sread_16 (fp, NULL);
            put8 (name);
            put8 (crew);
        }
    }
}

/* --- the flight (-g): ipdisp.c on a display list ---------------------- */

/* the display list (process.c's, without the collisions and drawing) */
QUEUE disp_q;
PRIMITIVE DisplayArray[MAX_DISPLAY_PRIMS];
FRAME stars_in_space;
static COUNT prim_next;

HELEMENT
AllocElement (void)
{
    HELEMENT h = AllocLink (&disp_q);

    if (h)
    {
        ELEMENT *e;

        LockElement (h, &e);
        memset (e, 0, sizeof *e);
        e->PrimIndex = prim_next++ % MAX_DISPLAY_PRIMS;
        UnlockElement (h);
    }
    return h;
}
void FreeElement (HELEMENT h) { FreeLink (&disp_q, h); }
FRAME SetAbsFrameIndex (FRAME f, COUNT i) { (void) i; return f; }
FRAME DecFrameIndex (FRAME f) { return f; }

/* solarsys.c */
bool
playerInInnerSystem (void)
{
    return pSolarSysState->pBaseDesc != pSolarSysState->PlanetDesc;
}
void RemoveElement (HLINK h) { RemoveQueue (&disp_q, h); }
void SetUpElement (ELEMENT *e) { (void) e; }

/* process.c PreProcess */
static void
el_pre (ELEMENT *ElementPtr)
{
    ELEMENT_FLAGS state_flags;

    if (ElementPtr->life_span == 0)
    {
        ElementPtr->state_flags |= DISAPPEARING;
        if (ElementPtr->death_func)
            (*ElementPtr->death_func) (ElementPtr);
    }
    state_flags = ElementPtr->state_flags;
    if (!(state_flags & DISAPPEARING))
    {
        if ((state_flags & APPEARING) && (state_flags & PLAYER_SHIP))
            state_flags &= ~APPEARING;
        if (ElementPtr->preprocess_func && !(state_flags & APPEARING))
        {
            (*ElementPtr->preprocess_func) (ElementPtr);
            state_flags = ElementPtr->state_flags;
        }
        if (state_flags & FINITE_LIFE)
            --ElementPtr->life_span;
    }
    ElementPtr->state_flags = (state_flags & ~(POST_PROCESS | COLLISION))
            | PRE_PROCESS;
}

/* RedrawQueue's PreProcessQueue and PostProcessQueue */
static void
el_frame (void)
{
    HELEMENT h, hn;
    ELEMENT *e;

    for (h = GetHeadElement (); h; h = hn)
    {
        LockElement (h, &e);
        if (!(e->state_flags & PRE_PROCESS))
            el_pre (e);
        hn = GetSuccElement (e);
        UnlockElement (h);
    }
    for (h = GetHeadElement (); h; h = hn)
    {
        LockElement (h, &e);
        hn = GetSuccElement (e);
        if (e->state_flags & DISAPPEARING)
        {
            UnlockElement (h);
            RemoveElement (h);
            FreeElement (h);
        }
        else
        {
            e->current = e->next;
            e->state_flags = (e->state_flags
                    & ~(PRE_PROCESS | CHANGING | APPEARING)) | POST_PROCESS;
            UnlockElement (h);
        }
    }
}

#define FLY_FRAMES 600
#define FLY_EVERY  100

/* sysside.h's flight record: the seed, the queue, the elements */
static void
fly_rec (void)
{
    DWORD seed = TFB_SeedRandom (1);
    HIPGROUP hg, hgn;
    HELEMENT h, hn;
    BYTE n = 0;

    TFB_SeedRandom (seed);
    put16 (LOWORD (seed));
    put16 (HIWORD (seed));
    put8 (CountLinks (&GLOBAL (ip_group_q)));
    for (hg = GetHeadLink (&GLOBAL (ip_group_q)); hg; hg = hgn)
    {
        IP_GROUP *g = LockIpGroup (&GLOBAL (ip_group_q), hg);
        hgn = _GetSuccLink (g);
        rec_ip_group (g->race_id, g);
        UnlockIpGroup (&GLOBAL (ip_group_q), hg);
    }
    for (h = GetHeadElement (); h; h = hn)
    {
        ELEMENT *e;
        LockElement (h, &e);
        hn = GetSuccElement (e);
        if (e->pParent)
            ++n;
        UnlockElement (h);
    }
    put8 (n);
    for (h = GetHeadElement (); h; h = hn)
    {
        ELEMENT *e;
        IP_GROUP *g;

        LockElement (h, &e);
        hn = GetSuccElement (e);
        GetElementStarShip (e, &g);
        if (g)
        {
            put8 (g->group_id);
            put8 ((GetPrimType (&DisplayArray[e->PrimIndex]) == STAMP_PRIM
                    ? 2 : 0) | (e->state_flags & NONSOLID ? 1 : 0));
        }
        UnlockElement (h);
    }
}

/* the groups fly FLY_FRAMES frames from the system's entry
 * (enter_system), the flagship at rest where it came in */
static void
fly (void)
{
    COUNT f;

    fly_rec ();
    for (f = 1; f <= FLY_FRAMES; ++f)
    {
        el_frame ();
        if (f % FLY_EVERY == 0)
            fly_rec ();
    }
    /* then in planet 0's view (a new display list, as UQM makes it) */
    put8 (sys.SunDesc[0].NumPlanets != 0);
    if (sys.SunDesc[0].NumPlanets)
    {
        POINT ip = GLOBAL (ip_location);

        /* the flagship near the view's middle (an inner location) */
        GLOBAL (ip_location.x) = 500;
        GLOBAL (ip_location.y) = 2500;
        sys.pBaseDesc = sys.MoonDesc;
        sys.pOrbitalDesc = &sys.PlanetDesc[0];
        ReinitQueue (&disp_q);
        DoMissions ();
        el_frame ();
        for (f = 1; f <= FLY_FRAMES; ++f)
        {
            el_frame ();
            if (f % FLY_EVERY == 0)
                fly_rec ();
        }
        sys.pBaseDesc = sys.PlanetDesc;
        sys.pOrbitalDesc = NULL;
        GLOBAL (ip_location) = ip;
    }
    ReinitQueue (&disp_q);
}

/* sysside.h's group record */
static void
grp_rec (void)
{
    DWORD seed = TFB_SeedRandom (1);
    GAME_STATE_FILE *fp;
    HIPGROUP h, hn;
    BYTE b, n;
    COUNT star, year;
    DWORD go0;

    TFB_SeedRandom (seed);
    put16 ((unsigned) GLOBAL (BattleGroupRef));
    put16 (LOWORD (seed));
    put16 (HIWORD (seed));
    put8 (CountLinks (&GLOBAL (ip_group_q)));
    for (h = GetHeadLink (&GLOBAL (ip_group_q)); h; h = hn)
    {
        IP_GROUP *g = LockIpGroup (&GLOBAL (ip_group_q), h);
        hn = _GetSuccLink (g);
        rec_ip_group (g->race_id, g);
        UnlockIpGroup (&GLOBAL (ip_group_q), h);
    }

    fp = OpenStateFile (RANDGRPINFO_FILE, "rb");
    SeekStateFile (fp, 0, SEEK_SET);
    sread_8 (fp, NULL);
    sread_8 (fp, &b);
    sread_8 (fp, &n);
    sread_8 (fp, NULL);
    sread_16 (fp, &star);
    sread_16 (fp, &year);
    sread_32 (fp, &go0);
    put16 (star);
    put8 (b);
    put8 (n);
    put16 (year);
    if (!go0)
        put8 (0xFF);
    else
    {
        BYTE ng;

        SeekStateFile (fp, go0, SEEK_SET);
        sread_8 (fp, &b);           /* LastEncGroup */
        sread_8 (fp, &ng);
        put8 (b);
        put8 (ng);
        while (ng--)
        {
            IP_GROUP g;
            BYTE race, t;

            memset (&g, 0, sizeof g);
            sread_8 (fp, &race);
            sread_16 (fp, NULL);
            sread_8 (fp, NULL);
            sread_8 (fp, NULL);
            sread_16 (fp, &g.group_counter);
            sread_8 (fp, NULL);
            sread_8 (fp, &t);
            g.sys_loc = LONIBBLE (t);
            g.task = HINIBBLE (t);
            sread_8 (fp, &g.in_system);
            sread_8 (fp, NULL);
            sread_8 (fp, &t);
            g.dest_loc = LONIBBLE (t);
            g.orbit_pos = HINIBBLE (t);
            sread_8 (fp, &g.group_id);
            sread_16s (fp, &g.loc.x);
            sread_16s (fp, &g.loc.y);
            rec_ip_group (race, &g);
        }
    }
    rec_header (fp, 0);
    CloseStateFile (fp);

    fp = OpenStateFile (DEFGRPINFO_FILE, "rb");
    if (GLOBAL (BattleGroupRef))
        rec_header (fp, GLOBAL (BattleGroupRef));
    else
        put8 (0xFF);
    put16 ((unsigned) LengthStateFile (fp));
    CloseStateFile (fp);
}

/* solarsys.c LoadSolarSys's generation (seedRandomForSolarSys) */
static void
load_solar_sys (STAR_DESC *star)
{
    DWORD old_seed;
    COUNT i;

    memset (&sys, 0, sizeof sys);
    old_seed = TFB_SeedRandom (MAKE_DWORD (star->star_pt.x, star->star_pt.y));
    sys.SunDesc[0].pPrevDesc = 0;
    sys.SunDesc[0].rand_seed = TFB_Random ();
    sys.SunDesc[0].data_index = STAR_TYPE (star->Type);
    sys.genFuncs = getGenerateFunctions (star->Index);
    (*sys.genFuncs->generatePlanets) (&sys);
    for (i = 0; i < MAX_PLANETS; ++i)
        sys.PlanetDesc[i].pPrevDesc = &sys.SunDesc[0];
    TFB_SeedRandom (old_seed);
}

/* InitSolarSys from hyperspace (not a reentry), the IP groups' part:
 * the flagship at the view's bottom edge, the zoom (CheckZoomLevel),
 * the planets' places (ValidateOrbits), initNpcs (starcon.c: the
 * activity and the clock first) */
static void
enter_system (STAR_DESC *star)
{
    load_solar_sys (star);
    sys.pBaseDesc = sys.PlanetDesc;     /* the outer view */
    sys.pOrbitalDesc = NULL;
    GLOBAL (CurrentActivity) = MAKE_WORD (IN_INTERPLANETARY, 0);
    SetGameClockRate (INTERPLANETARY_CLOCK_RATE);
    GLOBAL (ShipFacing) = 0;
    GLOBAL (ip_planet) = 0;
    GLOBAL (in_orbit) = 0;
    GLOBAL (autopilot.x) = ~0;
    GLOBAL (autopilot.y) = ~0;
    GLOBAL (ShipStamp.origin.x) = SIS_SCREEN_WIDTH >> 1;
    GLOBAL (ShipStamp.origin.y) = SIS_SCREEN_HEIGHT - 2;
    GLOBAL (ip_location) = displayToLocation (GLOBAL (ShipStamp.origin),
            MAX_ZOOM_RADIUS);
    sys.SunDesc[0].radius = FindRadius (GLOBAL (ip_location),
            MAX_ZOOM_RADIUS << 1);
    XFormIPLoc (&GLOBAL (ip_location), &GLOBAL (ShipStamp.origin), TRUE);
    ValidateOrbitOrigins ();
    EncounterRace = -1;
    EncounterGroup = 0;
    GLOBAL (BattleGroupRef) = 0;
    ReinitQueue (&GLOBAL (ip_group_q));
    ReinitQueue (&GLOBAL (npc_built_ship_q));
    (*sys.genFuncs->initNpcs) (&sys);
    /* ResetSolarSys (InitDisplayList, DoMissions), then the view's
     * first RedrawQueue */
    ReinitQueue (&disp_q);
    DoMissions ();
    el_frame ();
}

/* the system's groups (sysside.h): in, the first group met, out, in
 * and out again */
static void
groups (STAR_DESC *star)
{
    ACTIVITY act = GLOBAL (CurrentActivity);
    HIPGROUP h;

    enter_system (star);
    grp_rec ();

    h = GetHeadLink (&GLOBAL (ip_group_q));
    if (!h)
        put8 (0xFF);
    else
    {
        IP_GROUP *g = LockIpGroup (&GLOBAL (ip_group_q), h);
        HSHIPFRAG s, sn;
        BYTE ok;

        /* ipdisp.c ip_group_collision, then the encounter's ships */
        EncounterGroup = g->group_id;
        g->task |= REFORM_GROUP;
        g->group_counter = 100;
        UnlockIpGroup (&GLOBAL (ip_group_q), h);
        ok = GetGroupInfo (GLOBAL (BattleGroupRef), EncounterGroup);
        put8 (EncounterGroup);
        put8 (ok);
        put8 (CountLinks (&GLOBAL (npc_built_ship_q)));
        EncounterRace = -1;
        for (s = GetHeadLink (&GLOBAL (npc_built_ship_q)); s; s = sn)
        {
            SHIP_FRAGMENT *f = LockShipFrag (&GLOBAL (npc_built_ship_q), s);
            sn = _GetSuccLink (f);
            put8 (f->race_id);
            put8 (f->captains_name_index);
            put8 (f->crew_level & 0xFF);
            if (sys_mode == SYS_KILLED)
            {   /* a battle (encount.c): its race */
                if (EncounterRace < 0)
                    EncounterRace = f->race_id;
            }
            else if (f->crew_level != INFINITE_FLEET)
                f->crew_level = (f->crew_level + 1) >> 1;
            UnlockShipFrag (&GLOBAL (npc_built_ship_q), s);
        }
        if (sys_mode == SYS_KILLED)
            ReinitQueue (&GLOBAL (npc_built_ship_q));
        /* back in the system (InitSolarSys, a reentry) */
        GLOBAL (ShipFacing) = 1;
        (*sys.genFuncs->reinitNpcs) (&sys);
        grp_rec ();
    }

    (*sys.genFuncs->uninitNpcs) (&sys);
    grp_rec ();

    enter_system (star);
    grp_rec ();
    fly ();
    (*sys.genFuncs->uninitNpcs) (&sys);
    grp_rec ();

    GLOBAL (ShipFacing) = 0;
    GLOBAL (CurrentActivity) = act;
}

unsigned
sys_star (unsigned k, unsigned char *rec)
{
    STAR_DESC *star = &starmap_array[k];
    DWORD old_seed;
    COUNT i, j;

    PlanData = planet_array;
    star_array = starmap_array;
    Elements = element_array;
    rp = rec;
    cur_k = k;
    CurStarDescPtr = star;
    pSolarSysState = &sys;
    memset (&sys, 0, sizeof sys);
    if (!GetLinkSize (&GLOBAL (npc_built_ship_q)))
    {
        /* globdata.c InitGameStructures: what the event oracle leaves
         * out (and its log_x, log_y: the port's new game's, at Sol) */
        InitQueue (&GLOBAL (npc_built_ship_q), 32, sizeof (SHIP_FRAGMENT));
        InitQueue (&GLOBAL (encounter_q), MAX_ENCOUNTERS,
                sizeof (ENCOUNTER));
        for (i = 0; i < NUM_MODULE_SLOTS; ++i)
            GLOBAL_SIS (ModuleSlots[i]) = EMPTY_SLOT + 2;
        GLOBAL_SIS (ModuleSlots[15]) = GUN_WEAPON;
        GLOBAL_SIS (ModuleSlots[2]) = CREW_POD;
        GLOBAL_SIS (ModuleSlots[8]) = STORAGE_BAY;
        GLOBAL_SIS (ModuleSlots[1]) = FUEL_TANK;
        GLOBAL_SIS (log_x) = UNIVERSE_TO_LOGX (1752);
        GLOBAL_SIS (log_y) = UNIVERSE_TO_LOGY (1450);
        /* the IP groups: their queue, the state files (InitGroupInfo),
         * the fleets' ship data CloneShipFragment takes (the ships'
         * SHIP_INFO: the port's numbers; SpeciesID: the Yehat rebels
         * fly the Yehat's ship) */
        InitQueue (&GLOBAL (ip_group_q), MAX_BATTLE_GROUPS,
                sizeof (IP_GROUP));
        InitQueue (&disp_q, MAX_DISPLAY_ELEMENTS, sizeof (ELEMENT));
        InitGroupInfo (TRUE);
        {
            HFLEETINFO hFleet, hNext;

            for (i = 0, hFleet = GetHeadLink (&GLOBAL (avail_race_q));
                    hFleet; hFleet = hNext, ++i)
            {
                FLEET_INFO *f = LockFleetInfo (&GLOBAL (avail_race_q),
                        hFleet);
                hNext = _GetSuccLink (f);
                f->SpeciesID = (i == YEHAT_REBEL_SHIP ? YEHAT_SHIP : i) + 1;
                f->crew_level = sys_fleet_crew (i, 0);
                f->max_crew = sys_fleet_crew (i, 1);
                f->max_energy = sys_fleet_crew (i, 2);
                UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
            }
        }
    }

    /* solarsys.c LoadSolarSys (seedRandomForSolarSys) */
    old_seed = TFB_SeedRandom (MAKE_DWORD (star->star_pt.x, star->star_pt.y));
    sys.SunDesc[0].pPrevDesc = 0;
    sys.SunDesc[0].rand_seed = TFB_Random ();
    sys.SunDesc[0].data_index = STAR_TYPE (star->Type);
    sys.genFuncs = getGenerateFunctions (star->Index);
    (*sys.genFuncs->generatePlanets) (&sys);
    for (i = 0; i < MAX_PLANETS; ++i)
        sys.PlanetDesc[i].pPrevDesc = &sys.SunDesc[0];
    TFB_SeedRandom (old_seed);

    put8 (sys.SunDesc[0].NumPlanets);
    for (i = 0; i < sys.SunDesc[0].NumPlanets; ++i)
    {
        PLANET_DESC *p = &sys.PlanetDesc[i];
        SYSTEM_INFO si;

        memset (&si, 0, sizeof si);
        DoPlanetaryAnalysis (&si, p);
        put8 (p->data_index);
        put16 ((unsigned) p->radius);
        put16 ((unsigned) p->location.x);
        put16 ((unsigned) p->location.y);
        put8 (p->NumPlanets);
        put16 ((unsigned) si.PlanetInfo.SurfaceTemperature);

        /* the inner system: solarsys.c GenerateMoons */
        old_seed = TFB_SeedRandom (p->rand_seed);
        (*sys.genFuncs->generateName) (&sys, p);
        (*sys.genFuncs->generateMoons) (&sys, p);
        for (j = 0; j < MAX_MOONS; ++j)
            sys.MoonDesc[j].pPrevDesc = p;
        TFB_SeedRandom (old_seed);
        sys.pBaseDesc = sys.MoonDesc;

        world (p, i, 0xFF);
        for (j = 0; j < p->NumPlanets; ++j)
        {
            PLANET_DESC *m = &sys.MoonDesc[j];
            put8 (m->data_index);
            put16 ((unsigned) m->radius);
            put16 ((unsigned) m->location.x);
            put16 ((unsigned) m->location.y);
            world (m, i, j);
        }
    }
    if (sys_groups)
        groups (star);
    CurStarDescPtr = NULL;
    return (unsigned) (rp - rec);
}
