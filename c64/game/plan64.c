/*
 *  plan64.c - the planet data (data/plan64.h), once for the programs
 *  that use it.
 *
 *  Strict C89.
 */

#include "physics64.h"
#define PLAN64_DATA
/* PLAN64_IO (SOLARSYS): in the RAM under the I/O (prg.cfg IODATA; read
 * with game/sysgen64.h's PLAN_* through game/io_c64.s) */
#if defined (__CC65__) && defined (PLAN64_IO)
#pragma rodata-name ("IODATA")
#endif
/* (ORBIT: its turning planet's (game/orbsph64.h) map parameters and
 * colours too, copied for its overlay orbtopo) */
#if defined (__CC65__) && defined (PRG_ORBIT)
#define PLAN64_TOPO
#define LANDER64_TERRAIN
#include "data/lander64.h"
#endif
#include "data/plan64.h"
