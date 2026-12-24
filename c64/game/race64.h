/*
 *  race64.h - race code: every ship's weapon, special and the rest of
 *  its own behaviour (ships64.h).
 *
 *  Each race is one C file in game/races/ that fills a b64_race_ops
 *  table of hooks, standing in for UQM's per-race functions
 *  (../uqm/src/uqm/ships/<race>/<race>.c: preprocess, postprocess,
 *  init_weapon, collision, intelligence; GPL).  Any hook may be NULL.
 *
 *  Host build: all races are linked in (race64.c g_race_tab).
 *  C64 build: each race is linked on its own, twice: for code slot 0
 *  ($E000) and slot 1 ($EBC0), files R<nn>A / R<nn>B on the disk.  The
 *  ops table is the first thing in the slot.  The two ships in play
 *  each use one slot, with their sprites (race64.c, melee64port.md
 *  section 11).  So race code
 *    - keeps its state in the battle (b64_battle.xs[side].r[], element
 *      fields), never in static variables, since it runs for both sides
 *      and for the host and C64 builds alike (bit-exact checks);
 *    - marks its own elements EF_RACE: they get the tick and hit hooks
 *      of their side's race, and are removed when that side's ship has
 *      finished exploding (the slot may then get another race).
 *
 *  Strict C89.
 */

#ifndef RACE64_H
#define RACE64_H

#include "battle64.h"
#include "render64.h"           /* C_* colours */

#include <stddef.h>

typedef struct b64_race_ops
{
    /* second form's 16 sprite facings (Androsynth Blazer, Mmrnmhrm
     * Y-Wing), shown while xs[side].form is 1; NULL if none.  On the
     * C64 they lie at RACE_ALT_OFFSET in the slot. */
    const ph_u8 *alt;
    /* ship enters (after the generic set-up) */
    void  (*enter) (ph_u8 side);
    /* before the ship's turn / thrust / energy (ship_preprocess); gets
     * and returns the input flags */
    ph_u8 (*pre) (ph_u8 side, ph_u8 input);
    /* primary weapon: the generic rule called it (button held, counter 0,
     * energy >= cost); 1 = fired (pays the energy) */
    ph_u8 (*fire) (ph_u8 side);
    /* special, same rule; wp_pressed = newly pressed.  1 = used */
    ph_u8 (*special) (ph_u8 side);
    /* after the weapons (ship_postprocess) */
    void  (*post) (ph_u8 side);
    /* every frame, per EF_RACE element of this side (offset 12: the
     * C64's wp_race in math_c64.s jumps to it) */
    void  (*tick) (b64_element *e);
    /* EF_RACE element w touches t; 1 = handled (no generic hit) */
    ph_u8 (*hit) (b64_element *w, b64_element *t);
    /* the ship takes damage: returns the damage to apply */
    ph_u8 (*damage) (ph_u8 side, ph_u8 dmg);
    /* the ship would die: 1 = it doesn't (Pkunk rebirth) */
    ph_u8 (*dying) (ph_u8 side);
    /* computer player: gets and returns the input (ai64 globals) */
    ph_u8 (*ai) (ph_u8 side, ph_u8 input);
    /* victory ditty (music64.h; data/music/dittyNN.h), NULL if none */
    const unsigned char *ditty;
    /* extra drawing, after the shots and lines of the frame (UQM's
     * images that the port has no element for): reads the battle,
     * never changes it.  NULL if none.  Called while the side's race
     * code is loaded (also after its ship is gone: check s->active) */
    void  (*draw) (ph_u8 side);
} b64_race_ops;

/* element flag: race code element (battle64.h EF_*) */
#define EF_RACE 0x20

/* hooks of the ship in play on each side (NULL: no ship yet) */
extern const b64_race_ops *g_race_ops[2];
/* the code slot (0, 1) of each side's ship (also its digitized sounds'
 * buffer, digi_c64.s) */
extern ph_u8 g_side_slot[2];
#define RACE_OPS(side) (g_race_ops[(ph_u8) (side)])

/* code slots (C64) */
#define RACE_SLOT0       0xE000
#define RACE_SLOT1       0xEBC0
#define RACE_SLOT_SIZE   0x0BC0
#define RACE_ALT_OFFSET  0x07C0     /* second form's frames, 64-aligned */
/* a race's second list of sounds (data/digi/eNN, the Pkunk's: its code
 * must end before; tools/chkdata.py checks) up to the slot's end */
#define RACE_TAIL_OFFSET 0x0600

/* The ship of type `type` enters on `side` (battle64.c enter_ship):
 * picks a slot (sharing one if the other side flies the same race),
 * loads sprites and code if the slot doesn't hold them (C64: from disk,
 * which pauses the game), and sets g_race_ops[side]. */
void race_bind (ph_u8 side, ph_u8 type);
/* forget the slots (new battle) */
void race_reset (void);
/* sprite pointer of side's ship facing 0 (render64.c) */
ph_u8 race_sprite_block (ph_u8 side);
#ifndef __CC65__
/* host: the ops of ship type */
const b64_race_ops *race_ops_of (ph_u8 type);
#endif
/* the loader (render64.c r64_load_ship; NULL: none) */
extern void (*race_loader) (ph_u8 slot, ph_u8 type);
/* set by the loader: the screen was used, redraw it all (render64.c;
 * the host's loader sets it too, to draw like the C64) */
extern ph_u8 race_loaded;

/* --- calling the hooks (race64.c; only for a side with race code) --- */
extern ph_u8 race_side;                 /* side for race_pre .. dying */
void  race_enter (ph_u8 side);
ph_u8 race_pre (ph_u8 input);           /* + Melnorme confusion */
ph_u8 race_fire (ph_u8 side);
ph_u8 race_special (ph_u8 side);
void  race_post (ph_u8 side);
void  race_tick (b64_element *e);
ph_u8 race_hit (b64_element *w, b64_element *t);  /* either one EF_RACE */
ph_u8 race_damage (ph_u8 dmg);
ph_u8 race_dying (void);
void  race_gone (ph_u8 side);           /* explosion over: its elements */
/* render64.c, after the lines: the draw hooks (helpers: races/rdraw.h) */
void  race_draw (void);
/* for the draw hooks (render64.c, C64: render_c64.s): mask (n rows,
 * MSB = left pixel) centred on display pixel (x, y), y wrapping round
 * the arena; this frame's line from e (b64_add_line) of that colour, or
 * NULL, with its end relative to its start (the short way round) in
 * race_ldx, race_ldy */
void  race_plot (ph_u8 x, ph_i16 y, const ph_u8 *mask, ph_u8 n,
        ph_u8 color);
const b64_line *race_line_from (const b64_element *e, ph_u8 color);
extern ph_i16 race_ldx, race_ldy;
void  rk_line (const b64_line *l);      /* render64.c / render_c64.s */

/* the flagship's build (races/flagship.c, UQM sis_ship.c): the
 * campaign copies the SIS's slots (gstate64.h) and crew here; in the
 * battle its crew beyond the ship's crew field (which shows at most
 * MAX_CREW_SIZE, as UQM's status does) */
typedef struct b64_sis
{
    ph_u8 drive[11];                /* NUM_DRIVE_SLOTS                 */
    ph_u8 jet[8];                   /* NUM_JET_SLOTS                   */
    ph_u8 module[16];               /* NUM_MODULE_SLOTS                */
    ph_u16 crew;                    /* as it enters: CrewEnlisted + 1  */
    ph_u16 reserve;                 /* in the battle                   */
} b64_sis;
extern b64_sis g_sis;

/* --- helpers for race code (battle64.c / weapons64.c) ---------------- */
/* a weapon element of side's ship at angle, offset UQM px from the
 * ship, speed world units / frame, with the ship's w_damage / w_hits,
 * shape and colour set to shape / color */
b64_element *b64_spawn (ph_u8 side, ph_u8 angle, ph_u8 offset,
        ph_i16 speed, ph_u16 life);
/* one-frame laser line from element `from` to world (tx, ty) */
void b64_add_line (const b64_element *from, ph_i16 tx, ph_i16 ty,
        ph_u8 color);
/* the enemy ship's element, NULL if none / exploding / in hyperspace */
b64_element *b64_enemy (ph_u8 side);
/* a straight laser from side's ship at angle, starting perp_off UQM px
 * to the right of its centre (0: the centre), range UQM px long (to the
 * enemy if it is hit): draws it, returns the enemy ship's element if
 * the beam hits it, else NULL */
b64_element *b64_laser (ph_u8 side, ph_u8 angle, signed char perp_off,
        ph_u8 range, ph_u8 color);
/* UQM inertial_thrust toward s->facing: new SS_AT_MAX / SS_BEYOND_MAX */
ph_u8 b64_thrust (b64_ship *s);
/* UQM collide(): e0 and e1 bounce off each other (an element of mass
 * over 100 does not move: a planet, the Sa-Matra's parts) */
void b64_collide (b64_element *e0, b64_element *e1);
/* turn e one facing toward t (UQM TrackShip) */
void b64_track (b64_element *e, const b64_element *t);
/* the race's extra digitized sound (data/digi, the Pkunk's rebirth):
 * C64 digi_c64.s; the host has no digis (race64.c: nothing).  Sound
 * only: the battle does not depend on it */
#ifdef __CC65__
void __fastcall__ dig_extra (ph_u8 side);
#else
void dig_extra (ph_u8 side);
#endif

/* ph_velocity_set_vector (v, DISPLAY_TO_WORLD (8), facing) for a facing
 * 0..15: on the C64 a copy from the fighters' velocity table (the same
 * speed; weapons64.c wp_fvel_init), ten times faster.  Androsynth
 * bubbles and Chenjesu DOGIs fly at this speed. */
#define R_SPEED8    DISPLAY_TO_WORLD (8)
#ifdef __CC65__
#include <string.h>
extern ph_u8 wp_fvel[64][16];
#define r_set_vel8(v, f) \
    ((v)->travel_angle = (ph_u8) ((f) << 2), \
     memcpy (&(v)->vector_w, wp_fvel[(ph_u8) ((f) << 2)], 16))
#else
#define r_set_vel8(v, f) ph_velocity_set_vector ((v), R_SPEED8, (f))
#endif

#endif /* RACE64_H */
