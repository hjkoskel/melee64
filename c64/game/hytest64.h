/*
 *  hytest64.h - hyperspace's simulation check (hytest64.c).
 *
 *  Strict C89.
 */

#ifndef HYTEST64_H
#define HYTEST64_H

#include "physics64.h"

#define HY_TEST_MARKS 8

/* runs the flights; marked () gets each mark's number and name,
 * stepped () (if any) each frame's events after it, entered () (if any)
 * is called after each hy_enter () */
void hy_selftest (void (*marked) (ph_u8 n, const char *name),
        void (*stepped) (ph_u8 events), void (*entered) (void));

#endif
