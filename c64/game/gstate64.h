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
#include "data/stars64.h"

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
#define FEASIBILITY_STUDY  -8
#define MAX_BUILT_SHIPS    12       /* the escorts (sis.h)             */

/* LOBYTE (CurrentActivity) (globdata.h) */
#define SUPER_MELEE       0
#define IN_LAST_BATTLE    1
#define IN_ENCOUNTER      2
#define IN_HYPERSPACE     3
#define IN_INTERPLANETARY 4
#define WON_LAST_BATTLE   5
#define IN_BATTLE 0x0200u           /* MAKE_WORD (0, 1 << 1) */
#define START_ENCOUNTER      0x0400u
#define START_INTERPLANETARY 0x0800u

/* the SIS (sis.h) */
#define FUEL_TANK_SCALE 100
#define CREW_POD_CAPACITY 50
#define NO_AUTOPILOT ((ph_i16) ~0)
#define NUM_DRIVE_SLOTS 11
#define NUM_JET_SLOTS 8
#define NUM_MODULE_SLOTS 16
/* the modules (sis.h) */
#define PLANET_LANDER   0
#define FUSION_THRUSTER 1
#define TURNING_JETS    2
#define CREW_POD        3
#define STORAGE_BAY     4
#define FUEL_TANK       5
#define HIGHEFF_FUELSYS 6
#define DYNAMO_UNIT     7
#define SHIVA_FURNACE   8
#define GUN_WEAPON      9
#define BLASTER_WEAPON 10
#define CANNON_WEAPON  11
#define TRACKING_SYSTEM 12
#define ANTIMISSILE_DEFENSE 13
#define EMPTY_SLOT     20           /* NUM_MODULES */

/* the star the ship is at (CurStarDescPtr->Index), or none */
#define NO_STAR_INDEX 0
/* CurStarDescPtr itself (uqm_game.cur_star): 0 none, 1 + i star_table[i],
 * CUR_QUASI + i quasi_table[i] (the QuasiSpace portals) */
#define CUR_NONE  0
#define CUR_QUASI 504               /* 1 + NUM_STARS + 1 (UQM's sentinel) */

/* --- the logical coordinates (units.h; UQM's original hyperspace
 * speed, not NORMALIZED_HYPERSPACE_SPEED) ------------------------------ */
#ifndef MAX_X_UNIVERSE              /* (data/stars64.h has them too) */
#define MAX_X_UNIVERSE 9999
#define MAX_Y_UNIVERSE 9999
#endif
#define LOG_SPACE_WIDTH  8192L      /* DISPLAY_TO_WORLD (256) << 3      */
#define LOG_SPACE_HEIGHT 7680L      /* DISPLAY_TO_WORLD (240) << 3      */
#define LOG_UNITS_X      99840L     /* (LOG_SPACE_WIDTH >> 4) * 195     */
#define LOG_UNITS_Y      12000L     /* (LOG_SPACE_HEIGHT >> 4) * 25     */
#define UNIVERSE_UNITS_X 6250L
#define UNIVERSE_UNITS_Y 625L
ph_i16 LOGX_TO_UNIVERSE (ph_i32 lx);
ph_i16 LOGY_TO_UNIVERSE (ph_i32 ly);
ph_i32 UNIVERSE_TO_LOGX (ph_i16 ux);
ph_i32 UNIVERSE_TO_LOGY (ph_i16 uy);
/* MAX_X_LOGICAL, MAX_Y_LOGICAL (gstate64.c checks them on the host) */
#define MAX_X_LOGICAL 159735L
#define MAX_Y_LOGICAL 191990L

/* --- the hyperspace encounters (encount.h ENCOUNTER) ---------------- */
#define MAX_ENCOUNTERS 16
#define MAX_HYPER_SHIPS 7
#define ONE_SHOT_ENCOUNTER  (1 << 7)
#define ENCOUNTER_REFORMING (1 << 6)

typedef struct enc64
{
    ph_i16 origin_x, origin_y;      /* the fleet's centre (universe)     */
    ph_u16 radius;
    ph_i16 star_x, star_y;          /* SD.star_pt: where it is now        */
    ph_i32 log_x, log_y;            /* the same, logical                  */
    ph_i16 transition_state;
    ph_u8 type;                     /* SD.Type: the race                  */
    ph_u8 index;                    /* SD.Index: ships (low nibble) and
                                     * ONE_SHOT / REFORMING               */
    ph_u8 crew[MAX_HYPER_SHIPS];    /* ShipList[].crew_level (race_id is
                                     * type; max_crew, max_energy are the
                                     * race's)                            */
} enc64;

/* how the HYPER program starts (uqm_game.hyper_entry) */
#define HYPER_APPEAR 0              /* the flagship appears (a system,
                                     * an encounter)                      */
#define HYPER_RESUME 1              /* as it was: back from the menu (UQM
                                     * stays in its battle loop there)    */

/* the battle groups' pool (game/grp64.h): what the shared state has
 * room for (gstate64.c checks it on the C64) */
#define GRP_POOL 800                /* (syscheck's peak: 700; 896 until
                                     * the SIS's cargo came, Phase 5;
                                     * 832 until the names came)        */
#define SIS_NAME_SIZE 16            /* sis.h: 15 characters and a NUL  */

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
    /* the ship in the universe: GLOBAL_SIS (log_x, log_y), logical
     * units (LOGX_TO_UNIVERSE gives the starmap's); where the autopilot
     * goes, universe units (NO_AUTOPILOT) */
    ph_i32 log_x, log_y;
    ph_i16 autopilot_x, autopilot_y;
    /* HYPERSPACE_ENCOUNTER_EVENT calls to check_hyperspace_encounter ()
     * that the hyperspace program has still to make */
    ph_u8 hyper_checks;

    /* the flagship: GLOBAL (velocity), GLOBAL (ShipFacing) (0: none,
     * else the facing + 1), the SIS's slots */
    ph_velocity velocity;
    ph_u8 ship_facing;
    ph_u8 drive_slots[NUM_DRIVE_SLOTS];
    ph_u8 jet_slots[NUM_JET_SLOTS];
    ph_u8 module_slots[NUM_MODULE_SLOTS];
    ph_u16 cur_star;                /* CurStarDescPtr (CUR_*)           */
    ph_u8 hyper_entry;              /* HYPER_APPEAR or HYPER_RESUME     */
    ph_u32 seed;                    /* TFB_Random's                    */
    /* hyperspace's statics (hyper.c), kept while the hyperspace menu's
     * programs run: MoveSIS's fuel bookkeeping, where a player's
     * QuasiSpace portal opens (SeedUniverse's portal_pt) */
    ph_u8 fuel_ticks;
    ph_u16 hyper_dx, hyper_dy, hyper_extra;
    ph_i16 portal_x, portal_y;
    /* the flagship in hyperspace while the menu's programs run (UQM
     * stays in its battle loop): hyper64.c hy_save, HYPER_RESUME */
    ph_u8 hy_facing, hy_status, hy_turn_wait, hy_thrust_wait;
    ph_u8 hy_special, hy_flags;
    ph_s8 hy_rx, hy_ry;
    /* the flagship in a solar system (game/ss64.c): GLOBAL (ip_location),
     * GLOBAL (ip_planet) (0: the outer system, else the planet + 1),
     * GLOBAL (in_orbit) (0, else 1: the planet, 2..: a moon + 2),
     * GLOBAL (ShipStamp.origin) (display) */
    ph_i16 ip_x, ip_y;
    ph_u8 ip_planet, in_orbit;
    ph_i16 ship_x, ship_y;
    /* the star g_uqm.cur_star (stars64.c uqm_set_star), for the
     * programs without the star table (SOLARSYS: STARS64_CUR) */
    star64 star;
    ph_u8 star_rainbow;             /* RAINBOW_DEFINED stars before it */
    char star_pre[8];               /* its name (ASCII): the prefix
                                     * ("Alpha" .. "Omicron") or "",    */
    char star_name[15];             /* the name (at most 14)           */
    /* the encounter queue (GLOBAL (encounter_q)), in queue order */
    ph_u8 n_enc;
    enc64 enc[MAX_ENCOUNTERS];

    /* the battle groups (game/grp64.h): GLOBAL (BattleGroupRef), the
     * defined groups' file's length (the next header's offset), the
     * random groups' star (0xFFFF none) and the date they expire,
     * LastEncGroup, the group list (GRP_LIST_*: none, the random file's,
     * ip_group_q parked) and its entries, the pool's bytes used */
    ph_u16 grp_ref;
    ph_u16 grp_def_len;
    ph_u16 grp_star;
    ph_u8 grp_day, grp_month;
    ph_u16 grp_year;
    ph_u8 grp_last_enc;
    ph_u8 grp_list, grp_list_n;
    ph_u16 grp_used;
    ph_u8 grp_pool[GRP_POOL];

    /* the escorts (GLOBAL (built_ship_q)), in queue order: ESC_* below
     * (the race, the crew and the captain's name packed in two bytes);
     * GLOBAL_SIS (ResUnits) */
    ph_u8 n_escorts;
    ph_u8 escort_race[MAX_BUILT_SHIPS];
    ph_u8 escort_crew[MAX_BUILT_SHIPS];
    ph_u32 res_units;

    /* the SIS's cargo and the modules' prices (UQM's SIS_STATE and
     * GLOBAL; the dialogue scripts change them, game/commshim) */
    ph_u8 landers;                  /* GLOBAL_SIS (NumLanders)          */
    ph_u16 elements[8];             /* GLOBAL_SIS (ElementAmounts)      */
    ph_u16 element_mass;            /* GLOBAL_SIS (TotalElementMass)    */
    ph_u16 bio_mass;                /* GLOBAL_SIS (TotalBioMass)        */
    ph_u8 module_cost[20];          /* GLOBAL (ModuleCost): NUM_MODULES */

    /* the conversation the COMM program is to hold (main_comm.c; its
     * ships in g_res.u.camp, the program to go back to camp.back) */
    ph_u8 comm;                     /* a CONVERSATION, or COMM_*       */
    ph_u8 comm_step;                /* a visit's part (COMM_STARBASE)  */
    ph_u8 comm_resume;              /* ORBIT's g_sys.resume, kept      */

    /* the nodes the lander took (PutPlanetInfo's ScanRetrieveMask) on
     * the world last landed on, its ids (cur_star: 0, none): one world
     * only (C64FULLUQMPORT.md §10) */
    ph_u16 taken_star;
    ph_u8 taken_planet, taken_orbit;
    ph_u32 taken[3];                /* NUM_SCAN_TYPES                  */

    /* GLOBAL_SIS (ShipName), (CommanderName), in the C library's
     * characters as the dialogue's text (cc65's PETSCII; the host's
     * ASCII: game/save64.c converts its saves); the ship's menu's
     * Settings renames (game/menuovl64.c) */
    char ship_name[SIS_NAME_SIZE];
    char captain_name[SIS_NAME_SIZE];
} uqm_game;

#define COMM_SHIPS    0xFF          /* the first ship's race's
                                     * (RaceCommunication)             */
#define COMM_STARBASE 0xFE          /* VisitStarBase                   */
#define COMM_MENU     0xFD          /* the ship's menu (devices, cargo,
                                     * roster, save and load); back in
                                     * g_res.u.camp.back.  A program
                                     * that finds it on its return comes
                                     * back from the menu: it goes on as
                                     * it was (ORBIT: no encounter)    */
#define COMM_ENDING   0xFB          /* the end (WON_LAST_BATTLE):
                                     * the outtakes, the credits, the
                                     * title                           */
#define COMM_REPORT   0xFC          /* reports (g_res.u.lrep): shown,
                                     * back to ORBIT, which goes on as
                                     * from the menu                   */

/* escort i: its race (a *_SHIP index, 0..22: 5 bits), its crew_level
 * (at most MAX_CREW_SIZE 42: 6 bits) and its captains_name_index (less
 * NAME_OFFSET: 5 bits, the race byte's top 3 and the crew byte's top
 * two; 0..15 the race's names, 16 Fwiffo, spathic.c); esc_set writes
 * all three */
#define ESC_RACE(i) ((ph_u8) (g_uqm.escort_race[i] & 0x1F))
#define ESC_CREW(i) ((ph_u8) (g_uqm.escort_crew[i] & 0x3F))
#define ESC_NAME(i) ((ph_u8) ((g_uqm.escort_race[i] >> 5 \
        | (g_uqm.escort_crew[i] & 0x80) >> 4 \
        | (g_uqm.escort_crew[i] & 0x40) >> 2) + 5))     /* + NAME_OFFSET */
void esc_set (ph_u8 i, ph_u8 race, ph_u8 crew, ph_u8 name);
#define esc_set_crew(i, c) (g_uqm.escort_crew[i] = (ph_u8) \
        ((g_uqm.escort_crew[i] & 0xC0) | (c)))

#ifdef __CC65__
#include "res64.h"
/* (UQM_GAME_AT: a test program with no resident block,
 * tools/sysoracle/systest64.c) */
#ifdef UQM_GAME_AT
#define g_uqm (*(uqm_game *) UQM_GAME_AT)
#else
#define g_uqm (*(uqm_game *) RES_GAME)
#endif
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

/* GET_GAME_STATE inline, for the hot paths: a field within one byte
 * (GET_GS1) or two (GET_GS2).  The host checks that it is and calls
 * getGameState: the C64's forms are then checked against it. */
#ifdef __CC65__
#define GET_GS1(n) ((ph_u8) ((g_uqm.state[(n) >> 3] >> ((n) & 7)) \
        & ((1u << (END_##n - (n) + 1)) - 1u)))
#define GET_GS2(n) ((ph_u8) (((g_uqm.state[(n) >> 3] \
        | ((ph_u16) g_uqm.state[((n) >> 3) + 1] << 8)) >> ((n) & 7)) \
        & ((1u << (END_##n - (n) + 1)) - 1u)))
#else
ph_u8 gs_check (ph_u16 startBit, ph_u16 endBit, ph_u8 bytes);
#define GET_GS1(n) gs_check ((n), (END_##n), 1)
#define GET_GS2(n) gs_check ((n), (END_##n), 2)
#endif
#define SET_GAME_STATE_32(n, v) setGameState32 ((n), (v))

/* a new game: everything zero, the fleets as at the start
 * (InitGameStructures), the clock at Feb 17, START_YEAR
 * (InitGameClock) and the first events (AddInitialGameEvents) */
void uqm_new_game (void);
/* InitGroupInfo (TRUE): the IP groups' store empty (gnew64.c) */
void grp_init_info (void);

/* build.c, the fleet part: SPHERE_TRACKING, SPHERE_KNOWN,
 * CHECK_ALLIANCE, SET_ALLIED and SET_NOT_ALLIED */
ph_i16 ActivateStarShip (ph_u8 which_ship, ph_i16 state);

ph_u16 square_root (ph_u32 value);

/* UQM's TFB_Random (libs/math/random.c) on g_uqm.seed, as UQM computes
 * it (its unsigned arithmetic included) */
ph_u32 TFB_Random (void);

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
/* gameevr64.c: the rarer events, which EventHandler hands on (in HYPER
 * and SOLARSYS a file, GEV_LOAD: the program's gev_load brings it into
 * gev_slot, gev_in then 1) */
void gev_rare (ph_u8 selector);
#ifdef GEV_LOAD
extern ph_u8 gev_in;
void gev_load (void);
void gev_unpack (void);         /* gev_c64.s: the loaded file unpacked */
#endif

#endif /* GSTATE64_H */
