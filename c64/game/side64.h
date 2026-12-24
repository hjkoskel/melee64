/*
 *  side64.h - the planet's scan nodes (scan.c's GeneratePlanetSide,
 *  game/side64.c): ORBIT's, and the checks'.  Strict C89.
 */

#ifndef SIDE64_H
#define SIDE64_H

#include "sysgen64.h"

/* the most nodes: 32 of each scan type (the generators' DWORD masks;
 * UQM's display list holds 150, so it never drops one) */
#define SIDE_MAX (NUM_SCAN_TYPES * 32)

/* the nodes in UQM's display list order (the biological ones, then
 * the energy, then the minerals, each from its last node down; the
 * ones taken left out): */
extern ph_u8 side_n;
extern ph_u8 side_scan[SIDE_MAX];   /* scan type << 5 | node number   */
extern ph_u8 side_x[SIDE_MAX];      /* on the map: 0..MAP_WIDTH - 1   */
extern ph_u8 side_y[SIDE_MAX];      /*   0..MAP_HEIGHT - 1            */
extern ph_u8 side_type[SIDE_MAX];   /* the element, the creature, 0   */
extern ph_u8 side_size[SIDE_MAX];   /* a deposit's gross quality 0..2 */
extern ph_u8 side_amt[SIDE_MAX];    /* a deposit's amount (HIBYTE (its
                                     * density)), a creature's frame
                                     * (the random number's low byte) */
#define SIDE_SCAN(i) ((ph_u8) (side_scan[i] >> 5))

/* GeneratePlanetSide for world (its LoadPlanet: sys_side_hook); the
 * moving creatures are put at random (TFB_Random, the game's), and each
 * creature takes one more for its frame, as UQM's */
void side_generate (sys_desc *world);

/* the nodes summed, for the checks */
ph_u16 side_checksum (void);

#endif
