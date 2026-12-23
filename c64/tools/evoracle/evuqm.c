/*
 *  evuqm.c - the oracle side of the event oracle (evside.h): UQM's own
 *  clock.c, gameev.c and displist.c, linked with the stubs below for the
 *  rest of the game.  Host only; needs ../uqm.
 *
 *  The new game is UQM's InitGameStructures (the fleet part, with the
 *  starting fleets from data/fleet64.h through evfleet.c, which
 *  tools/mkfleet.py compiles from UQM's ship files), InitGameClock and
 *  AddInitialGameEvents, as starcon.c starts a game.
 */

#include "clock.h"
#include "gameev.h"
#include "globdata.h"
#include "races.h"
#include "build.h"
#include "encount.h"
#include "hyper.h"
#include "sis.h"
#include "libs/mathlib.h"
#include "libs/log.h"
#include "libs/threadlib.h"
#include "libs/memlib.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "evside.h"

GLOBDATA GlobData;
extern const unsigned short (*ev_fleet_start)[3];

/* the game state is UQM's size */
typedef char ev_state_size[sizeof GlobData.Game_state.GameState
        == EV_STATE_BYTES ? 1 : -1];

STAR_DESC *CurStarDescPtr;
static STAR_DESC cur_star;
static unsigned hyper_checks;

/* --- stubs ---------------------------------------------------------- */

void *HMalloc (int size) { return calloc (1, size ? size : 1); }
void HFree (void *p) { free (p); }
void log_add (log_Level level, const char *fmt, ...)
{
    (void) level;
    (void) fmt;
}
Mutex CreateMutex_Core (const char *name, DWORD syncClass)
{
    static int m;

    (void) name;
    (void) syncClass;
    return &m;
}
void DestroyMutex (Mutex m) { (void) m; }
void LockMutex (Mutex m) { (void) m; }
void UnlockMutex (Mutex m) { (void) m; }
void SleepThread (TimePeriod t) { (void) t; }
void DrawStatusMessage (const UNICODE *s) { (void) s; }
void check_hyperspace_encounter (void) { ++hyper_checks; }

/* globdata.c */
BYTE
getGameState (int startBit, int endBit)
{
    return (BYTE) (((startBit >> 3) == (endBit >> 3)
            ? (GLOBAL (GameState[startBit >> 3]) >> (startBit & 7))
            : ((GLOBAL (GameState[startBit >> 3]) >> (startBit & 7))
              | (GLOBAL (GameState[endBit >> 3])
              << (endBit - startBit - (endBit & 7)))))
            & ((1 << (endBit - startBit + 1)) - 1));
}

void
setGameState (int startBit, int endBit, BYTE val)
{
    GLOBAL (GameState[startBit >> 3]) =
            (GLOBAL (GameState[startBit >> 3])
            & (BYTE) ~(((1 << (endBit - startBit + 1)) - 1) << (startBit & 7)))
            | (BYTE)((val) << (startBit & 7));

    if ((startBit >> 3) < (endBit >> 3)) {
        GLOBAL (GameState[endBit >> 3]) =
                (GLOBAL (GameState[endBit >> 3])
                & (BYTE)~((1 << ((endBit & 7) + 1)) - 1))
                | (BYTE)((val) >> (endBit - startBit - (endBit & 7)));
    }
}

/* build.c */
HLINK
GetStarShipFromIndex (QUEUE *pShipQ, COUNT Index)
{
    HLINK hStarShip, hNextShip;

    for (hStarShip = GetHeadLink (pShipQ);
            Index > 0 && hStarShip; hStarShip = hNextShip, --Index)
    {
        LINK *StarShipPtr;

        StarShipPtr = LockLink (pShipQ, hStarShip);
        hNextShip = _GetSuccLink (StarShipPtr);
        UnlockLink (pShipQ, hStarShip);
    }

    return (hStarShip);
}

/* build.c, the fleet cases only */
COUNT
ActivateStarShip (COUNT which_ship, SIZE state)
{
    HFLEETINFO hFleet;

    hFleet = GetStarShipFromIndex (&GLOBAL (avail_race_q), which_ship);
    if (!hFleet)
        return 0;

    switch (state)
    {
        case SPHERE_TRACKING:
        case SPHERE_KNOWN:
        {
            FLEET_INFO *FleetPtr;

            FleetPtr = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
            if (state == SPHERE_KNOWN)
                which_ship = FleetPtr->known_strength;
            else if (FleetPtr->actual_strength == 0)
            {
                if (FleetPtr->allied_state == DEAD_GUY)
                    which_ship = 0;
            }
            else if (FleetPtr->known_strength == 0
                    && FleetPtr->actual_strength != INFINITE_RADIUS)
            {
                FleetPtr->known_strength = 1;
                FleetPtr->known_loc = FleetPtr->loc;
            }
            UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
            return (which_ship);
        }
        case CHECK_ALLIANCE:
        {
            UWORD flags;
            FLEET_INFO *FleetPtr = LockFleetInfo (&GLOBAL (avail_race_q),
                    hFleet);
            flags = FleetPtr->allied_state;
            UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
            return flags;
        }
        case SET_ALLIED:
        case SET_NOT_ALLIED:
        {
            FLEET_INFO *FleetPtr = LockFleetInfo (&GLOBAL (avail_race_q),
                    hFleet);

            if (FleetPtr->allied_state == DEAD_GUY)
            {   /* Strange request, silently ignore it */
                UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
                break;
            }

            if (state == SET_ALLIED)
                FleetPtr->allied_state = GOOD_GUY;
            else
                FleetPtr->allied_state = BAD_GUY;

            UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
            break;
        }
        case FEASIBILITY_STUDY:
            /* the escorts (built_ship_q): the new game's one */
            return (MAX_BUILT_SHIPS - CountLinks (&GLOBAL (built_ship_q)));
        default:
            abort ();   /* the escorts: not in the oracle */
    }
    return 0;
}

/* --- the side ------------------------------------------------------- */

void
side_new_game (void)
{
    COUNT i;

    /* the queues of an earlier scenario are left allocated */
    memset (&GlobData, 0, sizeof GlobData);
    CurStarDescPtr = NULL;
    hyper_checks = 0;

    /* globdata.c InitGameStructures, the fleets */
    InitQueue (&GLOBAL (avail_race_q), EV_RACES, sizeof (FLEET_INFO));
    for (i = 0; i < EV_RACES; ++i)
    {
        HFLEETINFO hFleet;
        FLEET_INFO *FleetPtr;

        hFleet = AllocLink (&GLOBAL (avail_race_q));
        if (!hFleet)
            abort ();
        FleetPtr = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        /* copyFleetInfo */
        FleetPtr->actual_strength = ev_fleet_start[i][0];
        FleetPtr->known_loc.x = ev_fleet_start[i][1];
        FleetPtr->known_loc.y = ev_fleet_start[i][2];

        FleetPtr->allied_state = BAD_GUY;
        FleetPtr->known_strength = 0;
        FleetPtr->loc = FleetPtr->known_loc;
        /* XXX: Hack: Rebel special case */
        if (i == YEHAT_REBEL_SHIP)
            FleetPtr->actual_strength = 0;
        FleetPtr->growth = 0;
        FleetPtr->growth_fract = 0;
        FleetPtr->growth_err_term = 255 >> 1;
        FleetPtr->days_left = 0;
        FleetPtr->func_index = ~0;

        UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
        PutQueue (&GLOBAL (avail_race_q), hFleet);
    }

    /* the rest of InitGameStructures that the events see */
    GLOBAL_SIS (CrewEnlisted) = CREW_POD_CAPACITY;
    GLOBAL_SIS (FuelOnBoard) = 10 * FUEL_TANK_SCALE;
    GLOBAL (CurrentActivity) = IN_INTERPLANETARY | START_INTERPLANETARY;
    GLOBAL (CrewCost) = 3;
    GLOBAL (FuelCost) = 20;
    ActivateStarShip (HUMAN_SHIP, SET_ALLIED);
    /* CloneShipFragment (HUMAN_SHIP, &GLOBAL (built_ship_q), 0): the
     * escort (FEASIBILITY_STUDY counts it) and its captain's name (the
     * queue empty: NameCaptain's one PickCaptainName) */
    InitQueue (&GLOBAL (built_ship_q), MAX_BUILT_SHIPS,
            sizeof (SHIP_FRAGMENT));
    {
        HLINK h = AllocLink (&GLOBAL (built_ship_q));
        if (!h)
            abort ();
        PutQueue (&GLOBAL (built_ship_q), h);
    }
    (void) TFB_Random ();
    CurStarDescPtr = 0;
    GLOBAL (autopilot.x) = ~0;
    GLOBAL (autopilot.y) = ~0;

    /* starcon.c */
    if (!InitGameClock ())
        abort ();
    AddInitialGameEvents ();
}

void
side_day (void)
{
    MoveGameClockDays (1);
}

void
side_act (unsigned char act)
{
    int i;

#include "evact.inc"
}

void
side_activity (unsigned char activity)
{
    GLOBAL (CurrentActivity) = (GLOBAL (CurrentActivity) & 0xFF00)
            | activity;
}

void
side_star (unsigned char index)
{
    cur_star.Index = index;
    CurStarDescPtr = index ? &cur_star : NULL;
}

static unsigned char *
put16 (unsigned char *p, unsigned v)
{
    p[0] = (unsigned char) v;
    p[1] = (unsigned char) (v >> 8);
    return p + 2;
}

void
side_record (unsigned char *rec)
{
    unsigned char *p = rec;
    unsigned char *n;
    HEVENT hEvent, hNext;
    HFLEETINFO hFleet, hNextFleet;
    int k;

    memset (rec, 0, EV_REC_SIZE);
    *p++ = GLOBAL (GameClock.day_index);
    *p++ = GLOBAL (GameClock.month_index);
    p = put16 (p, GLOBAL (GameClock.year_index));
    p = put16 (p, (unsigned) GLOBAL (GameClock.tick_count));
    p = put16 (p, (unsigned) GLOBAL (GameClock.day_in_ticks));

    n = p++;
    for (hEvent = GetHeadEvent (); hEvent; hEvent = hNext)
    {
        EVENT *e;

        LockEvent (hEvent, &e);
        ++*n;
        *p++ = e->day_index;
        *p++ = e->month_index;
        p = put16 (p, e->year_index);
        *p++ = e->func_index;
        hNext = GetSuccEvent (e);
        UnlockEvent (hEvent);
    }

    p = rec + EV_REC_FLEETS;
    for (hFleet = GetHeadLink (&GLOBAL (avail_race_q)); hFleet;
            hFleet = hNextFleet)
    {
        FLEET_INFO *f = LockFleetInfo (&GLOBAL (avail_race_q), hFleet);

        p = put16 (p, f->actual_strength);
        p = put16 (p, f->known_strength);
        p = put16 (p, (unsigned) f->loc.x);
        p = put16 (p, (unsigned) f->loc.y);
        p = put16 (p, (unsigned) f->known_loc.x);
        p = put16 (p, (unsigned) f->known_loc.y);
        p = put16 (p, (unsigned) f->dest_loc.x);
        p = put16 (p, (unsigned) f->dest_loc.y);
        *p++ = (unsigned char) f->allied_state;
        *p++ = f->days_left;
        *p++ = f->growth;
        *p++ = f->growth_fract;
        *p++ = f->growth_err_term;
        *p++ = f->func_index;
        hNextFleet = _GetSuccLink (f);
        UnlockFleetInfo (&GLOBAL (avail_race_q), hFleet);
    }

    p = rec + EV_REC_STATE;
    for (k = 0; k < EV_STATE_BYTES; ++k)
        *p++ = GLOBAL (GameState[k]);

    p = put16 (p, GLOBAL (CurrentActivity));
    *p++ = CurStarDescPtr ? CurStarDescPtr->Index : 0;
    *p++ = GLOBAL (CrewCost);
    p = put16 (p, GLOBAL_SIS (CrewEnlisted));
    *p++ = (unsigned char) hyper_checks;
}
