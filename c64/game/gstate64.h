/*
 *  gstate64.h - the UQM game state that every mode program shares
 *  (C64FULLUQMPORT.md §7.1, §7.13): the game state flags (globdata.h),
 *  the game clock and its event queue (clock.c), the races' fleets
 *  (avail_race_q, races.h FLEET_INFO) and a few globals the events
 *  touch.
 *
 *  On the C64 it lives in the resident state (RES_GAME, res64.h), so
 *  it survives the switch from one mode program to another; on the
 *  host it is a plain variable.  The names follow UQM's, so code that
 *  ports UQM's (the dialogue scripts, the events) reads the same:
 *  GET_GAME_STATE / SET_GAME_STATE, AddEvent, ActivateStarShip.
 *
 *  The code is game/gstate64.c (the flags, the fleets), game/gnew64.c
 *  (a new game), game/clock64.c
 *  (UQM's clock.c) and game/gameev64.c (UQM's gameev.c);
 *  tools/evoracle checks them against UQM's own.
 *
 *  Strict C89.
 */

#ifndef GSTATE64_H
#define GSTATE64_H

#include "physics64.h"
#include "data/state64.h"
#include "data/fleet64.h"

/* --- the clock (clock.h) ------------------------------------------- */

#define START_YEAR 2155
#define HYPERSPACE_CLOCK_RATE     5     /* seconds a day */
#define INTERPLANETARY_CLOCK_RATE 30
/* GameClockTick () calls a second: UQM's 24; a program whose frame
 * rate differs defines its own before it includes this header */
#ifndef CLOCK_BASE_FRAMERATE
#define CLOCK_BASE_FRAMERATE 24
#endif

#define ABSOLUTE_EVENT 0
#define RELATIVE_EVENT 1

/* the events (gameev.h) */
#define ARILOU_ENTRANCE_EVENT        0
#define ARILOU_EXIT_EVENT            1
#define HYPERSPACE_ENCOUNTER_EVENT   2
#define KOHR_AH_VICTORIOUS_EVENT     3
#define ADVANCE_PKUNK_MISSION        4
#define ADVANCE_THRADD_MISSION       5
#define ZOQFOT_DISTRESS_EVENT        6
#define ZOQFOT_DEATH_EVENT           7
#define SHOFIXTI_RETURN_EVENT        8
#define ADVANCE_UTWIG_SUPOX_MISSION  9
#define KOHR_AH_GENOCIDE_EVENT      10
#define SPATHI_SHIELD_EVENT         11
#define ADVANCE_ILWRATH_MISSION     12
#define ADVANCE_MYCON_MISSION       13
#define ARILOU_UMGAH_CHECK          14
#define YEHAT_REBEL_EVENT           15
#define SLYLANDRO_RAMP_UP           16
#define SLYLANDRO_RAMP_DOWN         17
#define NUM_EVENTS                  18

/* ARILOU_SPACE */
#define CLOSING 0
#define OPENING 1

#define YEARS_TO_KOHRAH_VICTORY 4

typedef struct ev64
{
    ph_u8 day_index, month_index;
    ph_u16 year_index;
    ph_u8 func_index;
} ev64;

/* --- the fleets (races.h) ------------------------------------------ */

#define DEAD_GUY 0
#define GOOD_GUY 1
#define BAD_GUY  2

typedef struct fleet64
{
    ph_u16 actual_strength;     /* the sphere of influence; 0: none,
                                 * INFINITE_RADIUS: handled apart     */
    ph_u16 known_strength;      /* as last seen on the starmap         */
    ph_i16 loc_x, loc_y;        /* the centre of the sphere            */
    ph_i16 known_x, known_y;    /* as last seen on the starmap         */
    ph_i16 dest_x, dest_y;      /* where the fleet moves to            */
    ph_u8 allied_state;         /* DEAD_GUY, GOOD_GUY or BAD_GUY       */
    ph_u8 days_left;            /* days until dest                     */
    ph_u8 growth;               /* a day's growth, signed              */
    ph_u8 growth_fract;
    ph_u8 growth_err_term;
    ph_u8 func_index;           /* the event at dest; 0xFF: none       */
} fleet64;

/* ActivateStarShip () states (build.h) */
#define SET_ALLIED          0
#define SET_NOT_ALLIED     -1
#define CHECK_ALLIANCE     -2
#define SPHERE_KNOWN       -5
#define SPHERE_TRACKING    -6

/* LOBYTE (CurrentActivity) (globdata.h) */
#define SUPER_MELEE       0
#define IN_LAST_BATTLE    1
#define IN_ENCOUNTER      2
#define IN_HYPERSPACE     3
#define IN_INTERPLANETARY 4
#define WON_LAST_BATTLE   5
#define IN_BATTLE 0x0200u           /* MAKE_WORD (0, 1 << 1) */
#define START_INTERPLANETARY 0x0800u

/* the SIS (sis.h) */
#define FUEL_TANK_SCALE 100
#define CREW_POD_CAPACITY 50
#define NO_AUTOPILOT ((ph_i16) ~0)

/* the star the ship is at (CurStarDescPtr->Index), or none */
#define NO_STAR_INDEX 0

/* --- the shared state ---------------------------------------------- */

typedef struct uqm_game
{
    /* CLOCK_STATE */
    ph_u8 day_index, month_index;
    ph_u16 year_index;
    ph_i16 tick_count, day_in_ticks;
    /* the event queue, sorted by date, the soonest first; ev_held is 1
     * while processClockDayEvents () handles an event it took off the
     * queue (UQM frees it after, so it still counts against
     * NUM_EVENTS) */
    ph_u8 n_events, ev_held;
    ev64 events[NUM_EVENTS];

    fleet64 fleet[NUM_AVAILABLE_RACES];     /* avail_race_q */
    ph_u8 state[GAME_STATE_BYTES];          /* GameState */

    ph_u16 activity;                /* CurrentActivity                 */
    ph_u8 star_index;               /* CurStarDescPtr->Index           */
    ph_u8 crew_cost;                /* GLOBAL (CrewCost)               */
    ph_u8 fuel_cost;                /* GLOBAL (FuelCost)               */
    ph_u16 crew_enlisted;           /* GLOBAL_SIS (CrewEnlisted)       */
    ph_u32 fuel;                    /* GLOBAL_SIS (FuelOnBoard)        */
    /* the ship in the universe (UQM: GLOBAL_SIS (log_x, log_y), in
     * logical units) and where the autopilot goes (NO_AUTOPILOT) */
    ph_i16 ship_x, ship_y;
    ph_i16 autopilot_x, autopilot_y;
    /* HYPERSPACE_ENCOUNTER_EVENT calls to check_hyperspace_encounter ()
     * that the hyperspace program has still to make */
    ph_u8 hyper_checks;
} uqm_game;

#ifdef __CC65__
#include "res64.h"
#define g_uqm (*(uqm_game *) RES_GAME)
#else
extern uqm_game g_uqm;
#endif

#define GLOBAL(x) (g_uqm.x)

/* --- gstate64.c, gnew64.c -------------------------------------------- */

ph_u8 getGameState (ph_u16 startBit, ph_u16 endBit);
void setGameState (ph_u16 startBit, ph_u16 endBit, ph_u8 val);
ph_u32 getGameState32 (ph_u16 startBit);
void setGameState32 (ph_u16 startBit, ph_u32 val);

#define GET_GAME_STATE(n) getGameState ((n), (END_##n))
#define SET_GAME_STATE(n, v) setGameState ((n), (END_##n), (ph_u8) (v))
#define GET_GAME_STATE_32(n) getGameState32 (n)
#define SET_GAME_STATE_32(n, v) setGameState32 ((n), (v))

/* a new game: everything zero, the fleets as at the start
 * (InitGameStructures), the clock at Feb 17, START_YEAR
 * (InitGameClock) and the first events (AddInitialGameEvents) */
void uqm_new_game (void);

/* build.c, the fleet part: SPHERE_TRACKING, SPHERE_KNOWN,
 * CHECK_ALLIANCE, SET_ALLIED and SET_NOT_ALLIED */
ph_i16 ActivateStarShip (ph_u8 which_ship, ph_i16 state);

ph_u16 square_root (ph_u32 value);

/* --- clock64.c ------------------------------------------------------ */

void InitGameClock (void);
void SetGameClockRate (ph_u16 seconds_per_day);
/* is the date (adjusted to an absolute one if RELATIVE_EVENT) today or
 * later */
ph_u8 ValidateEvent (ph_u8 type, ph_u16 *pmonth_index, ph_u16 *pday_index,
        ph_u16 *pyear_index);
/* 1 if queued or handled at once, 0 if in the past or the queue is
 * full (UQM returns the event's handle) */
ph_u8 AddEvent (ph_u8 type, ph_u16 month_index, ph_u16 day_index,
        ph_u16 year_index, ph_u8 func_index);
void GameClockTick (void);
void MoveGameClockDays (ph_u16 days);

/* --- gameev64.c ----------------------------------------------------- */

void AddInitialGameEvents (void);
void EventHandler (ph_u8 selector);
void SetRaceDest (ph_u8 which_race, ph_i16 x, ph_i16 y, ph_u8 days_left,
        ph_u8 func_index);

#endif /* GSTATE64_H */
