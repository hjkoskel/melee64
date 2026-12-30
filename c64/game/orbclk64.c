/*
 *  orbclk64.c - ORBIT's file gevo (ORB_GEV_OVL: the Makefile's orb_gevo,
 *  orbovl.cfg at ORB_OVL_AT, its head game/orbovl_c64.s CLK):
 *  the clock moved by orb_days days (game/clock64.c MoveGameClockDays,
 *  with the events of game/gameev64.c and game/gameevr64.c in the file
 *  too).  ORBIT moves the clock once in a game, as the Talking Pet's
 *  hypnosis ends (game/sysspec64.c ZapToUrquanEncounter): the program
 *  leaves them out and loads this (main_orbit.c MoveGameClockDays).
 *
 *  Strict C89.
 */

#include "gstate64.h"

extern ph_u16 orb_days;             /* (main_orbit.c's) */

void
orb_clock_main (void)
{
    MoveGameClockDays (orb_days);
}
