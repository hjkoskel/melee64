/*
 *  lander64.c - the lander on a world's surface (lander64.h): UQM's
 *  planets/lander.c without its drawing.  The functions keep lander.c's
 *  names in their comments; their order of random numbers is UQM's.
 *
 *  Strict C89.
 */

#include <string.h>

#define LANDER64_DATA
#ifdef PRG_LANDER
#define PLAN64_ELEM                 /* (plan_elem_cat: the program's) */
#endif
#include "lander64.h"
#include "gstate64.h"
#include "data/state64.h"
#include "data/lander64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

lnd_state lnd;
lnd_world lnd_w;
lnd_obj lnd_obj_pool[LND_MAX_OBJ];
ph_u8 lnd_head;
static ph_u8 tail, free_list;

#define LOBYTE(w) ((ph_u8) (w))
#define HIBYTE(w) ((ph_u8) ((ph_u16) (w) >> 8))
#define LOWORD(d) ((ph_u16) (d))
#define HIWORD(d) ((ph_u16) ((ph_u32) (d) >> 16))
#define LONIBBLE(b) ((ph_u8) ((b) & 0x0F))
#define HINIBBLE(b) ((ph_u8) ((ph_u8) (b) >> 4))
#define MAKE_BYTE(lo, hi) ((ph_u8) (((hi) << 4) | (lo)))

/* CreatureData */
#define C_ATTR(t) (lnd_creature[t][0])
#define C_VHP(t)  (lnd_creature[t][1])
#define BEHAVIOR_MASK          0x03
#define BEHAVIOR_FLEE          1
#define BEHAVIOR_UNPREDICTABLE 2
#define AWARENESS_MASK         0x0C
#define AWARENESS_SHIFT        2
#define SPEED_MASK             0x30
#define SPEED_SLOW             0x10
#define SPEED_MEDIUM           0x20
#define DANGER_MASK            0xC0
#define DANGER_SHIFT           6

#define DAMAGE_CYCLE 6
#define EXPLOSION_LIFE 10
#define EXPLOSION_WAIT_FRAMES 70    /* (ONE_SECOND * 2) / PLANET_SIDE_RATE */
#define SHUTTLE_TURN_WAIT 2
#define SHUTTLE_FIRE_WAIT 15
#define LANDER_SPEED_DENOM 10
#define RANDOM_MISS 64
#define NUM_CREW 12                 /* NUM_CREW_COLS * NUM_CREW_ROWS  */
#define FLASH_STEPS 7               /* DamageColorCycle: white again  */

/* LandingTakeoffSequence: the offsets (a 1..x progression, to
 * DISTANCE_COVERED: SURFACE_HEIGHT / 2 + 10), and IdlePlanetSide's
 * second (ONE_SECOND: 35 frames) and half second */
#define DISTANCE_COVERED (SURFACE_HEIGHT / 2 + 10)
#define IDLE_LAND  35
#define IDLE_OFF   17
static ph_i16 landing_ofs[20];
static ph_u8 n_ofs;

/* --- the element list (UQM's disp_q) -------------------------------- */

static ph_u8
alloc_obj (void)
{
    ph_u8 i = free_list;

    if (i != LND_NONE)
    {
        free_list = lnd_obj_pool[i].next;
        memset (&lnd_obj_pool[i], 0, sizeof lnd_obj_pool[i]);
        lnd_obj_pool[i].next = LND_NONE;
    }
    return i;
}

/* PutElement: at the tail */
static void
put_obj (ph_u8 i)
{
    if (lnd_head == LND_NONE)
        lnd_head = i;
    else
        lnd_obj_pool[tail].next = i;
    tail = i;
}

/* InsertElement (h, GetHeadElement ()): at the head */
static void
insert_head (ph_u8 i)
{
    lnd_obj_pool[i].next = lnd_head;
    if (lnd_head == LND_NONE)
        tail = i;
    lnd_head = i;
}

static void
list_init (void)
{
    ph_u8 i;

    for (i = 0; i < LND_MAX_OBJ; ++i)
        lnd_obj_pool[i].next = (ph_u8) (i + 1 < LND_MAX_OBJ ? i + 1
                : LND_NONE);
    free_list = 0;
    lnd_head = tail = LND_NONE;
}

ph_i16
lnd_rel_x (ph_i16 x)
{
    x = (ph_i16) (x - lnd.x);
    if (x < -(LND_W >> 1))
        x = (ph_i16) (x + LND_W);
    else if (x >= (LND_W >> 1))
        x = (ph_i16) (x - LND_W);
    return x;
}

static void
wrap_x (ph_i16 *x)
{
    if (*x < 0)
        *x = (ph_i16) (*x + LND_W);
    else if (*x >= LND_W)
        *x = (ph_i16) (*x - LND_W);
}

static void
clamp_y (ph_i16 *y)
{
    if (*y < 0)
        *y = 0;
    else if (*y >= LND_H)
        *y = LND_H - 1;
}

/* --- the crew and the hold ------------------------------------------ */

/* DeltaLanderCrew (-1, which_disaster) */
void
lnd_crew_hurt (ph_u8 which)
{
    if (lnd.crew < 1)
        return;
    lnd.shield_hit = (ph_u8) (lnd.shields & (1 << which));
    if (!lnd.shield_hit || TFB_Random () % 100 >= 95)
    {
        lnd.shield_hit = 0;
        --lnd.crew;
    }
    lnd.damage = DAMAGE_CYCLE;
    if (lnd.shield_hit)
        return;
    lnd.events |= LE_HURT;
}

/* pickupMineralNode: 1 if picked up */
static ph_u8
pickup_mineral (ph_u8 k, ph_u16 n)
{
    if (lnd.element_level >= lnd.max_element_level)
    {
        lnd.events |= LE_FULL;
        return 0;
    }
    if (lnd.element_level + n > lnd.max_element_level)
        n = (ph_u16) (lnd.max_element_level - lnd.element_level);
    /* FillLanderHold */
    lnd.events |= LE_PICKUP;
    lnd.element_level = (ph_u16) (lnd.element_level + n);
    lnd.element_amounts[plan_elem_cat[lnd_w.node[k].type] & 7] += n;
    lnd.picked = k;
    lnd.picked_n = (ph_u8) n;
    return 1;
}

/* pickupBioNode */
static ph_u8
pickup_bio (ph_u16 n)
{
    if (lnd.bio_level >= MAX_SCROUNGED)
    {
        lnd.events |= LE_FULL;
        return 0;
    }
    if (lnd.bio_level + n > MAX_SCROUNGED)
        n = (ph_u16) (MAX_SCROUNGED - lnd.bio_level);
    lnd.events |= LE_PICKUP;
    lnd.bio_level = (ph_u16) (lnd.bio_level + n);
    lnd.picked = LND_NONE;
    lnd.picked_n = (ph_u8) n;
    return 1;
}

/* setNodeRetrieved (and SET_GAME_STATE (PLANETARY_CHANGE, 1)) */
static void
node_taken (ph_u8 k)
{
    const lnd_node *n = &lnd_w.node[k];

    lnd.taken[LND_SCAN (n)] |= (ph_u32) 1 << LND_NUM (n);
    lnd.node_gone[k] = 1;
    SET_GAME_STATE (PLANETARY_CHANGE, 1);
}

/* --- the disasters ---------------------------------------------------- */

/* AddGroundDisaster: the element, or LND_NONE */
static ph_u8
add_ground (ph_u8 which)
{
    ph_u8 i = alloc_obj ();
    lnd_obj *o;
    ph_u32 r;

    if (i == LND_NONE)
        return i;
    o = &lnd_obj_pool[i];
    o->mass = which;
    o->flags = LF_FINITE;
    r = TFB_Random ();
    o->x = (ph_i16) ((lnd.x + (LND_W - SURFACE_WIDTH * 3 / 8)
            + LOWORD (r) % (SURFACE_WIDTH * 3 / 4)) % LND_W);
    o->y = (ph_i16) ((lnd.y + (LND_H - SURFACE_HEIGHT * 3 / 8)
            + HIWORD (r) % (SURFACE_HEIGHT * 3 / 4)) % LND_H);
    if (which == EARTHQUAKE_DISASTER)
    {
        o->kind = LK_QUAKE;
        o->turn_wait = MAKE_BYTE (2, 2);
        o->life_span = LND_QUAKE_FRAMES * 3 - 1;
    }
    else
    {
        o->kind = LK_LAVA;
        o->facing = NORMALIZE_FACING (TFB_Random ());
        o->turn_wait = 0;
        o->life_span = LND_LAVA_FRAMES - 1;
    }
    put_obj (i);
    return i;
}

/* AddLightning */
static void
add_lightning (void)
{
    ph_u8 i = alloc_obj ();
    lnd_obj *o;
    ph_u32 r;

    if (i == LND_NONE)
        return;
    o = &lnd_obj_pool[i];
    o->kind = LK_LIGHTNING;
    o->flags = LF_FINITE;
    if (TFB_Random () % 100 < 25)
        o->flags |= LF_HARM;        /* LIGHTNING_DISASTER, else 0 */
    r = TFB_Random ();
    o->life_span = (ph_u8) (10 + HIWORD (r) % 10 + 1);
    o->x = (ph_i16) ((lnd.x + (LND_W - ((SURFACE_WIDTH >> 1) - 6))
            + LOBYTE (r) % (SURFACE_WIDTH - 12)) % LND_W);
    o->y = (ph_i16) ((lnd.y + (LND_H - ((SURFACE_HEIGHT >> 1) - 6))
            + HIBYTE (LOWORD (r)) % (SURFACE_HEIGHT - 12)) % LND_H);
    put_obj (i);
    lnd.events |= LE_LIGHT;
}

/* lightning_process */
static void
lightning_process (lnd_obj *o)
{
    if (LONIBBLE (o->turn_wait))
        --o->turn_wait;
    else
    {
        /* (the frame is always below GetFrameCount - 7) */
        if (o->flags & LF_HARM)
        {
            /* this one always strikes the lander and can hurt */
            if (lnd.crew && TFB_Random () % 100 < 10 && !lnd.in_transit)
                lnd.kill_crew = 1;
            o->x = lnd.x;
            o->y = lnd.y;
        }
        o->frame = (ph_u8) (TFB_Random () % (LND_LIGHT_FRAMES - 7));
        o->turn_wait = (ph_u8) (o->turn_wait + HINIBBLE (o->turn_wait));
    }
}

/* --- object_animation -------------------------------------------------- */

static ph_u8
frame_count (const lnd_obj *o)
{
    switch (o->kind)
    {
        case LK_QUAKE:
            return LND_QUAKE_FRAMES;
        case LK_LAVA:
            return LND_LAVA_FRAMES;
        case LK_EXPLOSION:
            return LND_LANDER_FRAMES;
        default:
            return LND_LIFE_FRAMES; /* (a creature, a canister) */
    }
}

/* a creature's decision (object_animation's part for the living) */
static void
creature_think (lnd_obj *o)
{
    ph_u8 index = o->mass, speed, angle, old_angle, attr;
    ph_i16 dx, dy, adx, ady;
    ph_u16 r;

    attr = C_ATTR (index);
    speed = (ph_u8) (attr & SPEED_MASK);
    if (!speed)
        return;
    dx = (ph_i16) (lnd.x - o->x);
    if (dx < 0 && dx < -(LND_W >> 1))
        dx = (ph_i16) (dx + LND_W);
    else if (dx > (LND_W >> 1))
        dx = (ph_i16) (dx - LND_W);
    dy = (ph_i16) (lnd.y - o->y);
    angle = ph_arctan (dx, dy);
    adx = dx < 0 ? (ph_i16) -dx : dx;
    ady = dy < 0 ? (ph_i16) -dy : dy;

    if (adx >= SURFACE_WIDTH || ady >= SURFACE_WIDTH
            || (ph_u32) ((ph_u32) adx * adx + (ph_u32) ady * ady)
            >= (ph_u32) SURFACE_WIDTH * SURFACE_WIDTH)
        o->flags &= (ph_u8) ~LF_AWARE;
    else if (!(o->flags & LF_AWARE))
    {
        ph_u8 detect = (ph_u8) ((((attr & AWARENESS_MASK) >> AWARENESS_SHIFT)
                + 1) * (30 / 6));

        if (TFB_Random () % 100 < detect)
        {
            o->thrust_wait = 0;
            o->flags |= LF_AWARE;
        }
    }

    if (o->y == 0 || o->y == LND_H - 1)
        o->thrust_wait = 0;

    old_angle = ph_velocity_travel_angle (&o->vel);
    if (o->thrust_wait)
    {
        --o->thrust_wait;
        angle = old_angle;
    }
    else if (!(o->flags & LF_AWARE)
            || (attr & BEHAVIOR_MASK) == BEHAVIOR_UNPREDICTABLE)
    {
        r = (ph_u16) TFB_Random ();
        angle = NORMALIZE_ANGLE (LOBYTE (r));
        o->thrust_wait = (ph_u8) ((HIBYTE (r) >> 2) + 10);
    }
    else if ((attr & BEHAVIOR_MASK) == BEHAVIOR_FLEE)
    {
        if (o->y == 0 || o->y == LND_H - 1)
        {
            if (angle & (HALF_CIRCLE - 1))
                angle = (ph_u8) (HALF_CIRCLE - angle);
            else if (old_angle == QUADRANT
                    || old_angle == FULL_CIRCLE - QUADRANT)
                angle = old_angle;
            else
                angle = (ph_u8) (((ph_u8) TFB_Random () & 1) * HALF_CIRCLE
                        - QUADRANT);
            o->thrust_wait = 5;
        }
        angle = NORMALIZE_ANGLE (angle + HALF_CIRCLE);
    }
    angle = NORMALIZE_ANGLE (angle);

    switch (speed)
    {
        case SPEED_SLOW:
            dx = WORLD_TO_VELOCITY (2 * 1) >> 2;
            break;
        case SPEED_MEDIUM:
            dx = WORLD_TO_VELOCITY (2 * 1) >> 1;
            break;
        default:
            dx = WORLD_TO_VELOCITY (2 * 1) * 9 / 10;
            break;
    }
    ph_velocity_set_components (&o->vel, ph_cosine (angle, dx),
            ph_sine (angle, dx));
}

static void
object_animation (lnd_obj *o)
{
    ph_u8 frame_index, j;
    ph_u8 angle;

    /* a stunned creature's flash (STAMPFILL, DamageColorCycle) */
    if (o->flash && !--o->flash && o->hit_points == 0)
    {
        ph_velocity_zero (&o->vel);
        o->frame = 0;
        lnd.events |= LE_CANNED;
    }

    frame_index = (ph_u8) (o->frame + 1);
    if (LONIBBLE (o->turn_wait))
    {
        --o->turn_wait;
        return;
    }
    o->turn_wait = (ph_u8) (o->turn_wait + HINIBBLE (o->turn_wait));
    o->frame = frame_index >= frame_count (o) ? 0 : frame_index;

    if (o->flags & LF_FINITE)
    {
        if (o->kind == LK_EXPLOSION)
        {
            ++lnd.explosion;
            if (lnd.explosion >= EXPLOSION_LIFE)
                o->frame = (ph_u8) (o->frame ? o->frame - 1
                        : LND_LANDER_FRAMES - 1);
        }
        else if (o->kind == LK_QUAKE && frame_index == 13)
            lnd.events |= LE_QUAKE;
        if (o->kind == LK_LAVA && frame_index == 5
                && TFB_Random () % 100 < 90)
        {
            /* the lava spot spreads */
            j = add_ground (LAVASPOT_DISASTER);
            if (j != LND_NONE)
            {
                lnd_obj *l = &lnd_obj_pool[j];

                angle = FACING_TO_ANGLE (o->facing);
                l->x = (ph_i16) (o->x + ph_cosine (angle, 4));
                l->y = (ph_i16) (o->y + ph_sine (angle, 4));
                clamp_y (&l->y);
                if (l->x < 0)
                    l->x = (ph_i16) (l->x + LND_W);
                else
                    l->x = (ph_i16) (l->x % LND_W);
                l->facing = NORMALIZE_FACING (o->facing
                        + (ph_u8) (TFB_Random () % 3 - 1));
            }
        }
    }
    else if (!(frame_index & 3) && o->hit_points)
        creature_think (o);
}

/* --- BuildObjectList -------------------------------------------------- */

static void
build_object_list (void)
{
    ph_u32 r;
    ph_u8 i, prev, nx;
    lnd_obj *o;
    ph_i16 dx, dy;

    lnd.kill_crew = 0;
    r = TFB_Random ();
    if (LOBYTE (HIWORD (r)) < lnd.fire_chance)
    {
        add_ground (LAVASPOT_DISASTER);
        lnd.events |= LE_LIGHT;
    }
    if (HIBYTE (LOWORD (r)) < lnd.tectonics_chance)
        add_ground (EARTHQUAKE_DISASTER);
    if (LOBYTE (LOWORD (r)) < lnd.weather_chance)
        add_lightning ();

    prev = LND_NONE;
    for (i = lnd_head; i != LND_NONE; i = nx)
    {
        o = &lnd_obj_pool[i];
        if (((o->flags & LF_FINITE) && o->life_span == 0)
                || (o->flags & LF_GONE))
        {
            /* RemoveElement, FreeElement */
            nx = o->next;
            if (prev == LND_NONE)
                lnd_head = nx;
            else
                lnd_obj_pool[prev].next = nx;
            if (tail == i)
                tail = prev;
            o->next = free_list;
            free_list = i;
            continue;
        }
        if (o->flags & LF_FINITE)
            --o->life_span;

        if (o->kind == LK_LIGHTNING)
            lightning_process (o);
        else if (o->kind != LK_SHOT)
            object_animation (o);

        ph_velocity_get_next (&o->vel, &dx, &dy);
        if (dx || dy)
        {
            o->x = (ph_i16) (o->x + dx);
            o->y = (ph_i16) (o->y + dy);
            if (o->kind != LK_SHOT)
                clamp_y (&o->y);
            if (o->x < 0)
                o->x = (ph_i16) (o->x + LND_W);
            else
                o->x = (ph_i16) (o->x % LND_W);
        }
        prev = i;
        nx = o->next;               /* (after the process: a lava spot
                                     * it added is processed now) */
    }
}

/* --- CheckObjectCollision --------------------------------------------- */

/* a box (x0, y0, x1, y1 from (x, y)) against another */
static ph_u8
boxes_meet (ph_i16 ax, ph_i16 ay, const ph_s8 *a,
        ph_i16 bx, ph_i16 by, const ph_s8 *b)
{
    if (a[2] < a[0] || b[2] < b[0])
        return 0;
    return (ph_u8) (ax + a[0] <= bx + b[2] && bx + b[0] <= ax + a[2]
            && ay + a[1] <= by + b[3] && by + b[1] <= ay + a[3]);
}

/* an element's box (its frame's) */
static const ph_s8 *
obj_box (const lnd_obj *o)
{
    switch (o->kind)
    {
        case LK_LIFE:
            return o->hit_points ? lnd_life_box[o->type]
                    : lnd_spr_box[LS_CAN + (o->frame & 3)];
        case LK_SHOT:
            return lnd_spr_box[LS_SHOT + o->facing];
        case LK_QUAKE:
            return lnd_spr_box[LS_QUAKE + o->frame];
        case LK_LAVA:
            return lnd_lava_box[o->frame];
        case LK_EXPLOSION:
            return lnd_spr_box[LS_EXPL + (ph_u8) (o->frame - LND_EXPL_FRAME)];
        default:
            return lnd_spr_box[LS_LIGHT + o->frame];
    }
}

/* an element's mask: its frame's sprite (lnd_spr, lnd_life: the
 * frame's pixels, its hotspot at the anchor *ax, *ay), or 0 (a box
 * only: a lava spot, a halved creature) */
static const ph_u8 *
obj_mask (const lnd_obj *o, ph_s8 *ax, ph_s8 *ay)
{
    switch (o->kind)
    {
        case LK_LIFE:
            if (!o->hit_points)
            {
                *ax = LS_CAN_AX;
                *ay = LS_CAN_AY;
                return lnd_spr[LS_CAN + (o->frame & 3)];
            }
            if (lnd_life_x2[o->type])
                return 0;
            *ax = lnd_life_anchor[o->type][0];
            *ay = lnd_life_anchor[o->type][1];
            return lnd_life[(o->type << 2) + (o->frame & 3)];
        case LK_SHOT:
            *ax = LS_SHOT_AX;
            *ay = LS_SHOT_AY;
            return lnd_spr[LS_SHOT + o->facing];
        case LK_QUAKE:
            *ax = LS_QUAKE_AX;
            *ay = LS_QUAKE_AY;
            return lnd_spr[LS_QUAKE + o->frame];
        default:
            return 0;
    }
}

/* a sprite row's 24 pixels (bit 23: the left one) */
static ph_u32
mask_row (const ph_u8 *m, ph_u8 y)
{
    m += y * 3;
    return (ph_u32) m[0] << 16 | (ph_u16) m[1] << 8 | m[2];
}

#ifdef LNDSPR_AT
/* the C64: the sprites are where the VIC shows them, the first 64
 * frames under the I/O (game/lnd_c64.s: 63 bytes with it out) */
void __fastcall__ lnd_under_io (ph_u8 *dst, const ph_u8 *src);
static ph_u8 mask_a[63], mask_b[63];
#endif

/* two masks (their hotspots at (xa, ya) and (xb, yb)) meet: any pixel
 * in both (DrawablesIntersect) */
static ph_u8
masks_meet (const ph_u8 *ma, ph_s8 axa, ph_s8 aya, ph_i16 xa, ph_i16 ya,
        const ph_u8 *mb, ph_s8 axb, ph_s8 ayb, ph_i16 xb, ph_i16 yb)
{
    ph_i16 dx = (ph_i16) ((xb - axb) - (xa - axa));
    ph_i16 dy = (ph_i16) ((yb - ayb) - (ya - aya));
    ph_u8 y, y0, y1;
    ph_u32 r;

    if (dx <= -24 || dx >= 24 || dy <= -21 || dy >= 21)
        return 0;
#ifdef LNDSPR_AT
    lnd_under_io (mask_a, ma);
    lnd_under_io (mask_b, mb);
    ma = mask_a;
    mb = mask_b;
#endif
    y0 = (ph_u8) (dy > 0 ? dy : 0);
    y1 = (ph_u8) (dy < 0 ? 21 + dy : 21);
    for (y = y0; y < y1; ++y)
    {
        r = mask_row (mb, (ph_u8) (y - dy));
        r = dx >= 0 ? r >> dx : r << -dx;
        if (r & mask_row (ma, y))
            return 1;
    }
    return 0;
}

/* the lander's mask (its facing's frame) meets element o (at x
 * relative to the lander), its box being met */
static ph_u8
lander_meets (const lnd_obj *o, ph_i16 x)
{
    const ph_u8 *m;
    ph_s8 ax, ay;

    m = obj_mask (o, &ax, &ay);
    if (!m)
        return 1;
    return masks_meet (lnd_spr[LS_LANDER + lnd.facing], LS_LANDER_AX,
            LS_LANDER_AY, 0, 0, m, ax, ay, x, (ph_i16) (o->y - lnd.y));
}

/* shot s (at sx) and element o (at x) */
static ph_u8
shot_meets (const lnd_obj *s, ph_i16 sx, const lnd_obj *o, ph_i16 x)
{
    const ph_u8 *m;
    ph_s8 ax, ay;

    m = obj_mask (o, &ax, &ay);
    if (!m)
        return 1;
    return masks_meet (lnd_spr[LS_SHOT + s->facing], LS_SHOT_AX, LS_SHOT_AY,
            sx, s->y, m, ax, ay, x, o->y);
}

/* a node's box: its dot (game/lnddraw64.c) in its cell, from the
 * cell's corner, by the deposit's size (an energy node's: 1) */
static const ph_s8 node_box[3][4] =
{
    { 0, 1, 1, 2 }, { 0, 1, 3, 3 }, { 0, 0, 3, 3 }
};
#define NODE_BOX(n) node_box[LND_SCAN (n) != MINERAL_SCAN ? 1 \
        : (n)->size > 2 ? 2 : (n)->size]

/* the lander (at lx, ly; box lb) against the elements and the nodes */
static void
lander_collide (void)
{
    const ph_s8 *lb = lnd_spr_box[LS_LANDER + lnd.facing];
    ph_u8 i, k;
    lnd_obj *o;
    const lnd_node *n;
    ph_i16 x;
    ph_u8 danger;
    static const ph_u8 danger_vals[4] = { 0, 6, 13, 26 };

    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = &lnd_obj_pool[i];
        if (o->kind == LK_SHOT || o->kind == LK_EXPLOSION
                || (o->flags & LF_GONE))
            continue;
        x = lnd_rel_x (o->x);
        if (!boxes_meet (0, 0, lb, x, (ph_i16) (o->y - lnd.y), obj_box (o))
                || !lander_meets (o, x))
            continue;
        if (lnd.crew == 0 || lnd.in_transit)
            return;
        if (o->flags & LF_FINITE)
        {
            if ((o->kind == LK_QUAKE || o->kind == LK_LAVA)
                    && TFB_Random () % 100 < 25)
                lnd_crew_hurt (o->kind == LK_QUAKE ? EARTHQUAKE_DISASTER
                        : LAVASPOT_DISASTER);
            continue;
        }
        /* a creature */
        if (o->hit_points)
        {
            danger = (ph_u8) ((C_ATTR (o->mass) & DANGER_MASK)
                    >> DANGER_SHIFT);
            if ((ph_u8) (TFB_Random () % 128) < danger_vals[danger])
                lnd_crew_hurt (BIOLOGICAL_DISASTER);
            continue;
        }
        /* a canister: picked up (then its world's pickupLife) */
        if (!pickup_bio (o->mass) || !lnd_pick_life (o->node))
            continue;
        node_taken (o->node);
        o->flags |= LF_GONE;
    }

    /* the mineral and energy nodes */
    for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
    {
        if (lnd.node_gone[k] || LND_SCAN (n) == BIOLOGICAL_SCAN)
            continue;
        x = lnd_rel_x ((ph_i16) (n->x << MAG_SHIFT));
        if (x < -24 || x > 24)
            continue;
        if (!boxes_meet (0, 0, lb, x,
                (ph_i16) (((ph_i16) n->y << MAG_SHIFT) - lnd.y),
                NODE_BOX (n)))
            continue;
        if (lnd.crew == 0 || lnd.in_transit)
            return;
        if (LND_SCAN (n) == ENERGY_SCAN)
        {
            /* its world's pickupEnergy, each frame it is touched */
            if (lnd_pick_energy (k))
                node_taken (k);
            continue;
        }
        if (!pickup_mineral (k, n->amount))
            continue;
        node_taken (k);
    }
}

/* a shot against the elements and the nodes (CheckObjectCollision for a
 * stun bolt: it goes on past what it hit, to all it meets this frame) */
static void
shot_collide (lnd_obj *s)
{
    const ph_s8 *sb = lnd_spr_box[LS_SHOT + s->facing];
    ph_u8 i, k, value;
    lnd_obj *o;
    const lnd_node *n;
    ph_i16 sx = lnd_rel_x (s->x), x;

    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = &lnd_obj_pool[i];
        if (o == s || o->kind == LK_SHOT || o->kind == LK_EXPLOSION
                || (o->flags & LF_GONE))
            continue;
        x = lnd_rel_x (o->x);
        if (!boxes_meet (sx, s->y, sb, x, o->y, obj_box (o))
                || !shot_meets (s, sx, o, x))
            continue;
        s->flags |= LF_GONE;
        if (o->flags & LF_FINITE)
            continue;               /* a disaster */
        /* a creature (a canister's value: CreatureData[value]'s, as
         * UQM reads it) */
        value = LONIBBLE (C_VHP (o->hit_points ? o->mass
                : o->mass % LND_LIFE_TYPES));
        if (value)
        {
            /* shotCreature */
            if (o->hit_points)
            {
                lnd.events |= LE_HIT;
                if (--o->hit_points == 0)
                {
                    o->mass = value;
                    o->frame = 0;   /* (the canister's) */
                }
                else if (C_ATTR (o->mass) & SPEED_MASK)
                {
                    ph_u8 angle = FACING_TO_ANGLE (s->facing);

                    ph_velocity_delta (&o->vel,
                            ph_cosine (angle, WORLD_TO_VELOCITY (1)),
                            ph_sine (angle, WORLD_TO_VELOCITY (1)));
                    o->thrust_wait = 0;
                    o->flags |= LF_AWARE;
                }
                o->flash = FLASH_STEPS;
            }
            continue;
        }
        /* no value: the node goes (as a mineral below), if its world's
         * pickupLife says so */
        if (!lnd_pick_life (o->node))
            continue;
        node_taken (o->node);
        o->flags |= LF_GONE;
    }

    /* the nodes: a mineral is taken, with nothing picked up (UQM's
     * pickup with NumRetrieved 0); an energy node stops the bolt */
    for (k = 0, n = lnd_w.node; k < lnd_w.n_nodes; ++k, ++n)
    {
        if (lnd.node_gone[k] || LND_SCAN (n) == BIOLOGICAL_SCAN)
            continue;
        x = lnd_rel_x ((ph_i16) (n->x << MAG_SHIFT));
        if (x - sx < -24 || x - sx > 24)
            continue;
        if (!boxes_meet (sx, s->y, sb, x, (ph_i16) ((ph_i16) n->y << MAG_SHIFT),
                NODE_BOX (n)))
            continue;
        s->flags |= LF_GONE;
        if (LND_SCAN (n) == MINERAL_SCAN)
            node_taken (k);
    }
}

static void
check_collisions (void)
{
    ph_u8 i;
    lnd_obj *o;

    if (lnd_head == LND_NONE && lnd_w.n_nodes == 0)
        return;
    lander_collide ();
    /* the shots: they are at the head */
    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = &lnd_obj_pool[i];
        if (o->kind == LK_SHOT && !(o->flags & LF_GONE))
            shot_collide (o);
    }
}

/* --- ScrollPlanetSide ------------------------------------------------- */

static void
scroll_planet_side (ph_i16 dx, ph_i16 dy)
{
    ph_i16 y = (ph_i16) (lnd.y + dy);

    if (y < 0)
    {
        y = 0;
        dx = 0;
        ph_velocity_zero (&lnd.vel);
    }
    else if (y > LND_H - 1)
    {
        y = LND_H - 1;
        dx = 0;
        ph_velocity_zero (&lnd.vel);
    }
    lnd.y = y;
    lnd.x = (ph_i16) (lnd.x + dx);
    wrap_x (&lnd.x);

    build_object_list ();

    if (lnd.damage)
        --lnd.damage;

    if (lnd.offset == 0 && lnd.crew)
        check_collisions ();

    if (lnd.kill_crew)
        lnd_crew_hurt (LIGHTNING_DISASTER);
}

/* --- LanderFire, LanderExplosion -------------------------------------- */

static void
lander_fire (ph_u8 thrust)
{
    ph_u8 i = alloc_obj (), angle;
    lnd_obj *o;
    ph_i16 wdx = 0, wdy = 0;

    if (i == LND_NONE)
        return;
    o = &lnd_obj_pool[i];
    o->kind = LK_SHOT;
    o->mass = 1;
    o->life_span = 12;
    o->flags = LF_FINITE;
    o->x = lnd.x;
    o->y = lnd.y;
    o->facing = lnd.facing;
    if (thrust)
        ph_velocity_get_current (&lnd.vel, &wdx, &wdy);
    angle = FACING_TO_ANGLE (lnd.facing);
    ph_velocity_set_components (&o->vel,
            (ph_i16) (ph_cosine (angle, WORLD_TO_VELOCITY (2 * 3)) + wdx),
            (ph_i16) (ph_sine (angle, WORLD_TO_VELOCITY (2 * 3)) + wdy));
    insert_head (i);
    lnd.events |= LE_SHOOTS;
}

static ph_u8
lander_explosion (void)
{
    ph_u8 i = alloc_obj ();
    lnd_obj *o;

    if (i == LND_NONE)
        return 0;
    o = &lnd_obj_pool[i];
    o->kind = LK_EXPLOSION;
    o->flags = LF_FINITE;
    o->x = lnd.x;
    o->y = lnd.y;
    o->turn_wait = MAKE_BYTE (2, 2);
    o->life_span = EXPLOSION_LIFE * 3;
    o->frame = LND_EXPL_FRAME;
    insert_head (i);
    return 1;
}

/* the lander's velocity along its facing */
static void
lander_velocity (void)
{
    ph_u8 angle = FACING_TO_ANGLE (lnd.facing);
    ph_i16 speed = lnd.speed_up ? WORLD_TO_VELOCITY (2 * 14)
            : WORLD_TO_VELOCITY (2 * 8);

    ph_velocity_set_components (&lnd.vel,
            (ph_i16) (ph_cosine (angle, speed) / LANDER_SPEED_DENOM),
            (ph_i16) (ph_sine (angle, speed) / LANDER_SPEED_DENOM));
}

/* --- DoPlanetSide ----------------------------------------------------- */

/* 0: DoPlanetSide returns FALSE */
static ph_u8
do_planet_side (ph_u8 input)
{
    ph_i16 dx = 0, dy = 0;

    if (lnd.crew && ((input & LI_LEAVE) || lnd.in_transit))
        return 0;
    if (!lnd.crew && !lnd.damage)
    {
        /* dead, the damage shown: the explosion */
        if (lnd.explosion > EXPLOSION_LIFE + EXPLOSION_WAIT_FRAMES)
            return 0;
        if (lnd.explosion > EXPLOSION_LIFE)
            ++lnd.explosion;
        else if (lnd.explosion == 0 && lander_explosion ())
            ++lnd.explosion;
    }
    else if (lnd.crew)
    {
        if (lnd.turn_wait)
            --lnd.turn_wait;
        else if (input & (LI_LEFT | LI_RIGHT))
        {
            lnd.facing = NORMALIZE_FACING (input & LI_LEFT
                    ? lnd.facing - 1 : lnd.facing + 1);
            lander_velocity ();
            lnd.turn_wait = SHUTTLE_TURN_WAIT;
        }
        if (input & LI_UP)
            ph_velocity_get_next (&lnd.vel, &dx, &dy);
        if (lnd.weapon_wait)
            --lnd.weapon_wait;
        else if (input & LI_FIRE)
        {
            lander_fire ((ph_u8) (input & LI_UP));
            lnd.weapon_wait = SHUTTLE_FIRE_WAIT;
            if (lnd.shot_up)
                lnd.weapon_wait >>= 1;
        }
    }
    scroll_planet_side (dx, dy);
    return 1;
}

/* --- PlanetSide ------------------------------------------------------- */

void
lnd_start (void)
{
    static const ph_u8 tectonics_tab[8] = { 0, 0, 3, 6, 12, 24, 48, 96 };
    static const ph_u8 weather_tab[8] = { 0, 0, 3, 6, 9, 18, 36, 72 };
    static const ph_u8 fire_tab[8] = { 0, 0, 3, 6, 12, 36, 72, 144 };
    static const ph_i16 fire_temp[7] = { 50, 100, 150, 250, 350, 550, 800 };
    ph_u8 i, k, n;
    ph_i16 d;
    lnd_obj *o;
    const lnd_node *nd;

    memset (&lnd, 0, sizeof lnd);
    list_init ();
    lnd.in_transit = 1;
    lnd.tectonics_chance = tectonics_tab[lnd_w.tectonics & 7];
    lnd.weather_chance = weather_tab[lnd_w.weather & 7];
    for (i = 0; i < 7 && lnd_w.temperature >= fire_temp[i]; ++i)
        ;
    lnd.fire_chance = fire_tab[i];
    lnd.shields = GET_GAME_STATE (LANDER_SHIELDS);
    lnd.speed_up = GET_GAME_STATE (IMPROVED_LANDER_SPEED);
    lnd.cargo_up = GET_GAME_STATE (IMPROVED_LANDER_CARGO);
    lnd.shot_up = GET_GAME_STATE (IMPROVED_LANDER_SHOT);
    lnd.max_element_level = MAX_SCROUNGED;
    if (lnd.cargo_up)
        lnd.max_element_level <<= 1;
    if (lnd_w.free_space < lnd.max_element_level)
        lnd.max_element_level = lnd_w.free_space;

    /* GeneratePlanetSide's creatures: the list in its order (the
     * biological nodes come first, each from its last) */
    for (k = 0, nd = lnd_w.node; k < lnd_w.n_nodes; ++k, ++nd)
    {
        if (LND_SCAN (nd) != BIOLOGICAL_SCAN)
            continue;
        i = alloc_obj ();
        if (i == LND_NONE)
            break;
        o = &lnd_obj_pool[i];
        o->kind = LK_LIFE;
        o->node = k;
        o->type = o->mass = nd->type;
        o->hit_points = HINIBBLE (C_VHP (nd->type));
        o->turn_wait = MAKE_BYTE (4, 4);
        o->frame = (ph_u8) (nd->amount & 3);
        o->x = (ph_i16) ((ph_i16) nd->x << MAG_SHIFT);
        o->y = (ph_i16) ((ph_i16) nd->y << MAG_SHIFT);
        put_obj (i);
    }

    lnd.facing = NORMALIZE_FACING (TFB_Random ());
    /* AnimateLanderWarmup: the crew moves in */
    for (n = 0; n < NUM_CREW && g_uqm.crew_enlisted; ++n)
    {
        --g_uqm.crew_enlisted;
        ++lnd.crew;
    }
    /* InitPlanetSide: the jitter */
    lnd.x = (ph_i16) (lnd_w.land_x - (RANDOM_MISS
            - (ph_i16) (TFB_Random () % (RANDOM_MISS << 1))));
    wrap_x (&lnd.x);
    lnd.y = (ph_i16) (lnd_w.land_y - (RANDOM_MISS
            - (ph_i16) (TFB_Random () % (RANDOM_MISS << 1))));
    clamp_y (&lnd.y);
    SET_GAME_STATE (PLANETARY_LANDING, 1);

    /* LandingTakeoffSequence's offsets */
    d = 0;
    for (n_ofs = 0; n_ofs < 20 && d < DISTANCE_COVERED; ++n_ofs)
    {
        d = (ph_i16) (d + n_ofs + 1);
        landing_ofs[n_ofs] = (ph_i16) -d;
    }
    lnd.phase = LP_LANDING;
    lnd.phase_step = 0;
    lnd.offset = (ph_i16) -(SURFACE_HEIGHT / 2 + 10);
}

ph_u8
lnd_step (ph_u8 input)
{
    lnd.events = 0;
    ++lnd.steps;
    switch (lnd.phase)
    {
        case LP_LANDING:
            /* IdlePlanetSide (ONE_SECOND), then the descent */
            if (lnd.phase_step < IDLE_LAND)
                lnd.offset = (ph_i16) -(SURFACE_HEIGHT / 2 + 10);
            else
                lnd.offset = landing_ofs[n_ofs - 1
                        - (lnd.phase_step - IDLE_LAND)];
            scroll_planet_side (0, 0);
            if (++lnd.phase_step == IDLE_LAND + n_ofs)
            {
                lnd.in_transit = 0;
                lnd.offset = 0;
                lnd.phase = LP_PLAY;
                /* DoPlanetSide's first call: the velocity, no frame */
                lnd.turn_wait = lnd.weapon_wait = 0;
                lander_velocity ();
            }
            return 1;
        case LP_PLAY:
            if (do_planet_side (input))
                return 1;
            if (!lnd.crew)
            {
                lnd.phase = LP_DONE;
                return 0;
            }
            lnd.in_transit = 1;
            lnd.phase = LP_TAKEOFF;
            lnd.phase_step = 0;
            /* (fall through to the first take-off frame) */
        case LP_TAKEOFF:
            if (lnd.phase_step < n_ofs)
                lnd.offset = landing_ofs[lnd.phase_step];
            else
                lnd.offset = (ph_i16) -(SURFACE_HEIGHT / 2 + 10);
            scroll_planet_side (0, 0);
            if (++lnd.phase_step == n_ofs + IDLE_OFF)
            {
                lnd.phase = LP_DONE;
                return 0;
            }
            return 1;
        default:
            return 0;
    }
}

void
lnd_finish (void)
{
    ph_u8 i;

    if (lnd.crew == 0)
    {
        if (g_uqm.landers)
            --g_uqm.landers;
        return;
    }
    g_uqm.crew_enlisted = (ph_u16) (g_uqm.crew_enlisted + lnd.crew);
    if (lnd.element_level)
        for (i = 0; i < 8; ++i)
        {
            g_uqm.elements[i] = (ph_u16) (g_uqm.elements[i]
                    + lnd.element_amounts[i]);
            g_uqm.element_mass = (ph_u16) (g_uqm.element_mass
                    + lnd.element_amounts[i]);
        }
    g_uqm.bio_mass = (ph_u16) (g_uqm.bio_mass + lnd.bio_level);
}

ph_u16
lnd_checksum (void)
{
    ph_u16 s = 0x4C4E;
    ph_u8 i;
    const lnd_obj *o;

#define MIX(v) (s = (ph_u16) (((s << 3) | (s >> 13)) ^ (ph_u16) (v)))
    MIX (lnd.x);
    MIX (lnd.y);
    MIX (lnd.facing | lnd.crew << 8);
    MIX (lnd.element_level);
    MIX (lnd.bio_level);
    MIX (lnd.phase | lnd.damage << 8);
    MIX (lnd.explosion);
    MIX ((ph_u16) lnd.taken[0] ^ (ph_u16) lnd.taken[2]);
    MIX ((ph_u16) g_uqm.seed);
    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = &lnd_obj_pool[i];
        MIX (o->kind | o->frame << 8);
        MIX (o->x);
        MIX (o->y);
        MIX (o->hit_points | o->life_span << 8);
    }
#undef MIX
    return s;
}
