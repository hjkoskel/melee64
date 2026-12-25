/*
 *  ss64.h - interplanetary flight (C64FULLUQMPORT.md §7.6): a port of
 *  planets/solarsys.c's flight (InitSolarSys, IP_frame, CheckShipLocation,
 *  CheckIntersect, the zoom, the inner system) and ipdisp.c's flagship
 *  (flag_ship_preprocess), on the systems game/sysgen64.c makes.
 *
 *  UQM's display coordinates are kept: the view is SS_W x SS_H
 *  (SIS_SCREEN_WIDTH, SIS_SCREEN_HEIGHT); the screen (game/ssr64.c)
 *  maps them.  The collisions test UQM's own masks (data/ip64.h), as
 *  DrawablesIntersect does for still images.  The planets do not move
 *  (they do not in UQM): a view is drawn once, the flagship flies over.
 *
 *  Not yet: the IP groups (ipdisp.c's other elements), the autopilot's
 *  message, the menu.
 *
 *  Strict C89.
 */

#ifndef SS64_H
#define SS64_H

#include "sysgen64.h"
#include "data/ip64.h"

#define SS_W 242                    /* SIS_SCREEN_WIDTH                */
#define SS_H 227                    /* SIS_SCREEN_HEIGHT               */
#define DISPLAY_FACTOR ((SS_W >> 1) - 8)
#define DISPLAY_TO_LOC (DISPLAY_FACTOR >> 1)
#define MAX_ZOOM_RADIUS (128 << 6)  /* SCALE_RADIUS (128)              */
#define MIN_ZOOM_RADIUS (MAX_ZOOM_RADIUS >> 3)

#define IP_SHIP_THRUST_INCREMENT 8
#define IP_SHIP_TURN_WAIT 17
#define IP_SHIP_TURN_DECREMENT 2


/* ss_step's input (B64_*: as hyper64's) */
#define SS_LEFT   0x01
#define SS_RIGHT  0x02
#define SS_THRUST 0x04

/* ss_step's events */
#define SE_VIEW   0x01              /* the view changed: draw it anew  */
#define SE_ORBIT  0x02              /* into orbit: g_ss.orbital        */
#define SE_LEAVE  0x04              /* out of the system (END_INTERPLANETARY) */
#define SE_MEET   0x08              /* a group met: START_ENCOUNTER    */

/* a world's image: where (display) and which frame (data/ip64.h) */
typedef struct ss_image
{
    ph_i16 x, y;
    ph_u8 frame;
} ss_image;

typedef struct ss_state
{
    ph_i16 radius;                  /* SunDesc[0].radius: the zoom     */
    ph_i16 sun_x, sun_y;            /* SunDesc[0].location             */
    sys_desc *orbital;              /* pOrbitalDesc (0: none)          */
    ph_u8 inner;                    /* pBaseDesc is MoonDesc           */
    ph_u8 in_orbit;                 /* InOrbit                         */
    ph_u16 wait;                    /* WaitIntersect                   */
    ph_u8 turn_counter, thrust_counter, turn_wait, max_speed;
    ph_u8 facing;                   /* ShipStamp.frame                 */
    ss_image sun;
    ss_image planet[MAX_PLANETS];
    ss_image moon[4];
    ph_u8 temp[MAX_PLANETS];        /* temp_color: 0..4                */
    /* sortPlanetPositions: the drawing order, planet + 1 (0: the sun) */
    ph_u8 order[MAX_PLANETS + 1];
    ph_i16 sr_x, sr_y, sr_w, sr_h;  /* scaleRect                       */
    ph_u8 sys_loc;                  /* the flagship element's sys_loc  */
    ph_u8 nonsolid;                 /* NONSOLID (no group collisions)  */
} ss_state;

extern ss_state g_ss;

/* the view's coordinates (locationToDisplay, displayToLocation) */
void ss_to_display (ph_i16 lx, ph_i16 ly, ph_i16 radius,
        ph_i16 *dx, ph_i16 *dy);
/* locationToDisplay's parts for a radius that is a power of two (all
 * the zoom's): its shift (ss_rshift: 7..10; 0 for another radius:
 * ss_to_display then) and a coordinate, SS_CX or SS_CY + ss_scale (v,
 * shift) */
#define SS_CX (SS_W >> 1)
#define SS_CY (SS_H >> 1)
ph_u8 ss_rshift (ph_i16 radius);
#if defined (__CC65__) && defined (PH_SINE_ASM)
extern ph_u8 ss_shift;              /* (game/scale_c64.s) */
ph_i16 __fastcall__ ss_scale7 (ph_i16 v);
#define ss_scale(v, s) (ss_shift = (s), ss_scale7 (v))
#else
ph_i16 ss_scale (ph_i16 v, ph_u8 s);
#endif
void ss_to_location (ph_i16 dx, ph_i16 dy, ph_i16 radius,
        ph_i16 *lx, ph_i16 *ly);

/* the orbit ellipse's rectangle of a planet (outer) or moon (inner),
 * and of the planet's segment in the inner view (GetPlanetOrbitRect,
 * DrawOrbit's) */
void ss_orbit_rect (const sys_desc *world, ph_i16 *x, ph_i16 *y,
        ph_i16 *w, ph_i16 *h);

/* starcon.c's start of IP (CurrentActivity IN_INTERPLANETARY, the
 * clock's rate) and InitSolarSys: into the system g_uqm.cur_star (from
 * hyperspace when GLOBAL (ShipFacing) is 0, else again where the
 * flagship was: after the ORBIT program, this is EnterPlanetOrbit's
 * end, the system again with the inner view) */
void ss_enter (void);
/* back in the flight after an encounter (SE_MEET; a stub for now: the
 * encounter changes nothing) */
void ss_encounter_end (void);
#if defined (SS_RCHK) && defined (__CC65__)
/* the check's timing of the groups' pass (game/main_solarsys.c) */
void rchk_grp_t0 (void);
void rchk_grp_t1 (ph_u8 n);
void rchk_step_t0 (void);
#endif

/* IP_frame: a frame of flight; SE_* (SE_ORBIT: the world for ORBIT in
 * g_uqm.in_orbit, 1: the planet, 2..: moon + 2) */
ph_u8 ss_step (ph_u8 input);

/* endInterPlanetary: out of the system (after SE_LEAVE); then HYPER
 * (the flagship appears: HYPER_APPEAR) */
void ss_end (void);

/* FreeSolarSys's saveNonOrbitalLocation: before another program runs */
void ss_save (void);
/* the flagship's place for the reentry (ss_save's but the groups) */
void ss_keep (void);
/* an encounter (SE_MEET): its group's ships to npc_built_ship_q, the
 * groups' list saved, the flagship's place kept (UninitSolarSys); 0: no
 * group (the flight goes on: ss_encounter_end) */
ph_u8 ss_meet (void);

/* a checksum of the flight's state (the checks) */
ph_u16 ss_checksum (void);


#endif
