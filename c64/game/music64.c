/*
 *  music64.c - the battle music, and which victory ditty a ship has (see
 *  music64.h): its race code's (race64.h).  The ditties are UQM's
 *  (dittys/<race>ditty.mod, CC BY-NC-SA 2.5), converted by
 *  tools/mod2sid.py into data/music/.
 *
 *  Strict C89.
 */

#include "music64.h"
#include "battle64.h"
#include "race64.h"

#include "../data/music/battle.h"

const unsigned char *const mus_battle = battle_music;

const unsigned char *mus_ditty (unsigned char side)
{
    return g_race_ops[side] != NULL ? g_race_ops[side]->ditty : NULL;
}

#ifndef __CC65__                    /* C64: music_c64.s */
volatile unsigned char mus_busy;
volatile unsigned char mus_hold[3];

void mus_start (const unsigned char *tune)
{
    (void) tune;
}

void mus_over (const unsigned char *tune)
{
    (void) tune;
}

void mus_end_loop (void)
{
}

void mus_pause (unsigned char on)
{
    (void) on;
}

void mus_stop (void)
{
}

void mus_wait (void)
{
}
#endif
