/*
 *  battle64.h - MELEE64 battle simulation.
 *
 *  Reduced port of UQM's battle engine (battle.c, ship.c, collide.c,
 *  gravity.c, weapon.c and the per-race weapon/special code; GPL, see
 *  ../uqm/COPYING).  The rules follow UQM:
 *
 *    - ship_preprocess: energy regeneration every ENERGY_WAIT frames,
 *      turning every TURN_WAIT frames, inertial_thrust every THRUST_WAIT
 *      frames (max speed, gravity-whip, inertialess Arilou)
 *    - ship_postprocess: weapon fires when WEAPON is held, the weapon
 *      counter is 0 and the battery covers WEAPON_ENERGY_COST
 *    - gravity: constant pull of WORLD_TO_VELOCITY(1) inside
 *      GRAVITY_THRESHOLD (255 UQM display px) of the planet
 *    - collide(): UQM impulse exchange with COLLISION_TURN/THRUST_WAIT
 *    - planet impact: damage = hit_points/4 (min 1)
 *
 *  Differences from UQM (documented in melee64port.md):
 *    - fixed, non-zooming 256x200 arena on one screen (UQM: zooming view
 *      over a larger world).  World units are UQM's, so speeds, ranges
 *      and timings are UQM's; the arena is smaller.
 *    - sim runs at 25 Hz (every second PAL frame) vs UQM's 24 Hz
 *    - circle collisions instead of pixel-exact masks
 *    - fleets: ships enter in fleet order instead of being picked
 *
 *  Strict C89.  Integer only.
 */

#ifndef BATTLE64_H
#define BATTLE64_H

#include "physics64.h"
#include "ships64.h"

/* --- arena ---------------------------------------------------------- */
#define B64_ARENA_W     256                 /* display px (32 columns)  */
#define B64_ARENA_H     200                 /* display px (25 rows)     */
#define B64_WORLD_SHIFT 4                   /* display px = world >> 4  */
#define B64_WORLD_W     ((ph_i16) B64_ARENA_W << B64_WORLD_SHIFT) /* 4096 */
#define B64_WORLD_H     ((ph_i16) B64_ARENA_H << B64_WORLD_SHIFT) /* 3200 */
/* UQM display pixels (reduction 0) -> our display pixels */
#define UQM_PX_TO_PX(d) ((d) >> (B64_WORLD_SHIFT - ONE_SHIFT))

/* --- element types ---------------------------------------------------- */
enum
{
    EL_FREE = 0,
    EL_SHIP,
    EL_PLANET,
    EL_ASTEROID,
    EL_WEAPON,
    EL_FIGHTER,
    EL_BLAST          /* small hit spark, no collision */
};

/* element flags */
#define EF_FINITE   0x01    /* life counts down          */
#define EF_HOMING   0x02    /* tracks the enemy ship     */
#define EF_RETURN   0x04    /* fighter heading home      */
#define EF_FADE     0x08    /* damage fades with life (Mycon plasma) */
#define EF_ACCEL    0x10    /* speed grows with age (Human nuke)     */

/* shapes for the soft-sprite renderer */
enum
{
    SH_DOT = 0,       /* 2x2 */
    SH_SMALL,         /* 1x1 */
    SH_BIG,           /* 3x3 */
    SH_PLASMA,        /* ring */
    SH_FIGHTER,
    SH_ASTEROID,
    SH_BLAST
};

typedef struct b64_element
{
    ph_u8  type;
    ph_u8  side;          /* 0/1 owner, 2 = neutral               */
    ph_u8  flags;
    ph_u8  hit_points;
    ph_u8  damage;        /* UQM mass_points of a weapon            */
    ph_u8  mass;
    ph_u8  radius;        /* display px                              */
    ph_u8  angle;         /* 0..63                                   */
    ph_u8  track_wait;    /* homing: frames between turns            */
    ph_u8  track_reset;
    ph_u8  shape;
    ph_u8  color;
    ph_u8  aux;           /* fighter: laser cooldown; asteroid: spin */
    ph_u8  px, py;        /* display position (cache)                */
    ph_u16 life;
    ph_u16 life0;         /* initial life (fade/accel)               */
    ph_i16 x, y;          /* world units                             */
    ph_i16 speed;         /* homing speed, world units               */
    ph_velocity vel;
} b64_element;

#define B64_MAX_ELEMENTS 32
/* asteroid rotation frames (must match data/gfx64.h, checked there) */
#define B64_ASTEROID_FRAMES 21
#define B64_MAX_FLEET    14     /* MAX_SHIPS_PER_SIDE (SuperMelee's
                                 * menu: MENU_MAX_FLEET)              */

/* ship status flags (UQM cur_status_flags) */
#define SS_LEFT        0x01
#define SS_RIGHT       0x02
#define SS_THRUST      0x04
#define SS_WEAPON      0x08
#define SS_SPECIAL     0x10
#define SS_AT_MAX      0x20
#define SS_BEYOND_MAX  0x40
#define SS_IN_GRAVITY  0x80

/* battle input flags (= SS_LEFT..SS_SPECIAL) */
#define B64_LEFT    SS_LEFT
#define B64_RIGHT   SS_RIGHT
#define B64_THRUST  SS_THRUST
#define B64_WEAPON  SS_WEAPON
#define B64_SPECIAL SS_SPECIAL

typedef struct b64_ship
{
    const b64_ship_desc *d;
    ph_u8 type;             /* index into ships64 table            */
    ph_u8 elem;             /* element slot (valid while active)   */
    ph_u8 active;           /* 1 = ship in play                    */
    ph_u8 crew, energy;
    ph_u8 facing;           /* 0..15                               */
    ph_u8 status;           /* SS_* (input + speed state)          */
    ph_u8 prev_input;
    ph_u8 energy_counter, weapon_counter, special_counter;
    ph_u8 turn_wait, thrust_wait;
    ph_u8 shield;           /* Yehat shield frames left            */
    ph_u8 cloaked;          /* Ilwrath                             */
    ph_u8 glory;            /* Shofixti presses so far             */
    ph_u8 hyper;            /* Arilou: frames in hyperspace        */
    ph_u8 boom;             /* explosion frames left after death   */
    ph_u8 respawn;          /* frames until next ship enters        */
    ph_u8 flee;             /* frames left running away (b64_flee)  */
    ph_u8 fleet_count;      /* (the ships: b64_fleet_type[side])        */
    ph_u8 fleet_next;       /* index of next ship to enter         */
    ph_u8 cur;              /* index of the ship in play           */
    /* an endless fleet (UQM FleetIsInfinite: b64_fleet_type[side][0] again
     * and again, crewed to the full) */
    ph_u8 infinite;
} b64_ship;

/* the campaign's parts of the battle (b64_pick, b64_flee, the crews
 * carried in and out, endless fleets): the host's builds and UQM64's
 * BATTLE (UQM_CAMP), not SuperMelee's on the C64 (its disk is full) */
#if !defined(__CC65__) || defined(UQM_CAMP)
#define B64_CAMPAIGN
#endif

/* the ships' warp in and out (UQM ship_transition): a ship entering is
 * intangible and unseen for WARP_LIFE frames (HYPERJUMP_LIFE) while its
 * shadow comes in from behind (the render), and a ship running away
 * leaves the same way after its colour cycle (flee_tick).  b64_ship.hyper
 * then holds HYPER_WARP (| HYPER_OUT) and the frames left.  UQM64's
 * BATTLE (UQM_CAMP), SuperMelee's on disk 2 (battle_u, UQM_WARP) and the
 * host's test_camp; not MELEE64's (the same as before, as is
 * game_main_host, vice-bench's reference) */
#if defined(UQM_CAMP) || defined(UQM_WARP)
#define B64_WARP
#endif
#define HYPER_WARP  0x80
#define HYPER_OUT   0x40
#define WARP_LIFE   15
#define WARP_STEP   160             /* world units: DISPLAY_TO_WORLD (40) */

/* each side's ships (b64_ship.fleet_*), and their crews as they enter
 * (0: the ship's max_crew) and after they left (0: destroyed; a
 * campaign's, game64.c); apart from g_battle, which has no room */
extern ph_u8 b64_fleet_type[2][B64_MAX_FLEET];
#ifdef B64_CAMPAIGN
extern ph_u8 b64_fleet_crew[2][B64_MAX_FLEET];
#endif

/* one-frame laser lines (for the renderer) */
typedef struct b64_line
{
    ph_u8 x0, y0, x1, y1, color;
} b64_line;
#define B64_MAX_LINES 6

/* sound events raised during a step (for sound64) */
#define SFX_FIRE0    0x01
#define SFX_FIRE1    0x02
#define SFX_HIT      0x04
#define SFX_BOOM     0x08
#define SFX_SPECIAL  0x10
#define SFX_DIE0     0x20      /* side 0's ship destroyed (x2: side 1) */
#define SFX_SPEC1    0x80      /* with SFX_SPECIAL: side 1's special */

/* per side state outside UQM's ship struct: the race code's (race64.h) */
#define B64_XS_REGS 10
typedef struct b64_xship
{
    ph_u8 form;             /* 1: second form (sprites, race64.h)   */
    ph_u8 confuse;          /* Melnorme confusion: frames / 2 left  */
    ph_u8 confuse_dir;      /*   the forced turn, B64_LEFT / RIGHT   */
    ph_u8 r[B64_XS_REGS];   /* race code state                     */
} b64_xship;

typedef struct b64_battle
{
    b64_element el[B64_MAX_ELEMENTS];
    b64_ship    ship[2];
    b64_line    line[B64_MAX_LINES];
    ph_u8       num_lines;
    ph_u8       sfx;
    ph_u8       winner;       /* 0/1 winner, 2 = draw, 0xFF = running */
    ph_u8       planet;       /* element slot of the planet           */
    ph_u16      frame;
    ph_u16      seed;
    /* (after the fields the asm uses at fixed offsets) */
    b64_ship_desc sd[2];      /* ship[s].d points here: a copy of the
                               * ship table row the race code may change
                               * (VUX limpets, Mmrnmhrm form)          */
    b64_xship   xs[2];
    ph_u8       flags;        /* B64_F_* (0: SuperMelee's arena)      */
} b64_battle;

/* b64_battle.flags */
#define B64_F_NO_ARENA 0x01   /* no planet's pull, no asteroids (UQM
                               * free_gravity_well: the Sa-Matra's
                               * battle, races/samatra.c) */
#define B64_F_BOMB     0x02   /* the campaign's flagship carries the
                               * Chmmr's bomb (UQM BOMB_CARRIER as it
                               * enters: campovl64.c) */

extern b64_battle g_battle;

/* collision candidate list of the last step (battle64.c, move_c64.s):
 * element index, type, side, display x/y, radius; c_n entries */
extern ph_u8 c_n, c_el[], c_t[], c_s[], c_x[], c_y[], c_r[];

/* &b->el[i] / &b->ship[s] without a multiply: cc65 computes i * sizeof
 * (42-byte elements) with a slow runtime multiply on every access. */
extern const ph_u16 b64_el_off[B64_MAX_ELEMENTS];
#define B64_EL(b, i) \
    ((b64_element *) ((char *) (b)->el + b64_el_off[(ph_u8) (i)]))
#define B64_SHIP(b, s) ((s) ? (b64_ship *) &(b)->ship[1] \
                            : (b64_ship *) &(b)->ship[0])
/* &g_battle.xs[s], &g_battle.sd[s] (cc65: xs[s] would multiply s by
 * the size in the runtime) */
#define B64_XS(s) ((s) ? &g_battle.xs[1] : &g_battle.xs[0])
#define B64_SD(s) ((s) ? &g_battle.sd[1] : &g_battle.sd[0])

/* Profiling hooks (C64 perf build only): perf_mark(n) charges the cycles
 * since the previous mark to phase n.  (MELEE64_FPS: the benchmark without
 * them, ~4% of the time: the frame rate of the release build) */
#if defined(MELEE64_PERF) && defined(__CC65__) && !defined(MELEE64_FPS)
void __fastcall__ perf_mark (unsigned char phase);   /* perf_c64.s */
#define B64_PERF(n) perf_mark (n)
#else
#define B64_PERF(n) ((void) 0)
#endif
#if defined(MELEE64_PERF) && defined(__CC65__)
void perf_clock (void);                             /* game64.c */
#endif

/* Set up an arena (planet + asteroids) and the two fleets. */
void b64_init (b64_battle *b, ph_u16 seed,
        const ph_u8 *fleet0, ph_u8 n0, const ph_u8 *fleet1, ph_u8 n1);
/* b64_init in its three parts, for a campaign's battle (game64.c): the
 * arena; a side's fleet (then b64_fleet_crew, infinite); the first
 * ships in */
void b64_setup (b64_battle *b, ph_u16 seed);
void b64_fleet (b64_battle *b, ph_u8 side, const ph_u8 *fleet, ph_u8 n);
void b64_begin (b64_battle *b);
/* called as a ship is to enter (side has one left): it may put the one
 * it wants at b64_fleet_type[side][fleet_next] (UQM's pick,
 * GetEncounterStarShip);
 * NULL: the fleet's order */
#ifdef B64_CAMPAIGN
extern void (*b64_pick) (ph_u8 side);
/* UQM DoRunAway: side's ship takes no more orders and, unless destroyed
 * first, warps out after FLEE_FRAMES with its crew (b64_fleet_crew) */
#define FLEE_FRAMES 131             /* flee_preprocess's colour cycle   */
void b64_flee (ph_u8 side);
#endif

/* One simulation frame.  input[side] = B64_* flags (AI sides ignore it
 * when b64_ai_side() says so - the caller merges AI input). */
void b64_step (b64_battle *b, const ph_u8 input[2]);
/* 16-bit checksum of the simulation state (portable: field by field),
 * to check that the C64 build simulates exactly like the host build */
ph_u16 b64_checksum (const b64_battle *b);  /* (C64: MELEE64_PERF) */

ph_u16 b64_rand (b64_battle *b);

/* helpers shared with ai64/weapons64 */
ph_i16 b64_wrap_dx (ph_i16 dx);
ph_i16 b64_wrap_dy (ph_i16 dy);
/* wrapped world delta t - a into b64_ddx / b64_ddy, and its length in UQM
 * px as the octagonal estimate max + min / 2 (within ~12%, no sqrt) */
ph_u16 b64_dist (const b64_element *a, const b64_element *t);
extern ph_i16 b64_ddx, b64_ddy;
/* distance in display px (octagonal estimate) from (b64_thr_x, b64_thr_y)
 * to the nearest weapon or fighter of the other side in the candidate
 * list (c_*); 0xFF for none */
ph_u8 b64_threat (ph_u8 side);
extern ph_u8 b64_thr_x, b64_thr_y;
/* indices of the g_battle elements weapons64_preprocess works on
 * (fighters; weapons that home, fade or accelerate) */
void b64_wp_list (void);
extern ph_u8 b64_wp_idx[B64_MAX_ELEMENTS], b64_wp_n;
b64_element *b64_alloc (b64_battle *b);
void b64_place (b64_element *e, ph_i16 x, ph_i16 y);
/* a random place away from the planet (new ships, Arilou, Pkunk) */
void b64_random_free_spot (b64_battle *b, ph_i16 *px, ph_i16 *py);
/* one ph_velocity_get_next step of e's own velocity, placed */
void b64_push_apart (b64_element *e);
/* UQM CalculateGravity on g_battle */
void b64_gravity (void);
/* all elements in play lie below b64_el_top (see b64_alloc) */
extern ph_u8 b64_el_top;
void b64_el_top_set (ph_u8 top);
int  b64_damage_ship (b64_battle *b, int side, ph_u8 damage);
b64_element *b64_ship_element (b64_battle *b, int side);

/* fleet bookkeeping for the HUD */
int b64_ships_remaining (const b64_battle *b, int side);

#endif /* BATTLE64_H */
