/*
 *  sstrip64.h - the trip's pilot (game/sstrip64.c): SOLARSYS built with
 *  SS_TRIP flies by itself (tools/vicetrip.sh): to the system's special
 *  world (sstarget64.h), into orbit; from ORBIT out of the system.
 *  TRIP_SLICE as well (tools/viceslice.py, the vertical slice): into
 *  Sol from hyperspace the first time, the starbase allied: it docks
 *  there (Earth's first moon); out of Sol, the autopilot set to Sol's
 *  neighbour (TRIP_X, TRIP_Y); in that system straight out again, the
 *  autopilot set back to Sol; into Sol again: to the Moon as the trip.
 *  Strict C89.
 */

#ifndef SSTRIP64_H
#define SSTRIP64_H

#include "ss64.h"

/* the controls of a frame (SS_*): from hyperspace (back 0) to the
 * system's special world (sstarget64.h) and so into orbit; back from
 * ORBIT (back 1) out of the system */
ph_u8 ss_trip_input (ph_u8 back);
/* the target, as the program starts (after ss_enter); TRIP_SLICE: the
 * autopilot's next leg, 1 to fly straight out of the system */
ph_u8 ss_trip_init (void);
/* the next star, the nearest to Sol */
#define TRIP_X 1806
#define TRIP_Y 1507
#define TRIP_SOL_X 1752                 /* (hyper64.h SOL_X, SOL_Y) */
#define TRIP_SOL_Y 1450

#endif
