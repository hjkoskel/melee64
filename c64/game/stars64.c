/*
 *  stars64.c - the star map's data (data/stars64.h): the stars, the
 *  QuasiSpace portals and the names, once for the programs that use
 *  them.
 *
 *  Strict C89.
 */

/* the names are ASCII (data/stars64.h): cc65 would make the literals
 * PETSCII */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "physics64.h"
#define STARS64_DATA
#include "data/stars64.h"
