/*
 *  sstrip64.h - the trip's pilot (game/sstrip64.c): SOLARSYS built with
 *  SS_TRIP flies by itself (tools/vicetrip.sh).  Strict C89.
 */

#ifndef SSTRIP64_H
#define SSTRIP64_H

#include "ss64.h"

/* the controls of a frame (SS_*): from hyperspace (back 0) to the
 * system's special world (sstarget64.h) and so into orbit; back from
 * ORBIT (back 1) out of the system */
ph_u8 ss_trip_input (ph_u8 back);
/* the target, as the program starts (after ss_enter) */
void ss_trip_init (void);

#endif
