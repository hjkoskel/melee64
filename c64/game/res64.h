/*
 *  res64.h - the resident block: what stays in RAM while the game
 *  switches from one mode program to another (C64FULLUQMPORT.md §5).
 *
 *  Each game mode (the SuperMelee menu, the battle, ...) is a program of
 *  its own, linked with prg.cfg to end below RES_BASE.  The resident
 *  block at RES_BASE..$BFFF holds:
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
#define PRG_ID_COUNT   6

#define RES_LOG_N  8
#define RES_TEST_DONE 0xAA

#define RES_MAGIC0 0x55             /* 'U' */
#define RES_MAGIC1 0x51             /* 'Q' */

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
    b64_menu melee;                 /* SuperMelee: mode, fleets, seed  */
    ph_u8 game_ok;                  /* RES_GAME holds a UQM game       */
} res_state;

#ifdef __CC65__
#define g_res (*(res_state *) RES_STATE)
/* start program g_res.next: never returns */
#define res_switch() (((void (*) (void)) RES_JMP_SWITCH) ())
#else
extern res_state g_res;
#endif


#endif /* RES64_H */
