/*
 *  ipgrp64.h - the IP groups in the flight (ipdisp.c): the display
 *  list's group elements, in its order after the flagship, moved by
 *  ip_group_preprocess each frame (SOLARSYS, game/ipgrp64.c).
 *
 *  The group of element k is ip_group_q's group ipg_order[k]; an
 *  element's state is kept at its group's index (ipg_x[i]: group i's).
 *  Collisions are tested once a frame, at the new places (UQM tests
 *  them through the frame, process.c).
 *
 *  Strict C89.
 */

#ifndef IPGRP64_H
#define IPGRP64_H

#include "grp64.h"

#define FLIP_WAIT  42               /* ipdisp.c: the flagship's juggle  */
#define TRACK_WAIT 5
#define ORBIT_SPEED 60

/* the element flags */
#define EL_NONSOLID 0x01            /* no collisions this frame         */
#define EL_SHOWN    0x02            /* drawn (STAMP_PRIM, not NO_PRIM)  */

extern ph_u8 ipg_n;                         /* the group elements      */
extern ph_u8 ipg_order[MAX_BATTLE_GROUPS];  /* their groups, in order  */
extern ph_u8 ipg_flags[MAX_BATTLE_GROUPS];  /* EL_*, by group          */
/* the place on the view, x and y, in bytes (physics64.h's PH_W) */
extern ph_u8 ipg_xl[MAX_BATTLE_GROUPS], ipg_xh[MAX_BATTLE_GROUPS];
extern ph_u8 ipg_yl[MAX_BATTLE_GROUPS], ipg_yh[MAX_BATTLE_GROUPS];
#define IPG_X(i) PH_W (ipg_xl, ipg_xh, i)
#define IPG_Y(i) PH_W (ipg_yl, ipg_yh, i)

/* DoMissions without the flagship: the reinforcements after a battle
 * (g_sys.enc_race), an element for each group in the system; the
 * flagship's FLIP_WAIT */
void ipg_spawn (void);
/* the tables the groups' pass needs (at entry, before ipg_spawn) */
void ipg_tables (void);
/* the flagship's juggle (its preprocess, before the groups'): every
 * FLIP_WAIT frames the element after it goes to the list's end */
void ipg_flip (void);
/* the groups' pass of the frame (RedrawQueue's PreProcessQueue and
 * PostProcessQueue): each element's ip_group_preprocess in order, the
 * groups that left the system dropped */
void ipg_pass (void);

/* the collisions, once a frame after the pass, at the new places (UQM
 * tests them through the frame): the flagship with the first solid
 * group on its mask (an encounter: g_sys.enc_group, START_ENCOUNTER;
 * 1), then groups on one pixel (the one hit by a moving one stays) */
ph_u8 ipg_collide (void);

/* the flagship's location (getFlagshipLocation: 0 outer, 1 + planet in
 * the inner view; game/ss64.c) */
ph_u8 ss_flagship_loc (void);
/* group g's point on the flagship's mask (game/ss64.c) */
ph_u8 ss_ship_hit (ph_u8 g);

#endif
