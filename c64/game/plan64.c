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
#include "data/plan64.h"
