/*
 *  lander64.h - the lander on a world's surface (C64FULLUQMPORT.md §7.8):
 *  UQM's planets/lander.c, its rules without its drawing (game/lander64.c),
 *  the same on the host and the C64.  The LANDER program shows it
 *  (game/lnddraw64.h); test_lander.c plays it.
 *
 *  A step is one of UQM's frames (PLANET_SIDE_RATE, 35 a second):
 *  DoPlanetSide and ScrollPlanetSide's rules (BuildObjectList, the
 *  creatures' and the disasters' processes, CheckObjectCollision), and
 *  PlanetSide's sequence around them (the warm-up, the landing's wait
 *  and descent, the take-off, the explosion's wait).  The random numbers
 *  are UQM's, called where UQM calls them.
 *
 *  Differences (C64FULLUQMPORT.md §10):
 *  - collisions are the sprites' pixels (DrawablesIntersect's masks,
 *    at the C64's frames), but boxes for a lava spot, a creature too big
 *    for a sprite (halved) and the nodes (their dots, as drawn);
 *  - the mineral and energy nodes stay out of the element list (they
 *    have no process that draws a random number; drawn as characters);
 *  - the special worlds' pickups (game/lndpick64.c) queue their reports
 *    for COMM to show after the landing (UQM: at once, on the surface);
 *  - at most LND_MAX_OBJ elements (UQM's pool is larger): a disaster
 *    that finds none is left out, as UQM's AllocElement failing.
 *
 *  Strict C89.
 */

#ifndef LANDER64_H
#define LANDER64_H

#include "physics64.h"
#include "data/plan64.h"

#define MAG_SHIFT 2
#define LND_W ((ph_i16) MAP_WIDTH << MAG_SHIFT)     /* 968 */
#define LND_H ((ph_i16) MAP_HEIGHT << MAG_SHIFT)    /* 300 */
#define SURFACE_WIDTH  242          /* UQM's view of the surface       */
#define SURFACE_HEIGHT 147
#define MAX_SCROUNGED  50

/* lander.c's disasters and sounds (planets.h) */
#define BIOLOGICAL_DISASTER 0
#define EARTHQUAKE_DISASTER 1
#define LIGHTNING_DISASTER  2
#define LAVASPOT_DISASTER   3
#define LANDER_INJURED      4

/* --- the world (ORBIT's hand-over, game/lndho64.h) ------------------- */

/* a node (game/side64.h's): its scan << 5 | number, where (map cells),
 * the element or the creature, the deposit's size (LOBYTE (density))
 * and amount (HIBYTE), or a creature's frame (the random number
 * generateBioNode drew: amount & 3) */
typedef struct lnd_node
{
    ph_u8 scan_n;
    ph_u8 x, y;
    ph_u8 type;
    ph_u8 size;
    ph_u8 amount;
} lnd_node;
#define LND_SCAN(n) ((ph_u8) ((n)->scan_n >> 5))
#define LND_NUM(n)  ((ph_u8) ((n)->scan_n & 31))

#define LND_MAX_NODES (NUM_SCAN_TYPES * 32)

typedef struct lnd_world
{
    ph_u8 type;                     /* data_index & ~PLANET_SHIELDED  */
    ph_u32 seed;                    /* its rand_seed (game/topo64.h)  */
    ph_u8 tectonics, weather;       /* PlanetInfo's (0..7)            */
    ph_i16 temperature;             /* SurfaceTemperature             */
    ph_i16 land_x, land_y;          /* the spot picked (lander units) */
    ph_u16 free_space;              /* the storage bays' room         */
    ph_u8 planet, moon;             /* its matchWorld (moon:          */
                                    /* MATCH_PLANET: the planet)      */
    ph_u8 disc, disc_index;         /* its DiscoveryString (DISC_*),  */
    ph_u8 disc_n;                   /* its strings (disc_count)       */
    ph_u8 n_nodes;
    lnd_node node[LND_MAX_NODES];
} lnd_world;

/* ORBIT's hand-over to the LANDER program (main_orbit.c, main_lander.c),
 * at LND_HO_AT: ORBIT's bitmap's RAM, free once it is off; LANDER takes
 * it before its sprites come there.  The world's ids (g_uqm.cur_star,
 * ip_planet, in_orbit) and the nodes taken before (g_sys.retrieved):
 * LANDER keeps them and the ones it takes in g_uqm's record (taken_*) */
typedef struct lnd_ho
{
    ph_u8 magic[2];                 /* LND_HO_MAGIC0, 1               */
    ph_u16 star;
    ph_u8 planet, orbit;
    ph_u32 taken[NUM_SCAN_TYPES];
    lnd_world w;
} lnd_ho;
#define LND_HO_AT 0xE000u
#define LND_HO_MAGIC0 0x4C          /* ASCII "LH" (not cc65's 'L', a  */
#define LND_HO_MAGIC1 0x48          /* PETSCII one)                   */

/* --- the elements ---------------------------------------------------- */

#define LK_LIFE      1              /* a creature (a biological node) */
#define LK_SHOT      2
#define LK_QUAKE     3
#define LK_LAVA      4
#define LK_LIGHTNING 5
#define LK_EXPLOSION 6

#define LF_FINITE    0x01           /* FINITE_LIFE                    */
#define LF_GONE      0x02           /* DISAPPEARING                   */
#define LF_AWARE     0x04           /* CREATURE_AWARE                 */
#define LF_HARM      0x08           /* lightning: LIGHTNING_DISASTER  */

typedef struct lnd_obj
{
    ph_u8 kind, flags;
    ph_u8 next;                     /* the list (LND_NONE: the end)   */
    ph_i16 x, y;                    /* next.location                  */
    ph_velocity vel;
    ph_u8 life_span;
    ph_u8 turn_wait;                /* lo: the wait, hi: its reload   */
    ph_u8 thrust_wait;
    ph_u8 hit_points;
    ph_u8 mass;                     /* mass_points: the creature type, */
                                    /* a canned one's value           */
    ph_u8 facing;
    ph_u8 frame;                    /* its frame in its animation     */
    ph_u8 flash;                    /* a stunned creature's white
                                     * flash (STAMPFILL): steps left  */
    ph_u8 node;                     /* a creature's node (world.node) */
    ph_u8 type;                     /* a creature's type (as it came) */
} lnd_obj;

#define LND_MAX_OBJ 96
#define LND_NONE    0xFF

/* --- the state ------------------------------------------------------- */

#define LND_REPORTS  4             /* a landing's reports, at most   */

/* the phases of PlanetSide */
#define LP_LANDING   0              /* the wait and the descent       */
#define LP_PLAY      1
#define LP_DYING     2              /* crew gone: the explosion       */
#define LP_TAKEOFF   3
#define LP_DONE      4

/* the input (a step's keys) */
#define LI_LEFT   0x01
#define LI_RIGHT  0x02
#define LI_UP     0x04              /* thrust                         */
#define LI_FIRE   0x08
#define LI_LEAVE  0x10              /* KEY_ESCAPE / KEY_SPECIAL       */

/* the events of a step, for the sounds and the messages */
#define LE_HIT      0x01            /* a creature stunned (LANDER_HITS) */
#define LE_CANNED   0x02            /* LIFEFORM_CANNED                */
#define LE_PICKUP   0x04            /* LANDER_PICKUP (lnd.picked)     */
#define LE_FULL     0x08            /* LANDER_FULL                    */
#define LE_HURT     0x10            /* LANDER_INJURED (a crew lost)   */
#define LE_SHOOTS   0x20
#define LE_QUAKE    0x40            /* a quake's 13th frame           */
#define LE_LIGHT    0x80            /* lightning or lava's sound      */

typedef struct lnd_state
{
    ph_u8 phase, phase_step;        /* (the landing's and take-off's  */
                                    /* frames)                        */
    ph_i16 x, y;                    /* curLanderLoc                   */
    ph_i16 offset;                  /* the landing offset (0: down)   */
    ph_u8 facing;                   /* LanderFrame[0]'s index         */
    ph_velocity vel;                /* GLOBAL (velocity)              */
    ph_u8 crew;                     /* crew_left                      */
    ph_u8 shield_hit, damage;       /* shieldHit, damage_index        */
    ph_u8 explosion;                /* explosion_index                */
    ph_u8 turn_wait, weapon_wait;
    ph_u8 kill_crew;                /* lander_flags & KILL_CREW       */
    ph_u8 in_transit;
    /* PLANETSIDE_DESC */
    ph_u16 element_level, max_element_level, bio_level;
    ph_u16 element_amounts[8];      /* by NUM_ELEMENT_CATEGORIES      */
    ph_u8 tectonics_chance, weather_chance, fire_chance;
    /* the lander's improvements (game state) */
    ph_u8 shields, speed_up, cargo_up, shot_up;
    /* the nodes taken (setNodeRetrieved), by scan */
    ph_u32 taken[NUM_SCAN_TYPES];
    ph_u8 node_gone[LND_MAX_NODES]; /* 1: taken (or shot)              */
    /* the step's events, the node last picked up (the message) and how
     * much of it */
    ph_u8 events;
    ph_u8 picked, picked_n;
    /* the reports to give (lndpick64.c): DISC_*, the string */
    ph_u8 rep_n, rep_disc[LND_REPORTS], rep_index[LND_REPORTS];
    ph_u8 steps;                    /* (a counter, for the checks)    */
} lnd_state;

extern lnd_state lnd;
extern lnd_world lnd_w;
extern lnd_obj lnd_obj_pool[LND_MAX_OBJ];
/* element i: &lnd_obj_pool[i] (on the C64 without cc65's multiply by
 * its 34 bytes: game/lnd_c64.s) */
#ifdef __CC65__
lnd_obj *__fastcall__ lnd_at (ph_u8 i);
void lnd_at_init (void);            /* (its table: list_init) */
#define LND_AT(i) lnd_at (i)
#else
#define LND_AT(i) (&lnd_obj_pool[i])
#endif
extern ph_u8 lnd_head;              /* the element list               */

/* the lander from lnd_w (filled by the caller): PlanetSide up to the
 * landing (the facing, the warm-up: crew from g_uqm, the jitter); the
 * creatures in the list */
void lnd_start (void);
/* a step: 1 while it goes on, 0 when PlanetSide is over (lnd.phase
 * LP_DONE: the crew back, or lost) */
ph_u8 lnd_step (ph_u8 input);
/* PlanetSide's end: the crew and the cargo into g_uqm, a lander lost */
void lnd_finish (void);

/* the frame counts the rules use (the animations') */
#define LND_LIFE_FRAMES      4
#define LND_CAN_FRAMES       4
#define LND_QUAKE_FRAMES     23
#define LND_LAVA_FRAMES      13
#define LND_LIGHT_FRAMES     17
#define LND_LANDER_FRAMES    60     /* lander.ani: the explosion's    */
#define LND_EXPL_FRAME       46

/* DeltaLanderCrew (-1, which) */
void lnd_crew_hurt (ph_u8 which);
/* the generators' pickupEnergy, pickupLife for node k (lndpick64.c):
 * 1 if it is taken (the node goes) */
ph_u8 lnd_pick_energy (ph_u8 k);
ph_u8 lnd_pick_life (ph_u8 k);
/* the world's energy nodes' symbol (data/finds64.h LND_FIND_*) */
ph_u8 lnd_find_sym (void);

/* lander-relative x of a point (wrapped: -LND_W/2 .. LND_W/2 - 1; the
 * C64's: game/lnd_c64.s) */
#ifdef __CC65__
ph_i16 __fastcall__ lnd_rel_x (ph_i16 x);
#else
ph_i16 lnd_rel_x (ph_i16 x);
#endif

/* the state summed, for the checks */
ph_u16 lnd_checksum (void);

#endif
