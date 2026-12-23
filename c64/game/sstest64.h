/*
 *  sstest64.h - interplanetary flight's check (game/sstest64.c): the
 *  same visits on the host (test_solarsys.c) and on the C64.  Strict C89.
 */

#ifndef SSTEST64_H
#define SSTEST64_H

#include "ss64.h"

/* a mark: its number, name, the star, the frames flown, ss_checksum ()
 * and at the orbit g_uqm.in_orbit (the world handed to ORBIT), else 0 */
/* a mark's checksums folded (the C64's record of it): ss_checksum,
 * the world, the screen's hash */
#define SS_MARK(sum, osum, h) \
    ((ph_u16) ((sum) ^ (osum) ^ (ph_u16) ((h) << 1 | (h) >> 15)))

typedef void (*ss_mark_fn) (ph_u16 n, const char *name, ph_u16 star,
        ph_u16 frames, ph_u16 sum, ph_u16 orbit_sum);

/* every special system: in from hyperspace, to its special world, into
 * orbit (handed to ORBIT, which is game/ortest64.c's to check: here
 * SOLARSYS starts again after it), out of the system; then Sol again,
 * the flagship turning by hand.  stepped (may be 0): after each frame,
 * with ss_step's events. */
void ss_selftest (ss_mark_fn marked, void (*stepped) (ph_u8 ev));

#endif
