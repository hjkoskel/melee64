/*
 *  orbr64.h - the ORBIT program's screen (game/orbr64.c): the planet
 *  report and messages in the SIS window, the panel (ipdraw64.h).
 *  Strict C89.
 */

#ifndef ORBR64_H
#define ORBR64_H

#include "ipdraw64.h"

/* the bitmap on, the panel (planet: 1.., ipdraw64.h ip_panel) */
void orbr_init (ph_u8 planet);

/* the scans' node counts for the report (before the turning planet:
 * the generators and the planet data are gone after it, orbsph64.h) */
void orbr_count (sys_desc *world);

/* the planet report (scan.c's PrintCoarseScanPC, with the scans' node
 * counts) of g_sys.info, beside and under the turning planet */
void orbr_report (sys_desc *world);

/* the scan menu's line under the report (ORBR_*: the one lit) */
#define ORBR_MINERAL 0              /* MINERAL_SCAN ..                 */
#define ORBR_ENERGY  1
#define ORBR_BIO     2              /* .. BIOLOGICAL_SCAN              */
#define ORBR_LAND    3              /* DISPATCH_SHUTTLE                */
#define ORBR_LEAVE   4
#define ORBR_ITEMS   5
void orbr_menu (ph_u8 lit);

/* a scan (scan.c's ScanPlanet: MINERAL_SCAN .. BIOLOGICAL_SCAN) on the
 * map under the menu, MAP_WIDTH x MAP_HEIGHT as UQM's: the nodes of
 * game/side64.c's list of that type.  wait: a frame's wait for each
 * line of the sweep (0: at once); it returns at once, drawn whole, if
 * wait says so (1: fire or RETURN pressed).  A shielded world: a
 * message instead. */
void orbr_scan (const sys_desc *world, ph_u8 scan, ph_u8 (*wait) (void));

/* the landing's map (PickPlanetSide: the scanned nodes, all of them
 * here) */
void orbr_land_map (const sys_desc *world);
/* the landing spot's cursor at map cell x, y, XORed in: drawn, or (the
 * same again) taken away */
void orbr_cursor (ph_u8 x, ph_u8 y);

/* a message (the stubs: a conversation, a battle), up to 3 lines */
void orbr_message (const char *l1, const char *l2, const char *l3);

#endif
