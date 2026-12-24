/*
 *  sb64.h - the starbase's rules (UQM's outfit.c and shipyard.c without
 *  their drawing): installing and selling modules, thrusters, jets and
 *  landers, buying and selling fuel, buying escorts, hiring and
 *  dismissing crew.  The COMM program's starbase overlay
 *  (game/sbovl64.c) and the host's check (test_starbase.c) alike.
 *
 *  Strict C89.
 */

#ifndef SB64_H
#define SB64_H

#include "sis64.h"

/* the rows of slots (outfit.c: EMPTY_SLOT + 0 .. 3) */
#define SB_DRIVE  0
#define SB_JET    1
#define SB_MODULE 2
#define SB_LANDER 3
#define SB_ROWS   4

/* a rule's answer */
#define SB_OK     0
#define SB_NO_RU  1             /* not enough RU                       */
#define SB_FULL   2             /* no room (capacity, slots, hangar)   */
#define SB_CREW   3             /* the crew pod still has crew         */
#define SB_FUEL   4             /* the tank still holds fuel           */
#define SB_CARGO  5             /* the storage bay still holds cargo   */
#define SB_EMPTY  6             /* nothing to sell or dismiss          */
#define SB_LOCKED 7             /* the bomb's slots                    */

/* the escorts' places in the shipyard (sis.h) */
#define SB_HANGAR MAX_BUILT_SHIPS
#define SB_SIS 0xFF             /* sb_crew's flagship                  */

/* the row's number of slots */
ph_u8 sb_slots (ph_u8 row);
/* the piece in the slot: a module, or EMPTY_SLOT + row (a lander slot:
 * PLANET_LANDER while slot < the landers) */
ph_u8 sb_piece (ph_u8 row, ph_u8 slot);
/* the slot cannot be changed (CHMMR_BOMB_STATE 3: the bomb's module
 * slots and the landers) */
ph_u8 sb_locked (ph_u8 row, ph_u8 slot);
/* a module's price in RU (GLOBAL (ModuleCost) * MODULE_COST_SCALE) */
ph_u16 sb_cost (ph_u8 piece);
/* the first piece offered for an empty slot of the row (DoInstallModule:
 * the thruster, the jets, the crew pod, the lander) */
ph_u8 sb_first (ph_u8 row);
/* the next piece offered for a module slot, dir +1 or -1: the purchase
 * modules with a price, the guns only in the first slot and the last
 * three */
ph_u8 sb_next (ph_u8 slot, ph_u8 piece, ph_s8 dir);
/* install the piece into an empty slot (pays its price) */
ph_u8 sb_install (ph_u8 row, ph_u8 slot, ph_u8 piece);
/* sell the slot's piece (refunds its price), unless still needed */
ph_u8 sb_remove (ph_u8 row, ph_u8 slot);

/* DoOutfit's start: the fuel rounded to whole units */
void sb_fuel_round (void);
/* ChangeFuelQuantity: a unit bought (+1) or sold (-1) */
ph_u8 sb_fuel (ph_s8 dir);

/* the allied races (GOOD_GUY), in avail_race_q's order: their number,
 * and the i-th's race */
ph_u8 sb_n_allied (void);
ph_u8 sb_allied (ph_u8 i);
/* a race's ship's price in RU, and its full crew (the template's crew
 * level within its maximum) */
ph_u16 sb_ship_price (ph_u8 race);
ph_u8 sb_ship_crew (ph_u8 race);
/* buy an escort (crew 1, a captain named), after the others */
ph_u8 sb_buy (ph_u8 race);
/* hire (+1) or dismiss (-1) a crewman of the flagship (SB_SIS) or of
 * escort i; an escort's first crewman costs (or refunds) its ship */
ph_u8 sb_crew (ph_u8 which, ph_s8 dir);
/* leaving escort i: with no crew it is sold (out of the list) */
void sb_crew_done (ph_u8 which);

/* the check (RBF_AUTO, test_starbase): a fixed flagship, RU and allies,
 * then n operations by a fixed rule through the functions above; the
 * result's CRC-16 (sb_crc) */
void sb_auto (ph_u16 n);
ph_u16 sb_crc (void);

#endif /* SB64_H */
