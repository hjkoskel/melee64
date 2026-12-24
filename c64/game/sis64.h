/*
 *  sis64.h - the flagship's (SIS's) capacities and gauges, the escorts'
 *  prices and captains (UQM's sis.c, build.c): the dialogue's runtime
 *  (game/commglue64.c) and the starbase's (game/sb64.c) alike.
 *
 *  Strict C89.
 */

#ifndef SIS64_H
#define SIS64_H

#include "gstate64.h"

/* sis.h (the same text as game/commshim/comm64.h's, where it is also
 * defined) */
#define FUEL_TANK_CAPACITY (50 * FUEL_TANK_SCALE)
#define HEFUEL_TANK_CAPACITY (100 * FUEL_TANK_SCALE)
#define MODULE_COST_SCALE 50
#define MAX_FUEL_BARS 10
#define FUEL_VOLUME_PER_ROW (HEFUEL_TANK_CAPACITY / MAX_FUEL_BARS)
#define FUEL_RESERVE FUEL_VOLUME_PER_ROW
#define STORAGE_BAY_CAPACITY 500
#define NUM_PURCHASE_MODULES 14
#define NUM_MODULES 20
#define NUM_BOMB_MODULES 10
#define MAX_LANDERS 10
#define CREW_EXPENSE_THRESHOLD 1000
#define UNDEFINED_DELTA 0x7FFF

/* CountSISPieces: the thrusters in the drive slots, the jets in the jet
 * slots, any other module in the module slots */
ph_u8 sis_count (ph_u8 piece);
/* GetCrewPodCapacity, GetFuelTankCapacity, GetStorageBayCapacity */
ph_u16 sis_crew_cap (void);
ph_u32 sis_fuel_cap (void);
ph_u16 sis_bay_cap (void);
/* DeltaSISGauges: crew and fuel kept within the capacities, the RU not
 * below 0; UNDEFINED_DELTA or 0: no change */
void sis_delta (ph_i16 crew, ph_i16 fuel, ph_i16 ru);

/* RACE_SHIP_COST / 100 (races.h: all whole hundreds) */
extern const ph_u8 sis_ship_cost[NUM_AVAILABLE_RACES];
/* NameCaptain on the escorts: a name (TFB_Random) no escort of the race
 * has */
ph_u8 esc_name_captain (ph_u8 race);

#endif /* SIS64_H */
