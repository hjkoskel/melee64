/*
 *  hyper64.h - hyperspace and QuasiSpace (C64FULLUQMPORT.md §7.3, §7.4):
 *  the flagship's flight, fuel, the stars it may enter, the QuasiSpace
 *  portals and the encounter globes.
 *
 *  A port of UQM's hyper.c with the parts of sis_ship.c (the flagship in
 *  hyperspace), ship.c (turning, inertial_thrust), process.c (the view
 *  that follows the flagship, MoveSIS) and starcon.c (the battle frame
 *  callback) that hyperspace runs through (GPL, see ../uqm/COPYING).
 *  UQM runs hyperspace as a battle of one ship whose other elements
 *  (stars, portals, globes) are made anew every frame; here the frame
 *  is hy_step () and those elements are small tables.
 *
 *  Deterministic and integer only: the host and the C64 compute the
 *  same (hy_checksum).  Nothing here draws: hyrender64.c shows the
 *  state, and visual-only things (the starfield, the twinkles) are its
 *  own.
 *
 *  Differences from UQM:
 *    - collisions: a star, a globe or a portal is touched when its
 *      centre pixel is in the flagship's mask (UQM: the 1-pixel stamp of
 *      ambient frame 96 against the frame's mask, as here), with the
 *      mask's rows as spans (data/hyper64.h) and at the frame's end
 *      point (UQM sweeps from start to end).  A current star's glow and
 *      an open portal's image (UQM: the whole image) are circles.
 *    - the encounter globes' element state (their velocity, the
 *      vortex) is not kept when the program is left for the starmap;
 *      UQM keeps it, as its menu runs inside the battle loop.  They are
 *      made again the way UQM makes them after an encounter.
 *    - the starfield and the ambient twinkles use a random generator of
 *      their own (UQM's TFB_Random serves them and the encounters alike).
 *
 *  Strict C89.
 */

#ifndef HYPER64_H
#define HYPER64_H

#include "gstate64.h"
#include "battle64.h"               /* SS_* status flags, B64_* input */

/* --- hyper.h --------------------------------------------------------- */
#define NUM_RADAR_SCREENS 12
#define UNIT_SCREEN_WIDTH 63
#define UNIT_SCREEN_HEIGHT 50
#define RADAR_SCAN_WIDTH  (UNIT_SCREEN_WIDTH * NUM_RADAR_SCREENS)   /* 756 */
#define RADAR_SCAN_HEIGHT (UNIT_SCREEN_HEIGHT * NUM_RADAR_SCREENS)  /* 600 */
#define RADAR_WIDTH  56
#define RADAR_HEIGHT 53
#define XOFFS ((RADAR_SCAN_WIDTH + (UNIT_SCREEN_WIDTH << 2)) >> 1)   /* 504 */
#define YOFFS ((RADAR_SCAN_HEIGHT + (UNIT_SCREEN_HEIGHT << 2)) >> 1) /* 400 */
#define ARILOU_SPACE_X 438
#define ARILOU_SPACE_Y 6372
#define QUASI_SPACE_X 5000
#define QUASI_SPACE_Y 5000
#define ARILOU_HOME_X (QUASI_SPACE_X + ((RADAR_SCAN_WIDTH >> 1) * 3))
#define ARILOU_HOME_Y (QUASI_SPACE_Y + ((RADAR_SCAN_HEIGHT >> 1) * 3))
#define SOL_X 1752
#define SOL_Y 1450

/* the hyperstars frames (nav/hyperstars.ani): a star is type * 6 +
 * colour; the portal grows through 18..22; a globe's vortex is 23..31,
 * 31 the whole globe.  QuasiSpace (nav/quasispace.ani): its portal
 * grows through 0..4; 4 is a portal to hyperspace, 5 the Arilou world. */
#define HY_PORTAL_FRAME 18
#define HY_GLOBE_FRAME  31
#define NUM_VORTEX_TRANSITIONS 9
#define VORTEX_WAIT 1
#define ENCOUNTER_TRACK_WAIT 3

/* --- the flagship ------------------------------------------------------ */

/* its frames (ships/flagship/hyperspace.ani): 16 facings, then the
 * shrinking into a star or a globe (16..33) */
#define HY_SHIP_FRAMES 34
#define HY_FACINGS 16

/* hy_ship.mode */
#define HM_FLY    0                 /* ship_preprocess                    */
#define HM_APPEAR 1                 /* hyper_transition (APPEARING)        */
#define HM_LEAVE  2                 /* unhyper_transition                  */
#define HM_GONE   3                 /* it has left (NO_PRIM)               */

/* why it leaves (TRANSITION_TYPE) */
#define HT_ENCOUNTER 0
#define HT_INTERPLANETARY 1
#define HT_ARILOU 2

typedef struct hy_ship
{
    ph_u8 mode;
    ph_u8 leave;                    /* HT_*: turn_wait in UQM              */
    ph_u8 facing;                   /* StarShipPtr->ShipFacing             */
    ph_u8 frame;                    /* the image frame, 0..33              */
    ph_u8 status;                   /* cur_status_flags (SS_*)             */
    ph_u8 input;                    /* ship_input_state                    */
    ph_u8 turn_wait, thrust_wait;
    ph_u8 special_counter;
    ph_u8 nonsolid, defy;           /* NONSOLID, DEFY_PHYSICS              */
    ph_u8 appearing;                /* APPEARING (the first frame)         */
    ph_i16 rx, ry;                  /* its place - the view's centre,
                                     * logical (0..3: what DISPLAY_ALIGN
                                     * left)                               */
    ph_velocity vel;
    /* characteristics (init_sis, InitDriveSlots, InitJetSlots) */
    ph_u8 max_thrust, thrust_inc, c_turn_wait, c_thrust_wait;
} hy_ship;

/* --- the elements made each frame ------------------------------------ */

/* hy_obj.kind */
#define HO_STAR   0
#define HO_PORTAL 1

/* a star or a portal near enough to touch (SeedUniverse) */
#define HY_MAX_OBJ 8
typedef struct hy_obj
{
    ph_u8 kind;
    ph_u8 frame;                    /* in hyperstars / quasispace          */
    ph_u16 star;                    /* CUR_* of a star                     */
    ph_i16 ux, uy;                  /* universe                            */
    ph_i32 lx, ly;                  /* logical                             */
    ph_u8 whole;                    /* collides with its whole image: the
                                     * current star (hyper_death), an open
                                     * portal (arilou_space_death)         */
    ph_u8 hit;                      /* collided this frame (DEFY_PHYSICS) */
} hy_obj;

/* the element of an encounter (g_uqm.enc[i]; UQM's hElement) */
typedef struct hy_globe
{
    ph_u8 alive;                    /* hElement != 0                       */
    ph_u8 frame;                    /* 23..31                              */
    ph_u8 death;                    /* death_func = encounter_transition   */
    ph_u8 hit_points;               /* 1: the vortex closes                */
    ph_u8 turn_wait, thrust_wait;
    ph_u8 life_span;
    ph_u8 nonsolid;
    ph_u8 shown;                    /* STAMP_PRIM (else NO_PRIM)           */
    ph_u8 target;                   /* hTarget: it hit the flagship        */
    ph_velocity vel;
} hy_globe;

/* the stars on the radar (FindStar over XOFFS, YOFFS) */
#define HY_MAX_RADAR 32              /* the star map has 20 at most */

/* --- the state --------------------------------------------------------- */

typedef struct hy_state
{
    hy_ship ship;
    hy_obj obj[HY_MAX_OBJ];
    ph_u8 n_obj;
    hy_globe globe[MAX_ENCOUNTERS]; /* parallel to g_uqm.enc              */
    /* the radar's stars: indices into star_table / quasi_table */
    ph_u16 radar[HY_MAX_RADAR];
    ph_u8 n_radar;
    /* the current star's element of the last frame: there, and hit */
    ph_u8 cur_was, cur_hit;
    /* the same for an open portal (arilou_space_death) */
    ph_u8 portal_was, portal_hit;
    /* the universe position (SeedUniverse's), and the frame's events */
    ph_i16 ux, uy;
    ph_u16 frame;
    ph_u8 events;                   /* HE_*                                */
    ph_u8 left_to;                  /* HT_* when HE_LEFT                   */
    /* the ship's move this frame (logical; the starfield's) */
    ph_i16 move_x, move_y;
} hy_state;

extern hy_state g_hy;

/* hy_step's events */
#define HE_MENU    0x01             /* fire: the hyperspace menu          */
#define HE_LEFT    0x02             /* the flagship has gone (left_to)    */
#define HE_COORDS  0x04             /* the universe position changed      */
#define HE_FUEL    0x08             /* the fuel changed                   */
#define HE_DAY     0x10             /* a day passed                       */

/* Enter hyperspace or QuasiSpace from g_uqm (LoadHyperspace, BuildSIS,
 * the flagship's spawn): per g_uqm.hyper_entry, the flagship appears or
 * flies on as it was. */
void hy_enter (void);

/* One frame (DoBattle with on_battle_frame): input = B64_LEFT, RIGHT,
 * THRUST, WEAPON (fire: the menu).  Returns g_hy.events.  Not called
 * once the flagship has gone (HE_LEFT). */
ph_u8 hy_step (ph_u8 input);

/* Back to hyperspace after the flagship has gone (HE_LEFT), while the
 * programs of the later phases are stubs: an encounter ends in peace
 * (all its ships stay, hy_encounter_done), a solar system is left at
 * once (its star current, CurStarDescPtr found as ExploreSolarSys
 * does); then the flagship appears (hy_enter).  Returns the star of a
 * system (CUR_*), else CUR_NONE. */
ph_u16 hy_return (void);

/* Keep the flagship in g_uqm before the program is left for the
 * hyperspace menu (fire: HE_MENU); hy_enter with HYPER_RESUME takes it
 * back. */
void hy_save (void);

/* A 16-bit checksum of the simulation: g_hy and the game state. */
ph_u16 hy_checksum (void);

/* HY_PROF (C64, the check build): the cycles of the frame's parts, in
 * g_hy_parts[] (main_hyper.c; tools/vicehy.sh prints them): PROF_START,
 * then PROF_LAP (i) after part i */
#ifdef HY_PROF
void hy_lap (unsigned char i);     /* i == 0xFF: the start */
#define PROF_START() hy_lap (0xFF)
#define PROF_LAP(i) hy_lap (i)
#else
#define PROF_START() ((void) 0)
#define PROF_LAP(i) ((void) 0)
#endif

/* The star (CUR_*) at universe x, y within xb, yb (UQM's FindStar, which
 * returns the first in y order), CUR_NONE if none. */
ph_u16 hy_find_star (ph_i16 x, ph_i16 y, ph_i16 xb, ph_i16 yb);

/* a star's coordinates and type (CUR_*) */
void hy_star_at (ph_u16 cur, ph_i16 *x, ph_i16 *y, ph_u8 *type);

/* the screen offset of logical lx, ly from the flagship (display px) */
ph_i16 hy_screen_dx (ph_i32 lx);
ph_i16 hy_screen_dy (ph_i32 ly);

/* What a finished encounter does to it (comm.c, the peaceful end): its
 * ships stay, it forms again and is gone (ONE_SHOT).  i: the encounter
 * the flagship hit, at the queue's head. */
void hy_encounter_done (ph_u8 survivors, ph_u8 fought);

#endif /* HYPER64_H */
