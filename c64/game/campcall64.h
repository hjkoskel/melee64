/*
 *  campcall64.h - a campaign battle from the HYPER, SOLARSYS and ORBIT
 *  programs (the BATTLE program fights it: camp64.h): the encounter's
 *  ships in g_res.u.camp (n, infinite, race, crew), then camp_call;
 *  the program the battle goes back to sees the result with camp_back.
 *
 *  Strict C89.
 */
#ifndef CAMPCALL64_H
#define CAMPCALL64_H

#include "res64.h"

/* CloneShipFragment into npc_built_ship_q: the enemy's next ship (set
 * g_res.u.camp.n to 0 first), race, crew (0: its race's), its captain
 * (NameCaptain: TFB_Random, none of its race's twice) */
void camp_add (ph_u8 race, ph_u8 crew);     /* (campadd64.c) */
/* to COMM, the conversation conv (a CONVERSATION, COMM_SHIPS: the
 * ships' race's, COMM_STARBASE), and after it, if they fight, to BATTLE
 * (RunAwayAllowed's flag); then back to program back: never returns */
void camp_call (ph_u8 back, ph_u8 conv);
/* 1: back from BATTLE (g_res.u.camp: the ships' crews, 0 destroyed,
 * over, killed), and THRADDASH_BODY_COUNT updated (UninitEncounter);
 * 0: not from a battle */
ph_u8 camp_back (void);

/* campsys64.c (SOLARSYS, ORBIT): npc_built_ship_q to the battle; back
 * (camp_back), the ships left to it */
void camp_from_npcs (void);
void camp_to_npcs (void);

#endif /* CAMPCALL64_H */
