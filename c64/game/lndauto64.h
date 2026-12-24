/*
 *  lndauto64.h - a player for the lander's checks (game/lndauto64.c):
 *  the input of a step from the state, so a landing plays itself the
 *  same on the host (test_lander.c) and the C64 (the LANDER program's
 *  check build).  It steers for the nearest node it can take (a
 *  deposit, a canister), shoots the creatures on its way, and leaves
 *  when the hold is full, nothing is left, the crew is low or after
 *  limit steps.  Strict C89.
 */

#ifndef LNDAUTO64_H
#define LNDAUTO64_H

#include "lander64.h"

void lnd_auto_init (ph_u16 limit);
ph_u8 lnd_auto_input (void);
#ifndef __CC65__
/* (the host's) 1: it also visits each energy node once */
extern ph_u8 lnd_auto_energy;
#endif

#endif
