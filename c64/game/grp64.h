/*
 *  grp64.h - the interplanetary battle groups (C64FULLUQMPORT.md §7.6):
 *  UQM's grpinfo.c (BuildGroups, GetGroupInfo, PutGroupInfo and their
 *  state files) and the generators' initNpcs, reinitNpcs and uninitNpcs
 *  (gendefault.c and the special systems', grpinit64.c).
 *
 *  UQM keeps the groups in two state files: RANDGRPINFO_FILE, the
 *  groups of the last system visited (good for 7 days after it is
 *  left), and DEFGRPINFO_FILE, the "defined" groups the special systems
 *  make once (the Melnorme, the Shofixti, the Sol probe, the colony's
 *  Ur-Quan, the Zoq-Fot-Pik scout, the Sa-Matra's guard), each found by
 *  its offset in that file (a game state's GRPOFFS, BattleGroupRef).  The
 *  port keeps both in a pool in the shared state (uqm_game.grp_*: it
 *  survives the programs' switches):
 *
 *    a header: its offset (2; 0: the random one, always first), its
 *      groups (1), the ships of its first group when it was made (1:
 *      where the file put the groups, so that the next headers get UQM's
 *      offsets)
 *    a group: its race (1), its ships | GF_* (1), the captains' names
 *      (name - NAME_OFFSET, two a byte; GF_WIDE: a byte each), then
 *      (GF_CREW) each crew (1; else the race's crew_level)
 *    then the group list (the random file's group 0), or the live list
 *      parked while another program runs: GRP_LIST_SIZE bytes a group,
 *      its race the group's
 *
 *  The live list (ip_group_q) is the grp_* arrays in the program's own
 *  RAM, in queue order (6502: an array a field); the ships of an
 *  encounter or a conversation (npc_built_ship_q) are g_sys.npc_*
 *  (sysgen64.h, CloneShipFragment).
 *
 *  Strict C89.
 */
#ifndef GRP64_H
#define GRP64_H

#include "sysgen64.h"

#define MAX_BATTLE_GROUPS 32        /* globdata.h                      */

/* GetGroupInfo / PutGroupInfo (state.h) */
#define GROUPS_RANDOM  0u
#define GROUPS_ADD_NEW 0xFFFFu      /* (~0L: the port's offsets are 16-bit) */
#define GROUP_LIST     0
#define GROUP_INIT_IP  0xFF
#define GROUP_LOAD_IP  GROUP_LIST
#define GROUP_SAVE_IP  0xFF

/* IP_GROUP's task (grpinfo.h) */
#define IN_ORBIT        0
#define EXPLORE         1
#define FLEE            2
#define ON_STATION      3
#define IGNORE_FLAGSHIP (1 << 2)
#define REFORM_GROUP    (1 << 3)
#define MAX_REVOLUTIONS 5
/* ipdisp.h: NotifyOthers' targets */
#ifndef IPNL_ALL_CLEAR              /* (sysgen64.h too) */
#define IPNL_INTERCEPT_PLAYER 0
#define IPNL_ALL_CLEAR        0xFF
#endif
#define STATION_RADIUS  1600
#define ORBIT_RADIUS    2400

/* build.h */
#define NAME_OFFSET        5
#define NUM_CAPTAINS_NAMES 16

/* ip_group_q: IP_GROUP's fields, group i at [i] (the words' low and
 * high bytes apart: GRP_W) */
#define GRP_W_COUNTER 0             /* group_counter                   */
#define GRP_W_X       1             /* loc.x                           */
#define GRP_W_Y       2             /* loc.y                           */
#define GRP_B_SYS_LOC   6           /* (after the words' bytes)        */
#define GRP_B_DEST_LOC  7
#define GRP_B_TASK      8
#define GRP_B_ORBIT_POS 9
#define GRP_B_ID        10
#define GRP_B_IN_SYSTEM 11
#define GRP_FIELDS      12
extern ph_u8 grp_b[GRP_FIELDS][MAX_BATTLE_GROUPS];
extern ph_u8 grp_race[MAX_BATTLE_GROUPS];
extern ph_u8 grp_n;
#define grp_sys_loc   grp_b[GRP_B_SYS_LOC]
#define grp_task      grp_b[GRP_B_TASK]
#define grp_in_system grp_b[GRP_B_IN_SYSTEM]
#define grp_dest_loc  grp_b[GRP_B_DEST_LOC]
#define grp_orbit_pos grp_b[GRP_B_ORBIT_POS]
#define grp_id        grp_b[GRP_B_ID]
#define GRP_W(w, i) ((ph_u16) (grp_b[2 * (w)][i] | grp_b[2 * (w) + 1][i] << 8))
void grp_set_w (ph_u8 w, ph_u8 i, ph_u16 v);
/* the same, inline (w a constant: cc65 indexes the arrays directly) */
#define GRP_SET_W(w, i, v) (grp_b[2 * (w)][i] = (ph_u8) (v), \
        grp_b[2 * (w) + 1][i] = (ph_u8) ((ph_u16) (v) >> 8))
ph_u16 grp_revolutions (void);      /* % MAX_REVOLUTIONS << FACING_SHIFT */

/* the pool (uqm_game.grp_pool) */
#define GF_SHIPS 0x1F
#define GF_GONE  0x20               /* GroupOffset 0: it left the system */
#define GF_WIDE  0x40               /* a name byte a ship, not a nibble  */
#define GF_CREW  0x80               /* the crews follow the names      */
/* a list entry: the race, the words, sys_loc, dest_loc, task |
 * orbit_pos << 4, group_id | in_system << 7 */
#define GRP_LIST_SIZE 11
/* uqm_game.grp_list */
#define GRP_LIST_FILE   1           /* the random file's group list    */
#define GRP_LIST_PARKED 2           /* ip_group_q, parked (grp_park)   */

/* grpinfo.c (GROUP_INIT_IP: GetGroupInfoInit) */
ph_u8 GetGroupInfo (ph_u16 offset, ph_u8 which_group);
/* GetGroupInfo of a group (1..): its ships to npc_built_ship_q, the
 * encounter's (the list saved first; resident: ss_meet) */
ph_u8 grp_get (ph_u16 offset, ph_u8 which_group);
ph_u16 PutGroupInfo (ph_u16 offset, ph_u8 which_group);
/* (InitGroupInfo (TRUE): gnew64.c's uqm_new_game) */
/* InitGroupInfo (FALSE): the random groups and the list gone */
void grp_random_wipe (void);
/* BuildGroup: group i of ip_group_q, appended, all 0 but its race (no
 * room: 0xFF) */
ph_u8 BuildGroup (ph_u8 race_id);
void grp_remove (ph_u8 i);          /* RemoveQueue + FreeIpGroup         */
/* ipdisp.c: race's groups (the one that notifies too) told to
 * intercept the flagship, that all is clear, or to go to a place */
void NotifyOthers (ph_u8 which_race, ph_u8 target_loc);
/* ip_group_q while another program runs: parked in the pool, back */
void grp_park (void);
void grp_unpark (void);
/* the pool's header of offset (0: none); group which of header h (1..;
 * 0: none) */
ph_u8 *grp_header (ph_u16 offset);
ph_u8 *grp_group (ph_u8 *h, ph_u8 which);

/* the pool's use (the checks): the most it held, and what it had no
 * room for (UQM: none) */
extern ph_u16 grp_pool_max;
extern ph_u8 grp_pool_lost;

/* --- grpinit64.c (SOLARSYS) ------------------------------------------- */

/* GetGroupInfo (offset, GROUP_INIT_IP) */
ph_u8 GetGroupInfoInit (ph_u16 offset);
void BuildGroups (void);
/* the system's genFuncs->initNpcs, reinitNpcs, uninitNpcs (initNpcs
 * with solarsys.c's part before it: the queues, the encounter) */
void grp_init_npcs (void);
void grp_reinit_npcs (void);
void grp_uninit_npcs (void);
/* planetOuterLocation: planet i's location from its image in the
 * outer view; XFormIPLoc (&ip_location, &ShipStamp.origin, TRUE): the
 * flagship's place on the view from g_uqm.ip_x, ip_y (ss64.c) */
void planetOuterLocation (ph_u8 i, ph_i16 *x, ph_i16 *y);
void grp_ship_moved (void);

#ifndef __CC65__
/* the oracle's record (tools/sysoracle/sysside.h) */
void grp_record (void (*put8) (unsigned v));
void grp_record_queue (void (*put8) (unsigned v)); /* ip_group_q alone */
#endif

#endif
