/*
 *  camp64.h - a campaign battle in the BATTLE program (C64FULLUQMPORT.md
 *  §7.11): UQM's encounter battle (encount.c BuildBattle, pickship.c
 *  GetEncounterStarShip, encount.c UninitEncounter) between the escorts
 *  and the flagship (g_uqm) and the enemy's ships (g_res.u.camp).
 *
 *  Strict C89.
 */
#ifndef CAMP64_H
#define CAMP64_H

#include "battle64.h"

/* 1: game64.c game_battle fights a campaign battle (camp_setup sets it
 * up, RUN/STOP runs away: b64_flee) */
extern ph_u8 g_camp;
/* 1: running away allowed (UQM RunAwayAllowed: res_battle.flags) */
extern ph_u8 g_camp_run;

/* the player's fleet slot's escort (an index of g_uqm.escort_*), or
 * CAMP_SIS: the flagship; the player's ships */
#define CAMP_SIS 0xFF
extern ph_u8 g_camp_idx[B64_MAX_FLEET];
extern ph_u8 g_camp_n;
/* the player's pick (b64_pick): a screen of the ships left */
void camp_pick (ph_u8 side);
/* the player's ship at fleet slot cur next: swapped to fleet_next (the
 * flagship: the last one, UQM's battle_counter = 1) */
void camp_take (ph_u8 cur);

/* the overlay (campovl64.c): the set-up but the first ships, the end */
typedef struct camp_ovl_ops
{
    /* the encounter screen (UQM InitEncounter): 1 attack, 0 converse
     * (to come, Phase 5: no battle) */
    ph_u8 (*meet) (void);
    void (*setup) (b64_battle *b, ph_u16 seed);
    void (*end) (int result);
} camp_ovl_ops;
extern const camp_ovl_ops camp_ovl;

/* the battle from g_uqm and g_res.u.camp (game64.c game_battle) */
void camp_setup (b64_battle *b, ph_u16 seed);
/* the battle, its results (UninitEncounter's) into g_uqm and
 * g_res.u.camp, then back to g_res.u.camp.back: never returns */
void camp_run (void);

#endif /* CAMP64_H */
