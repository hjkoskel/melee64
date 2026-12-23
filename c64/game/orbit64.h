/*
 *  orbit64.h - the ORBIT program's start (game/orbit64.c): the world
 *  the flagship orbits, from the game state SOLARSYS left.
 *  Strict C89.
 */

#ifndef ORBIT64_H
#define ORBIT64_H

#include "sysgen64.h"

/* LoadSolarSys's load into orbit: the system g_uqm.cur_star and the
 * planet g_uqm.ip_planet's moons generated, the world g_uqm.in_orbit
 * names (1: the planet, 2..: moon + 2) returned, in_orbit cleared */
sys_desc *orb_load (void);

/* the system's flight ended in orbit (END_INTERPLANETARY): ss_end's
 * part (game/ss64.c), the flagship appearing in hyperspace */
void orb_end (void);

/* sys_enter_orbit's checksum of what it made (the checks) */
ph_u16 orb_checksum (void);

#endif
