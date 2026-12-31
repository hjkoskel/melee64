/*
 *  smtest64.h - the starmap's render check (smtest64.c).
 *
 *  Strict C89.
 */

#ifndef SMTEST64_H
#define SMTEST64_H

#include "physics64.h"

#define SM_TEST_RENDERS 14

/* runs the renders; rendered () gets each one's number and name */
void sm_selftest (void (*rendered) (ph_u8 n, const char *name));

#endif
