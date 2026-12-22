/*
 *  evside.h - the event oracle (C64FULLUQMPORT.md §9, "evoracle"): runs
 *  a scenario (a .txt in scen/, compiled by evscen.py) day by day against a
 *  "side" and records the state after each day:
 *
 *    evuqm.c   UQM's own clock.c and gameev.c (the oracle, host only)
 *    evport.c  the port, game/clock64.c and game/gameev64.c (host and
 *              C64)
 *
 *  evrun.c is the interpreter, evact.inc the story actions (what UQM's
 *  dialogue scripts do to set the missions off), compiled once against
 *  each side: the port uses UQM's names.
 *
 *  Plain C89 types only: this is included next to UQM's headers.
 */

#ifndef EVSIDE_H
#define EVSIDE_H

#define EV_RACES   24               /* NUM_AVAILABLE_RACES */
#define EV_EVENTS  18               /* NUM_EVENTS */
#define EV_STATE_BYTES 155          /* GAME_STATE_BYTES */

/* the record of a day, little-endian words:
 *   date: day, month, year (2)
 *   tick_count (2), day_in_ticks (2)
 *   n_events, EV_EVENTS x (day, month, year (2), func), unused ones 0
 *   EV_RACES x fleet: actual_strength, known_strength, loc x y,
 *     known_loc x y, dest_loc x y (2 each), allied_state, days_left,
 *     growth, growth_fract, growth_err_term, func_index
 *   the EV_STATE_BYTES game state bytes
 *   activity (2), star index, crew cost, crew enlisted (2),
 *     hyperspace encounter checks */
#define EV_REC_DATE   0
#define EV_REC_EVENTS 8
#define EV_REC_FLEETS (EV_REC_EVENTS + 1 + EV_EVENTS * 5)
#define EV_FLEET_SIZE 22
#define EV_REC_STATE  (EV_REC_FLEETS + EV_RACES * EV_FLEET_SIZE)
#define EV_REC_MISC   (EV_REC_STATE + EV_STATE_BYTES)
#define EV_REC_SIZE   (EV_REC_MISC + 7)

/* the story actions (evact.inc) */
enum
{
    ACT_TRACK_ALL,          /* every race's sphere shows on the starmap */
    ACT_ZOQFOT_ALLY,
    ACT_SPATHI_ALLY,
    ACT_SHOFIXTI_RECRUIT,
    ACT_PKUNK_ALLY,
    ACT_PKUNK_GO_HOME,
    ACT_ILWRATH_DECEIVE,
    ACT_THRADD_ATTACK,
    ACT_YEHAT_REBEL,
    ACT_MYCON_AMBUSH,
    ACT_ARILOU_UMGAH,
    ACT_UTWIG_BOMB,
    ACT_SLY_DESTRUCT,
    ACT_COUNT
};

/* the scenario byte code (evscen.py) */
#define OP_END      0
#define OP_NEW      1               /* a new game                     */
#define OP_DAYS     2               /* lo, hi: run that many days     */
#define OP_ACT      3               /* action                         */
#define OP_ACTIVITY 4               /* LOBYTE (CurrentActivity)       */
#define OP_STAR     5               /* CurStarDescPtr->Index, 0: none */

void side_new_game (void);
void side_day (void);
void side_act (unsigned char act);
void side_activity (unsigned char activity);
void side_star (unsigned char index);
void side_record (unsigned char *rec);

/* EV_TIMING builds (evc64.c): around each day of the port */
void ev_time_begin (void);
void ev_time_end (void);

/* evrun.c: run a scenario; day () gets each day's record */
void ev_run (const unsigned char *scen,
        void (*day) (const unsigned char *rec));

#endif
