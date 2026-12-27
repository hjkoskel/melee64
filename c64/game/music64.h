/*
 *  music64.h - music for MELEE64: the race victory ditties (and the
 *  format and player the battle music will use, melee64port.md section 10).
 *
 *  A tune is one event stream per SID voice (tools/mod2sid.py describes
 *  the format).  The C64 player (music_c64.s) runs in the raster
 *  interrupt, one tick per PAL frame (50 Hz).  The host build has no
 *  sound: mus_start / mus_stop do nothing there.
 *
 *  Sound effects (sound64.c) take a voice over with mus_hold: while held,
 *  the music still advances on that voice but does not touch the SID.
 *
 *  Strict C89.
 */

#ifndef MUSIC64_H
#define MUSIC64_H

#ifdef __CC65__
#define MUS_FASTCALL __fastcall__
#else
#define MUS_FASTCALL
#endif

/* UQM64's mode programs (music_c64.s MUS_SFX): sound effect n of the
 * program's sfx_tab on voice 3, unless a more important (higher) one
 * plays; the most important of an event mask's (sfx_map) */
void MUS_FASTCALL sfx_play (unsigned char n);
void MUS_FASTCALL sfx_events (unsigned char ev);
/* COMM's (game/commmus_c64.s): UQM's menu sounds */
#define SFX_MOVE 0
#define SFX_OK   1
#define SFX_NO   2

/* start a tune (all its voices) from the beginning; NULL = stop */
void MUS_FASTCALL mus_start (const unsigned char *tune);
/* play a tune over the current one (a victory ditty over the battle
 * music): the current one goes on when it has ended */
void MUS_FASTCALL mus_over (const unsigned char *tune);
/* the looping tune stops (the end of a battle); a ditty plays on */
void mus_end_loop (void);
/* 1: stop where it is, all gates off (before a disk load, which stops
 * the raster IRQ); 0: go on */
void MUS_FASTCALL mus_pause (unsigned char on);
void mus_stop (void);
/* number of voices still playing (0: the tune has ended) */
extern volatile unsigned char mus_busy;
/* wait until a tune played over another (a ditty) has ended (C64: the
 * IRQ plays it) */
void mus_wait (void);
/* frames each voice belongs to the sound effects (set by sound64.c) */
extern volatile unsigned char mus_hold[3];

/* the ditty of the ship in play on `side` (NULL if it has none), from
 * its race file (b64_race_ops.ditty) */
const unsigned char *mus_ditty (unsigned char side);

/* the battle music (data/music/battle.h, from rawmusic/battle.mod) */
extern const unsigned char *const mus_battle;

#endif /* MUSIC64_H */
