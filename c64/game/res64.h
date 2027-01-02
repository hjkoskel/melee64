/*
 *  res64.h - the resident block: what stays in RAM while the game
 *  switches from one mode program to another (C64FULLUQMPORT.md §5).
 *
 *  Each game mode (the SuperMelee menu, the battle, ...) is a program of
 *  its own, linked with prg.cfg to end below RES_BASE (UQM64's below
 *  RES_LOW).  The resident block at RES_BASE..$BFFF holds:
 *
 *    RES_BASE    the resident code (game/res_c64.s): the mode switch, the
 *                loader and the unpacker; installed by the boot program
 *                (game/boot_c64.s), never overwritten
 *    RES_STATE   the state the programs hand to each other (res_state
 *                below)
 *    RES_GAME    the UQM game: flags, clock, events, fleets (uqm_game,
 *                game/gstate64.h)
 *
 *  A program switches mode by setting g_res.next and calling
 *  res_switch(): the resident code loads that program's file from the
 *  disk (packed by tools/pack.py --stream to end at RES_BASE), unpacks
 *  it to $0801 and starts it (game/crt0_prg.s).  Nothing but this block
 *  survives a switch.
 *
 *  The host build has no resident block: g_res is a plain variable and
 *  res_switch() is not used (the host runs the modes in one program).
 *
 *  Strict C89.
 */

#ifndef RES64_H
#define RES64_H

#include "menu64.h"

#define RES_BASE   0xB200u          /* the resident code (1152 bytes)  */
#define RES_STATE  0xB680u          /* the resident state             */
#define RES_GAME   0xB6E0u          /* the UQM game state (gstate64.h):
                                     * res_state has 96 bytes          */
#define RES_END    0xC000u
/* UQM64: the worlds' list (game/worlds64.h, C64FULLUQMPORT.md §10), a
 * part of the game that stays as the resident block does, below it:
 * UQM64's programs end at RES_LOW (their files' streams, tools/pack.py
 * --stream), MELEE64's at RES_BASE */
#define RES_WORLDS 0xB180u
#define RES_LOW    RES_WORLDS

/* the resident code's entry points (a JMP table at RES_BASE) */
#define RES_JMP_SWITCH (RES_BASE + 0u)
#define RES_JMP_LOAD   (RES_BASE + 3u)

/* the mode programs (res_c64.s: their file names, in this order) */
#define PRG_ID_MELEE   0
#define PRG_ID_BATTLE  1
#define PRG_ID_STARMAP 2
#define PRG_ID_HYPER   3
#define PRG_ID_SOLARSYS 4
#define PRG_ID_ORBIT   5
#define PRG_ID_COMM    6            /* a conversation (main_comm.c)    */
#define PRG_ID_LANDER  7            /* the lander (main_lander.c)      */
#define PRG_ID_SLIDES  8            /* the intro, the ending's slides
                                     * (main_slides.c)                 */
#define PRG_ID_COUNT   9

#define RES_LOG_N  8
#define RES_TEST_DONE 0xAA

#define RES_MAGIC0 0x55             /* 'U' */
#define RES_MAGIC1 0x51             /* 'Q' */

/* a campaign battle (C64FULLUQMPORT.md §7.11), BATTLE's input and its
 * result: the enemy's ships (npc_built_ship_q: the race, a *_SHIP
 * index; the crew_level, 0 after: destroyed; the captain's name), the
 * program to go back to, and what happened (UninitEncounter's) */
#define RES_NPC_MAX 14              /* MAX_SHIPS_PER_SIDE              */
typedef struct res_battle
{
    ph_u8 n;                        /* the ships                       */
    ph_u8 infinite;                 /* FleetIsInfinite                 */
    ph_u8 race[RES_NPC_MAX];
    ph_u8 crew[RES_NPC_MAX];
    ph_u8 name[RES_NPC_MAX];
    ph_u8 back;                     /* PRG_ID_* after the battle       */
    ph_u8 flags;                    /* RBF_*                           */
    ph_u8 over;                     /* RB_*: the battle's end          */
    ph_u8 killed;                   /* the enemy's ships destroyed     */
} res_battle;
/* res_battle.flags */
#define RBF_RUN     1               /* running away allowed (UQM
                                     * RunAwayAllowed)                 */
#define RBF_AUTO    2               /* a test (tools/vicecamp.py): no
                                     * player, the CPU on both sides,
                                     * RBF_AUTO_STEPS steps at most;
                                     * COMM attacks at once            */
#define RBF_TALK    4               /* (with RBF_AUTO) COMM converses,
                                     * the responses by rule           */
#define RBF_NO_CLOAK 8              /* the Ilwrath's AI never cloaks
                                     * (ilwrath.c ilwrath_intelligence:
                                     * IN_ENCOUNTER and the state
                                     * PROBE_ILWRATH_ENCOUNTER, the one
                                     * the probe called: its cloak
                                     * broken, ilwrathc.c)             */
#define RBF_AUTO_STEPS 6000
/* res_battle.over */
#define RB_NONE     0               /* not fought yet                  */
#define RB_WON      1               /* the enemy's fleet destroyed     */
#define RB_LOST     2               /* the flagship destroyed          */
#define RB_FLED     3               /* the player ran away, or it ended
                                     * with both sides left            */

/* the reports COMM shows (COMM_REPORT): the lander's, at its end
 * (game/lndpick64.c), or the one an orbit gives at once (the Chmmr's
 * starbase); then ORBIT goes on, the world's DiscoveryString as it was
 * left (disc_after, index_after).  Before res_battle.back. */
#define RES_LREP_MAX 4
typedef struct res_lrep
{
    ph_u8 n;
    ph_u8 disc[RES_LREP_MAX];       /* DISC_*                          */
    ph_u8 index[RES_LREP_MAX];      /* its string                      */
    ph_u8 disc_after, index_after;
} res_lrep;

/* SLIDES's presentation: which (RSL_*), back to a program (PRG_ID_*)
 * after it, flags (RSLF_*) */
#define RSL_INTRO 0                 /* intro.txt (a new game: HYPER)   */
#define RSL_FINAL 1                 /* final.txt (the end: COMM)       */
#define RSLF_AUTO 1                 /* a test: no waits, no story disk:
                                     * on at once                      */
typedef struct res_slides
{
    ph_u8 which, back, flags;
} res_slides;

/* g_res.battle: what BATTLE fights */
#define RES_BATTLE_NONE   0
#define RES_BATTLE_MELEE  1         /* a SuperMelee set-up (melee)     */
#define RES_BATTLE_CAMP   2         /* a campaign battle (camp)        */

/* The first bytes are read and written by res_c64.s: keep their
 * offsets (RS_* there; make chkasm checks them). */
typedef struct res_state
{
    ph_u8 magic[2];                 /* RES_MAGIC0/1 once the boot ran  */
    ph_u8 device;                   /* the drive the game came from    */
    ph_u8 next;                     /* program to start (PRG_ID_*)     */
    ph_u8 prev;                     /* the program that switched       */
    ph_u8 switches;                 /* switches since the boot         */
    /* the last switch's time in cycles: CIA #2 timer A (low word) and
     * timer B (its underflows), both counting down from $FFFF:
     * cycles = (0xFFFF - B) * 65536 + (0xFFFF - A) */
    ph_u8 sw_time[4];
    /* the times of the first RES_LOG_N switches (main_c64.c copies
     * sw_time there at each start) and the switch test's end marker
     * (RES_TEST_DONE, PRG_AUTOTEST builds): tools/viceswitch.sh reads
     * them at these offsets (10, 11) */
    ph_u8 test_done;
    ph_u8 sw_log[RES_LOG_N][4];
    /* 1: the boot program found a 1541 and put the fast loader's drive
     * code in it (game/drive.s; a 1541 or a 1581): res_load () uses it.
     * Offset 43. */
    ph_u8 fast;
    ph_u8 melee_ok;                 /* melee holds a SuperMelee set-up */
    union
    {
        b64_menu melee;             /* SuperMelee: mode, fleets, seed  */
        res_battle camp;            /* a campaign battle (battle)      */
        res_lrep lrep;              /* reports (COMM_REPORT)           */
        res_slides slides;          /* a presentation (slides)         */
    } u;
    ph_u8 game_ok;                  /* RES_GAME holds a UQM game       */
    ph_u8 battle;                   /* RES_BATTLE_*                    */
} res_state;

#ifdef __CC65__
#define g_res (*(res_state *) RES_STATE)
/* start program g_res.next: never returns.  MUS_MODE (a program with
 * music, C64FULLUQMPORT.md section 7.16): the music stopped first
 * (music_c64.s mus_switch; no note hangs while the next one loads) */
#ifdef MUS_MODE
void mus_switch (void);
#define res_switch() mus_switch ()
#else
#define res_switch() (((void (*) (void)) RES_JMP_SWITCH) ())
#endif
#else
extern res_state g_res;
#endif

/* UQM64's loading message (game/ls_c64.s: ORBIT's and LANDER's, one
 * each): a screen of its own (the VIC's bank 0) while the program works
 * for seconds with nothing to show; its own screen replaces it */
#ifdef __CC65__
void ls_show (void);
#else
#define ls_show() ((void) 0)
#endif


#endif /* RES64_H */
