/*
 *  ai64.h - computer control for MELEE64.
 *
 *  Reduced version of UQM's cyborg.c (tactical_intelligence: avoid the
 *  planet, pursue/entice the enemy, fire when the weapon can hit, per-race
 *  special heuristics from each race's intelligence function).  Ratings
 *  (UQM intel.h names, chosen on the menu's READY screen):
 *    STANDARD  no target lead, aims within 4; decides every 4th frame
 *    GOOD      the same aim, decides every 2nd frame
 *    AWESOME   leads the target, aims within 2; every 2nd frame
 *  (the decision rate is game64.c's; it matters most.  Host CPU-vs-CPU
 *  trials, 200 battles each: AWESOME beats GOOD ~2:1, GOOD beats
 *  STANDARD ~5:3.  The benchmarks use AWESOME.)
 *
 *  Strict C89.
 */

#ifndef AI64_H
#define AI64_H

#include "battle64.h"

typedef enum
{
    AI_STANDARD = 0,
    AI_GOOD,
    AI_AWESOME
} b64_ai_rating;

/* weapon reach cache (b64_ai_input): NULL forces a new look-up */
/* closer to the planet than this (UQM display px), the computer player
 * steers away and does not close in */
#define AI_PLANET_DANGER 110

extern const b64_ship_desc *g_reach_d[2];
/* ... and that weapon's reach in UQM px (race ai hooks may read it) */
extern ph_u16 g_reach[2];

/* For race code's ai hook (race64.h), set before it is called: the side,
 * the enemy's distance, the nearest enemy weapon's (0xFFFF: none) and
 * the planet's, in UQM px, and the aiming error (angle units). */
extern ph_u8 ai_side, ai_err;
extern ph_u16 ai_ds, ai_thr, ai_pd;
/* calls side ai_side's race ai hook: returns the new input */
ph_u8 ai_race (ph_u8 in);

/* race ai hooks: fire whenever the enemy is within 1.5 x the weapon's
 * reach and the aim within `err` angle steps (for spreads and sprays
 * the general aim rule, within 1-2 steps, fires too seldom) */
#define AI_LOOSE_FIRE(in, side, err) \
    if (ai_ds <= (ph_u16) (g_reach[side] + (g_reach[side] >> 1)) \
            && ai_err < (err)) \
        (in) |= B64_WEAPON

/* Compute the B64_* input for `side` this frame. */
ph_u8 b64_ai_input (b64_battle *b, int side, b64_ai_rating rating);

#endif /* AI64_H */
