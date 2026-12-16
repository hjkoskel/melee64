/*
 *  sound64.h - SID sound effects for MELEE64 (Phase 4, minimal).
 *
 *  Voice 1: weapon fire (pitch per side), voice 2: hits and specials,
 *  voice 3: ship explosions; each takes its voice from the music for a
 *  while (music64.h mus_hold).  A destroyed ship's opponent plays its
 *  race's victory ditty.  Driven by the SFX_* flags battle64 raises
 *  each step.  Through display.h, so the host build just writes the fake
 *  address space.
 *
 *  Strict C89.
 */

#ifndef SOUND64_H
#define SOUND64_H

void snd_init (void);
void snd_events (unsigned char sfx);
void snd_off (void);
/* music (music64.h) on / off: the battle music and the victory ditties */
extern unsigned char g_snd_music;
/* the winner's victory ditty over the battle music (if on) */
void snd_ditty (unsigned char side);
/* start the battle music (if on) */
void snd_music (void);

#endif /* SOUND64_H */
