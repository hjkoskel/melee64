/*
 *  orbmodel.h - the host's model of ORBIT's turning planet (orbmodel.c),
 *  with the overlays' C (game/orbtopo64.c, game/orbsph64.c): their 64K
 *  (orb_mem), their entries, the turn's code, the checks' CRC.
 *
 *  A check builds a planet from orb_sp (orb_topo_main, orb_sph_main),
 *  takes the CRC of the sprites (ORB_SPR, 768 bytes), turns them
 *  ORB_TURNS columns (5 ticks each) and takes it again, with the
 *  pointers (orbcheck, test_orbit; the C64's: main_orbit.c OR_RCHK).
 *
 *  Strict C89.
 */

#ifndef ORBMODEL_H
#define ORBMODEL_H

#include "game/orbsph64.h"

extern ph_u8 orb_mem[];
extern ph_u8 orb_rend_rot, orb_rend_rn, orb_rend_dir, orb_rend_back,
        orb_rend_phase;

void orb_topo_main (void);
void orb_sph_main (void);
void orb_rend_half (ph_u8 h);
void orb_model_tick (void);

/* CRC-16 (0x1021, MSB first) of n bytes on from c */
ph_u16 orb_crc (const ph_u8 *p, unsigned n, ph_u16 c);

#endif
