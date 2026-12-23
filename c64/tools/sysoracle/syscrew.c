/*
 *  syscrew.c - the port's ship crews (data/fleet64.h fleet_crew) for the
 *  oracle side (sysuqm.c), whose FLEET_INFO the event oracle leaves
 *  without them: crew_level, max_crew, max_energy of race r (k 0..2).
 *
 *  Strict C89.
 */

#include "game/physics64.h"
#define FLEET64_CREW
#include "data/fleet64.h"

unsigned sys_fleet_crew (unsigned r, unsigned k);

unsigned
sys_fleet_crew (unsigned r, unsigned k)
{
    return fleet_crew[r][k];
}
