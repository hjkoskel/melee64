/*
 *  ortest64.h - the ORBIT program's check (game/ortest64.c): the same
 *  orbits on the host (test_orbit.c) and on the C64.  Strict C89.
 */

#ifndef ORTEST64_H
#define ORTEST64_H

#include "orbit64.h"

/* a mark: its number, the star, orb_checksum () with the scan nodes'
 * side_checksum () and reported's hashes */
typedef void (*or_mark_fn) (ph_u8 n, ph_u16 star, ph_u16 sum);

/* every special system's special world (sstarget64.h): the flagship in
 * orbit there as SOLARSYS hands it over, the orbit generated, its
 * conversations played (their ships destroyed); reported (may be 0)
 * draws the report (the whole screen: an overlay's load took the
 * bitmap's start) and the three scans, and returns their screens'
 * hashes folded; then the mark */
void or_selftest (or_mark_fn marked, ph_u16 (*reported) (sys_desc *world));

#endif
