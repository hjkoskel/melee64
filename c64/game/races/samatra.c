/*
 *  samatra.c - the Sa-Matra (race64.h), from UQM lastbat/lastbat.c and
 *  the last battle's rules in ship.c, status.c, misc.c, intel.c and
 *  init.c (GPL).  Only in the campaign's last battle (IN_LAST_BATTLE:
 *  campovl64.c), always the computer's side.
 *
 *  The Sa-Matra sits in the arena's middle and never moves; nothing
 *  changes its crew of 1 (UQM: CREW_IMMUNE, DeltaCrew refused).  There
 *  is no planet and no asteroid (free_gravity_well): its element is
 *  the arena's "planet" for the engine (b64_battle.planet: the computer
 *  player keeps away from it, ships enter away from it).
 *
 *  Its parts are race elements (EL_WEAPON, EF_RACE, aux = K_*):
 *    - eight generators (15 hits) round it: shots wear them down, ships
 *      bounce off;
 *    - the gate under it: while a generator stands it hurts a ship
 *      touching it (1) and stops shots; with all generators gone it
 *      shuts, and the flagship carrying the Chmmr's bomb (B64_F_BOMB)
 *      flying into it ends the battle: won (UQM: IN_BATTLE cleared);
 *      other ships bounce off;
 *    - its body: two circles beside its middle (the ship's element),
 *      UQM's 74 x 37 picture as three, that ships bounce off and shots
 *      hit (doing nothing);
 *    - while a generator stands: up to 3 comets (12 hits, homing every
 *      4th frame at 12 UQM px a frame) every 240 frames, hurting a ship
 *      they touch by 2 every frame they touch it, and up to 4 sentinels
 *      (10 hits) every 72, which chase the enemy while it is farther
 *      from the Sa-Matra than they are and else go home, and ram (1,
 *      a push of 10 UQM px a frame, then a pause of 12 frames).
 *  Reduced: the push is not capped at 4 times (lastbat.c
 *  MAX_RECOIL_VELOCITY: no room; the pause keeps a sentinel from
 *  pushing again at once).
 *  UQM counts the comets and sentinels anew every frame: so does this
 *  (pre), whatever destroyed them.
 *
 *  Drawn: its body as characters on the background (data/samatra64.h,
 *  tools/mksamatra.py: the soft sprites keep SAM_DYN_N characters a
 *  buffer, render64.h g_dyn_n), drawn again whenever the battle screen
 *  was (a ship loaded); its turret as the ship's sprite (the "facings"
 *  are its frames, tools/mkgfx.py), turning; the generators and the
 *  gate by the draw hook; comets and sentinels as the engine's shapes.
 *
 *  Reduced: comets are one element (UQM: a trail of five); sentinels
 *  aim at the target, not where it will be, and pass through each
 *  other; the gate shut is drawn black over its cells.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../weapons64.h"
#include "../../display.h"
#include "../../data/samatra64.h"

#include <string.h>
#include <stddef.h>

/* Always the computer's side, 1, against side 0: the ships at constant
 * addresses (cc65: absolute addressing, the slot is small) */
#define SH  (g_battle.ship[1])
#define EN  (g_battle.ship[0])
/* its parts in play by kind (K_*), counted every frame (pre) */
#define NUM (g_battle.xs[1].r)

/* its parts (b64_element.aux): data/samatra64.h's and the shots */
#define K_GEN    SAM_K_GEN
#define K_GATE   SAM_K_GATE
#define K_BODY   SAM_K_BODY
#define K_COMET  4
#define K_SENT   5
#define K_NUM    6

#define SH_NONE  0xFF                  /* not drawn by the engine */
#define PART_MASS 200                  /* > 100: never moves */

/* lastbat.c */
#define WEAPON_WAIT     240             /* (ONE_SECOND / BATTLE_FRAME_RATE) * 10 */
#define SPECIAL_WAIT    72
#define MAX_COMETS      3
#define MAX_SENTINELS   4
#define GATE_DAMAGE     1
#define COMET_DAMAGE    2
#define COMET_SPEED     DISPLAY_TO_WORLD (12)
#define COMET_WAIT      3
#define MISSILE_SPEED   DISPLAY_TO_WORLD (8)
#define MISSILE_DAMAGE  1
#define TRACK_WAIT      1
#define RAM_PAUSE       12              /* (ONE_SECOND / BATTLE_FRAME_RATE) >> 1 */
#define RECOIL_VELOCITY WORLD_TO_VELOCITY (DISPLAY_TO_WORLD (10))
/* collide.h */
#define COLLISION_TURN_WAIT   1
#define COLLISION_THRUST_WAIT 3

static void paint (void);

/* the middle, world units */
#define SAM_WX ((ph_i16) SAM_X << B64_WORLD_SHIFT)
#define SAM_WY ((ph_i16) SAM_Y << B64_WORLD_SHIFT)

/* b64_element's fields from flags to aux (battle64.h; offsetof
 * checked below): a part as it is placed (then its radius, hits, kind),
 * the comet and the sentinel as they are launched */
#define F_FIRST flags
#define F_N     11
static const ph_u8 l_part[F_N] =
{
    EF_RACE, 0, 0, PART_MASS, 0, 0, 0, 0, SH_NONE, 0, 0
};
static const ph_u8 l_shot[2][F_N] =
{
    /* flags, hits, damage, mass, radius, angle (kept), track_wait,
     * track_reset, shape, colour, kind */
    { EF_RACE | EF_HOMING, 12, COMET_DAMAGE, 0, 2, 0, 0, COMET_WAIT,
      SH_PLASMA, C_WHITE, K_COMET },
    { EF_RACE, 10, MISSILE_DAMAGE, 0, 2, 0, TRACK_WAIT + 2, 0,
      SH_BIG, C_ORANGE, K_SENT }
};
typedef char sam_chk_f[1 / !(offsetof (b64_element, aux)
        - offsetof (b64_element, F_FIRST) - (F_N - 1))];
typedef char sam_chk_a[1 / !(offsetof (b64_element, angle)
        - offsetof (b64_element, F_FIRST) - 5)];

static b64_element *e;                  /* the element at hand */
static ph_u8 i;

static b64_element *me (void)
{
    return B64_EL (&g_battle, SH.elem);
}

/* it stays in the middle, never moving (ship.c) */
static void pin (void)
{
    e = me ();
    b64_place (e, SAM_WX, SAM_WY);
    ph_velocity_zero (&e->vel);
}

/* samatra_preprocess's first frame, init.c's free_gravity_well */
static void enter (ph_u8 side)
{
    (void) side;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        e = B64_EL (&g_battle, i);
        if (e->type == EL_PLANET || e->type == EL_ASTEROID)
            e->type = EL_FREE;
    }
    g_battle.planet = SH.elem;
    g_battle.flags |= B64_F_NO_ARENA;
    g_dyn_n = SAM_DYN_N;
    r64_bg_hook = paint;
    pin ();
    for (i = 0; i < SAM_NPARTS; ++i)
    {
        e = b64_alloc (&g_battle);
        if (e == NULL)
            break;
        e->type = EL_WEAPON;
        e->side = 1;
        memcpy (&e->F_FIRST, l_part, F_N);  /* no EF_FINITE: lasts */
        e->aux = sam_pk[i];
        e->radius = sam_pr[i];
        e->hit_points = sam_ph[i];
        b64_place (e, (ph_i16) (SAM_WX + sam_px[i] * 16),
                (ph_i16) (SAM_WY + sam_py[i] * 16));
    }
    SH.weapon_counter = WEAPON_WAIT >> 1;
    SH.special_counter = SPECIAL_WAIT >> 1;
}

/* samatra_preprocess; status.c: nothing changes its crew; its turret
 * turns (the sprite's frames); its parts counted */
static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    (void) side;
    (void) in;
    pin ();
    SH.crew = 1;
    SH.facing = (ph_u8) ((g_battle.frame >> 1) % 10);
    memset (NUM, 0, K_NUM);
    for (i = 0; i < b64_el_top; ++i)
    {
        e = B64_EL (&g_battle, i);
        if (e->type == EL_WEAPON && e->side && (e->flags & EF_RACE)
                && e->aux < K_NUM)
            ++NUM[e->aux];
    }
    return 0;                           /* intel.c: no orders */
}

/* spawn_comet / the sentinel's MISSILE_BLOCK: from the middle */
static ph_u8 launch (ph_i16 speed, ph_u8 k)
{
    ph_u8 a = (ph_u8) (b64_rand (&g_battle) & 63);
    e = b64_spawn (1, a, 0, speed, 1);
    if (e == NULL)
        return 0;
    memcpy (&e->F_FIRST, l_shot[k - K_COMET], F_N);
    e->angle = a;
    return 1;
}

/* samatra_postprocess */
static void post (ph_u8 side)
{
    (void) side;
    if (NUM[K_GEN] == 0)
        return;
    if (SH.weapon_counter == 0 && NUM[K_COMET] < MAX_COMETS
            && launch (COMET_SPEED, K_COMET))
    {
        SH.weapon_counter = WEAPON_WAIT;
        g_battle.sfx |= SFX_FIRE1;
    }
    if (SH.special_counter == 0 && NUM[K_SENT] < MAX_SENTINELS
            && launch (MISSILE_SPEED, K_SENT))
    {
        SH.special_counter = SPECIAL_WAIT;
        g_battle.sfx |= SFX_SPECIAL | SFX_SPEC1;
    }
}

/* sentinel_preprocess: every other frame, one facing toward the enemy
 * while it is farther from the Sa-Matra than the sentinel, else home */
static void tick (b64_element *w0)
{
    register b64_element *w = w0;
    b64_element *t, *en;
    if (w->aux != K_SENT)
        return;
    if (w->track_wait)
    {
        --w->track_wait;
        return;
    }
    t = me ();
    en = b64_enemy (1);
    if (en != NULL && b64_dist (t, w) <= b64_dist (t, en))
        t = en;
    b64_track (w, t);
    ph_velocity_set_angle (&w->vel, MISSILE_SPEED, w->angle);
    w->track_wait = TRACK_WAIT;
}

/* sentinel_collision on the ship t: 1 damage, the ship pushed its way */
static void ram (b64_element *w, b64_element *t)
{
    ph_u8 a;

    b64_damage_ship (&g_battle, 0, MISSILE_DAMAGE);
    if (!EN.crew || t->mass >= 100)
        return;
    EN.status &= (ph_u8) ~(SS_AT_MAX | SS_BEYOND_MAX);
    if (EN.turn_wait < COLLISION_TURN_WAIT)
        EN.turn_wait += COLLISION_TURN_WAIT;
    if (EN.thrust_wait < COLLISION_THRUST_WAIT)
        EN.thrust_wait += COLLISION_THRUST_WAIT;
    a = ph_velocity_travel_angle (&w->vel);
    ph_velocity_delta (&t->vel, ph_cosine (a, RECOIL_VELOCITY),
            ph_sine (a, RECOIL_VELOCITY));
    ph_velocity_zero (&w->vel);
    w->track_wait = RAM_PAUSE;
}

/* the parts' collisions: w is the Sa-Matra's, t side 0's */
static ph_u8 hit (b64_element *w, b64_element *t0)
{
    register b64_element *t = t0;
    ph_u8 k = w->aux, dmg;

    if (t->side)
        return 1;
    if (t->type == EL_SHIP)
    {
        if (k == K_COMET)
            b64_damage_ship (&g_battle, 0, COMET_DAMAGE);
        else if (k == K_SENT)
            ram (w, t);
        else if (k == K_GATE && NUM[K_GEN])     /* gate_collision */
            b64_damage_ship (&g_battle, 0, GATE_DAMAGE);
        else if (k == K_GATE && (g_battle.flags & B64_F_BOMB)
                && EN.type == B64_FLAGSHIP)
            g_battle.winner = 0;        /* the bomb is in */
        else
            b64_collide (t, w);         /* generators, the shut gate,
                                         * its body */
        return 1;
    }
    /* a shot or a fighter: the shut gate lets it through; the rest
     * stop it (a sentinel takes 1 hit from it), and lose its damage in
     * hits if they can be destroyed */
    if (t->type < EL_WEAPON || (k == K_GATE && NUM[K_GEN] == 0))
        return 1;
    dmg = t->damage ? t->damage : 1;
    weapons64_spawn_blast (&g_battle, t->x, t->y);
    if (k == K_SENT && t->hit_points > MISSILE_DAMAGE)
        t->hit_points -= MISSILE_DAMAGE;
    else
        t->type = EL_FREE;
    g_battle.sfx |= SFX_HIT;
    if (k == K_GATE || k == K_BODY)
        return 1;
    if (w->hit_points > dmg)
        w->hit_points -= dmg;
    else
    {
        w->type = EL_FREE;
        weapons64_spawn_blast (&g_battle, w->x, w->y);
        if (k == K_GEN)
            g_battle.sfx |= SFX_BOOM;
    }
    return 1;
}

/* DeltaCrew refused (status.c), and it never dies; no orders */
static ph_u8 zero (ph_u8 side)
{
    (void) side;
    return 0;
}

static ph_u8 damage (ph_u8 side, ph_u8 dmg)
{
    (void) side;
    (void) dmg;
    return 0;
}

static ph_u8 dying (ph_u8 side)
{
    (void) side;
    return 1;
}

/* its body on the background, as the battle screen is drawn anew
 * (render64.h r64_bg_hook): its characters, codes 83.. and the soft
 * sprites' last ones (SAM_DYN_N a buffer: 96 + SAM_DYN_N.., 176 +
 * SAM_DYN_N..; tools/mksamatra.py), its cells */
#if SAM_NCHR > 13 + 2 * (80 - SAM_DYN_N)
#error "the Sa-Matra's characters: no room"
#endif
static void paint (void)
{
    static ph_u8 r, c, code;
    static ph_u16 cell;
    const ph_u8 *p = sam_chr;

    code = 83;
    for (i = 0; i < SAM_NCHR; ++i, p += 8)
    {
        if (code == 96)
            code = 96 + SAM_DYN_N;
        else if (code == 176)
            code = 176 + SAM_DYN_N;
#ifdef __CC65__
        memcpy ((ph_u8 *) (R64_CHARSET + (ph_u16) code * 8), p, 8);
#else
        for (r = 0; r < 8; ++r)
            disp_poke ((ph_u16) (R64_CHARSET + (ph_u16) code * 8 + r), p[r]);
#endif
        ++code;
    }
    i = 0;
    cell = SAM_R0 * 32 + SAM_C0;
    for (r = 0; r < SAM_ROWS; ++r, cell += 32 - SAM_COLS)
        for (c = 0; c < SAM_COLS; ++c, ++i, ++cell)
        {
            code = sam_map[i];
            g_bgchar[cell] = code ? code : 32;
            g_bgcol[cell] = sam_col[i];
        }
}

/* the generators turning, the gate shimmering (shut: black) */
static const ph_u8 g_frame9[3] = { 0, 9, 18 };     /* (no multiply) */
static void draw (ph_u8 side)
{
    static ph_u8 f, col;
    const ph_u8 *g;

    (void) side;
    f = (ph_u8) (g_battle.frame >> 2);
    for (i = 0; i < b64_el_top; ++i)
    {
        e = B64_EL (&g_battle, i);
        if (e->type == EL_WEAPON && e->aux == K_GEN && e->side
                && (e->flags & EF_RACE))
            race_plot (e->px, e->py, sam_gmask + (ph_u8) ((f + i) % 3) * 8,
                    8, (ph_u8) (((f + i) & 1) ? C_RED : C_LTRED));
    }
    g = sam_gate;
    col = C_BLACK;
    if (NUM[K_GEN])
    {
        g += g_frame9[(ph_u8) ((g_battle.frame >> 1) % 3)];
        col = (ph_u8) ((g_battle.frame & 2) ? SAM_GATE_COL : C_LTBLUE);
    }
    for (i = 0; i < 3; ++i, g += 3)
        race_plot ((ph_u8) (SAM_X + SAM_GATE_DX + 1 + i * 8),
                SAM_Y + SAM_GATE_DY + 1, g, 3, col);
}

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_samatra =
{
    NULL, enter, pre, zero, zero, post, tick, hit, damage, dying, damage,
    NULL, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
