/*
 *  svoff.c - the saved game's layout as cc65 lays the game state out:
 *  compiled with cc65 -S (never run), its tables are each list's
 *  offsetof (game/save64f.h) and the struct's size.  test_save --offsets
 *  reads the .s and checks game/save64.c's host conversion against it.
 *
 *  Order: SV_GAME's offsets, uqm_game's size; then for ev64, fleet64,
 *  ph_velocity, star64, enc64 each: its list's offsets, its size.
 */

#include <stddef.h>

#include "game/gstate64.h"
#include "game/save64f.h"

#define X(f, k) offsetof (uqm_game, f),
const unsigned sv_off_game[] = { SV_GAME sizeof (uqm_game) };
#undef X
#define X(f, k) offsetof (ev64, f),
const unsigned sv_off_ev[] = { SV_EV64 sizeof (ev64) };
#undef X
#define X(f, k) offsetof (fleet64, f),
const unsigned sv_off_fleet[] = { SV_FLEET64 sizeof (fleet64) };
#undef X
#define X(f, k) offsetof (ph_velocity, f),
const unsigned sv_off_vel[] = { SV_VELOCITY sizeof (ph_velocity) };
#undef X
#define X(f, k) offsetof (star64, f),
const unsigned sv_off_star[] = { SV_STAR64 sizeof (star64) };
#undef X
#define X(f, k) offsetof (enc64, f),
const unsigned sv_off_enc[] = { SV_ENC64 sizeof (enc64) };
#undef X
