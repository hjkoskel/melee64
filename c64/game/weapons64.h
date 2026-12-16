/*
 *  weapons64.h - MELEE64 weapons and specials.
 *
 *  The engine's side of weapons (weapons64.c): the firing rule of UQM
 *  ship_postprocess (a weapon fires when WEAPON is held, weapon_counter
 *  is 0 and the battery holds WEAPON_ENERGY_COST; then weapon_counter =
 *  WEAPON_WAIT; specials the same way with special_counter), which calls
 *  the race's fire / special hooks (race64.h); and the element
 *  behaviours race code can use: EF_HOMING, EF_ACCEL, EF_FADE
 *  (battle64.h), fighters (EL_FIGHTER).
 *
 *  Strict C89.
 */

#ifndef WEAPONS64_H
#define WEAPONS64_H

#include "battle64.h"

/* fighters (EL_FIGHTER, UQM urquan.c): fly at the enemy, laser it when
 * within range, fly home after ONE_WAY_FLIGHT frames of their life and
 * dock (+1 crew) */
#define FIGHTER_SPEED           DISPLAY_TO_WORLD (8)
#define ONE_WAY_FLIGHT          125
#define FIGHTER_LIFE            (ONE_WAY_FLIGHT + ONE_WAY_FLIGHT + 150)
#define FIGHTER_WEAPON_WAIT     8
#define FIGHTER_LASER_RANGE     (40 + 4)  /* UQM display px */

/* the special button was newly pressed (for the special hook) */
extern ph_u8 wp_pressed;

ph_u8 weapons64_ship_radius (ph_u8 ship_type);
void  weapons64_preprocess (b64_battle *b);
#ifdef __CC65__
void  wp_fvel_init (void);          /* C64: fighter velocity per angle */
#endif
void  weapons64_postprocess (b64_battle *b, int side);
void  weapons64_ship_died (b64_battle *b, int side);
void  weapons64_spawn_blast (b64_battle *b, ph_i16 x, ph_i16 y);

#endif /* WEAPONS64_H */
