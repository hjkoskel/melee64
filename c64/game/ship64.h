/*
 *  ship64.h - the ship's systems' rules (C64FULLUQMPORT.md §7.12): the
 *  devices (UQM's devices.c InventoryDevices, InvokeDevice, UseCaster),
 *  the roster (roster.c DeltaSupportCrew) and the cargo's worth
 *  (cargo.c), without their drawing.  The COMM program's ship's menu
 *  (game/menuovl64.c, in the overlay "sb") and the host's check
 *  (test_ship.c) alike.
 *
 *  Where the flagship is comes from the shared state, as the flight's
 *  programs leave it when they call the menu: g_uqm.activity's low byte
 *  (IN_HYPERSPACE, IN_INTERPLANETARY), g_uqm.in_orbit (ORBIT's: 1 the
 *  planet, 2.. a moon; 0 in the flight), g_uqm.ip_planet (the planet +
 *  1), g_uqm.star_index (CurStarDescPtr->Index) and the system's IP
 *  groups parked in the pool (grp64.h GRP_LIST_PARKED).
 *
 *  Strict C89.
 */

#ifndef SHIP64_H
#define SHIP64_H

#include "gstate64.h"

/* the devices (globdata.h), in UQM's order */
#define PORTAL_SPAWNER_DEVICE   0
#define TALKING_PET_DEVICE      1
#define UTWIG_BOMB_DEVICE       2
#define SUN_EFFICIENCY_DEVICE   3
#define ROSY_SPHERE_DEVICE      4
#define AQUA_HELIX_DEVICE       5
#define CLEAR_SPINDLE_DEVICE    6
#define ULTRON_0_DEVICE         7
#define ULTRON_1_DEVICE         8
#define ULTRON_2_DEVICE         9
#define ULTRON_3_DEVICE        10
#define MAIDENS_DEVICE         11
#define UMGAH_HYPERWAVE_DEVICE 12
#define BURVIX_HYPERWAVE_DEVICE 13
#define DATA_PLATE_1_DEVICE    14
#define DATA_PLATE_2_DEVICE    15
#define DATA_PLATE_3_DEVICE    16
#define TAALO_PROTECTOR_DEVICE 17
#define EGG_CASING0_DEVICE     18
#define EGG_CASING1_DEVICE     19
#define EGG_CASING2_DEVICE     20
#define SYREEN_SHUTTLE_DEVICE  21
#define VUX_BEAST_DEVICE       22
#define DESTRUCT_CODE_DEVICE   23
#define URQUAN_WARP_DEVICE     24
#define ARTIFACT_2_DEVICE      25
#define ARTIFACT_3_DEVICE      26
#define LUNAR_BASE_DEVICE      27
#define NUM_DEVICES            28

/* InvokeDevice's answer (DeviceStatus) */
#define DEV_FAILURE        0
#define DEV_SUCCESS        1
#define DEV_SUCCESS_QUIET  2        /* DEVICE_SUCCESS_NO_SOUND        */

#define PORTAL_FUEL_COST (10 * FUEL_TANK_SCALE)

/* InventoryDevices: the devices on board, in UQM's order, into list
 * (NUM_DEVICES bytes); their number */
ph_u8 dev_inventory (ph_u8 *list);

/* InvokeDevice: the device used where the flagship is (its game state
 * changes as UQM's).  An encounter it starts: START_ENCOUNTER in
 * g_uqm.activity, the ships to talk to in dev_npc (CHMMR_SHIP: the Sun
 * Device's; 0xFF: none, a "fake load"'s conversation, dev_comm) */
ph_u8 dev_invoke (ph_u8 device);
extern ph_u8 dev_npc;
/* the Sun Device's flash: it was used in orbit (whatever came of it) */
extern ph_u8 dev_flash;

/* DevicesMenu's end: 1 if the menu is to be left for the flight (an
 * encounter, a portal, the flagship gone) */
ph_u8 dev_leave (void);

/* RaceCommunication with CHECK_LOAD (a device's "fake load"): the
 * conversation it holds (a CONVERSATION) */
ph_u8 dev_comm (void);

/* the roster (DeltaSupportCrew): one crewman moved from the flagship to
 * escort i (+1) or back (-1); 0 if refused (none to give, no room) */
ph_u8 roster_delta (ph_u8 i, ph_s8 delta);

/* the cargo: an element's worth in RU a unit (GLOBAL (ElementWorth)),
 * the bio data's (BIO_CREDIT_VALUE) */
#define NUM_ELEMENT_CATEGORIES 8
#define BIO_CREDIT_VALUE 2
extern const ph_u8 cargo_worth[NUM_ELEMENT_CATEGORIES];

#endif /* SHIP64_H */
