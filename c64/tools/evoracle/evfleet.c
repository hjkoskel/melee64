/*
 *  evfleet.c - the starting fleets (data/fleet64.h, made by
 *  tools/mkfleet.py from UQM's ship files) for evuqm.c, apart from UQM's
 *  headers: fleet64.h's *_SHIP macros would clash with UQM's enum.
 */

typedef unsigned short ph_u16;

#define FLEET64_DATA
#include "data/fleet64.h"

const unsigned short (*ev_fleet_start)[3] = fleet_start;
