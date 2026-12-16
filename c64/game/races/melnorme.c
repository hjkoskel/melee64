/*
 *  melnorme.c - Melnorme Trader (race64.h), from UQM melnorme/melnorme.c
 *  (GPL).
 *
 *  Weapon (5 energy): the pump-up blaster.  While fire is held the shot
 *  sits at the nose (24 UQM px) and every 72 frames its damage doubles,
 *  2 / 4 / 8 / 16; on release it flies at 45 px per frame for 10
 *  frames (pump_up_postprocess).
 *  Special (20 energy): the confusion pulse (speed 30 px, life 20, 200
 *  hit points).  A ship it hits turns one way, chosen at random, and
 *  can't use its special for 400 frames (confusion_collision,
 *  confuse_preprocess: race_pre in race64.c).
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "rdraw.h"

#define MELNORME_OFFSET 24
#define PUMPUP_SPEED    DISPLAY_TO_WORLD (45)
#define PUMPUP_LIFE     10
#define PUMPUP_DAMAGE   2
#define LEVEL_COUNTER   72
#define MAX_PUMP        4
#define CMISSILE_SPEED  DISPLAY_TO_WORLD (30)
#define CMISSILE_LIFE   20
#define CMISSILE_HITS   200
#define CMISSILE_OFFSET 4
#define CONFUSE_FRAMES  (400 / 2)           /* xs.confuse counts by 2 */

#define R_PUMP  0                           /* xs.r: charging shot + 1 */
#define R_HELD  1                           /*       fire held now     */

static const ph_u8 pump_col[MAX_PUMP] = { C_LTRED, C_ORANGE, C_YELLOW, C_WHITE };

static ph_u8 pre (ph_u8 side, ph_u8 in)
{
    g_battle.xs[side].r[R_HELD] = (ph_u8) (in & B64_WEAPON);
    return in;
}

static ph_u8 fire (ph_u8 side)
{
    b64_element *w;
    if (g_battle.xs[side].r[R_PUMP])
        return 0;
    w = b64_spawn (side, FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            MELNORME_OFFSET, 0, PUMPUP_LIFE);
    if (w == NULL)
        return 0;
    w->flags = EF_RACE;                     /* no EF_FINITE while charging */
    w->damage = w->hit_points = PUMPUP_DAMAGE;
    w->shape = SH_BIG;
    w->color = pump_col[0];
    w->aux = 0;                             /* pump level */
    w->track_wait = LEVEL_COUNTER;
    g_battle.xs[side].r[R_PUMP] = (ph_u8) (w - g_battle.el + 1);
    return 1;
}

/* pump_up_postprocess */
static void post (ph_u8 side)
{
    b64_xship *x = &g_battle.xs[side];
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_element *w, *me;
    ph_u8 angle;
    if (!x->r[R_PUMP])
        return;
    w = &g_battle.el[x->r[R_PUMP] - 1];
    if (w->type != EL_WEAPON || w->side != side || (w->flags & EF_FINITE))
    {
        x->r[R_PUMP] = 0;                   /* shot down */
        return;
    }
    me = B64_EL (&g_battle, s->elem);
    angle = FACING_TO_ANGLE (s->facing);
    if (x->r[R_HELD])
    {
        b64_place (w, (ph_i16) (me->x + ph_cosine (angle,
                    DISPLAY_TO_WORLD (MELNORME_OFFSET))),
                (ph_i16) (me->y + ph_sine (angle,
                    DISPLAY_TO_WORLD (MELNORME_OFFSET))));
        if (--w->track_wait == 0)
        {
            if (w->aux < MAX_PUMP - 1)
            {
                ++w->aux;
                w->color = pump_col[w->aux];
            }
            w->track_wait = LEVEL_COUNTER;
        }
        w->damage = w->hit_points = (ph_u8) (PUMPUP_DAMAGE << w->aux);
        s->weapon_counter = 2;              /* no second shot meanwhile */
        return;
    }
    /* released */
    w->flags = EF_FINITE | EF_RACE;
    w->life = w->life0 = PUMPUP_LIFE;
    w->angle = angle;
    ph_velocity_set_angle (&w->vel, PUMPUP_SPEED, angle);
    x->r[R_PUMP] = 0;
}

static ph_u8 special (ph_u8 side)
{
    b64_element *w = b64_spawn (side,
            FACING_TO_ANGLE (B64_SHIP (&g_battle, side)->facing),
            CMISSILE_OFFSET, CMISSILE_SPEED, CMISSILE_LIFE);
    if (w == NULL)
        return 0;
    w->damage = 0;
    w->hit_points = CMISSILE_HITS;
    w->shape = SH_PLASMA;
    w->color = C_PURPLE;                    /* damage 0: confusion */
    return 1;
}

/* confusion_collision: the ship it hits is confused */
static ph_u8 hit (b64_element *w, b64_element *t)
{
    b64_xship *x;
    if (w->damage || t->type != EL_SHIP)
        return 0;                           /* a pump-up shot */
    x = &g_battle.xs[t->side];
    x->confuse = CONFUSE_FRAMES;
    x->confuse_dir = (b64_rand (&g_battle) & 1) ? B64_RIGHT : B64_LEFT;
    w->type = EL_FREE;
    return 1;
}

/* melnorme_intelligence, reduced: hold a charge until the enemy is lined
 * up; confuse it when it is in front and not confused already */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    b64_xship *x = &g_battle.xs[side];
    in &= (ph_u8) ~B64_SPECIAL;
    if (x->r[R_PUMP] && (ai_err > 2 || ai_ds > 220)
            && g_battle.el[x->r[R_PUMP] - 1].aux < MAX_PUMP - 1)
        in |= B64_WEAPON;                   /* keep charging */
    if (ai_err < 4 && ai_ds < 200 && !g_battle.xs[side ^ 1].confuse)
        in |= B64_SPECIAL;
    return in;
}

/* UQM shows a confused ship in a swirl: two dots circling the enemy
 * while it is confused (drawing only) */
static const ph_u8 m_dot[2] = { 0xC0, 0xC0 };

static void draw (ph_u8 side)
{
    const b64_ship *o = B64_SHIP (&g_battle, side ^ 1);
    const b64_element *e;
    ph_u8 a, r;
    if (!g_battle.xs[side ^ 1].confuse || !o->active || o->boom
            || o->hyper || o->cloaked)
        return;
    e = B64_EL (&g_battle, o->elem);
    a = (ph_u8) (g_battle.frame >> 1);
    r = (ph_u8) (e->radius + 3);
    rd_ring (e, a, r, m_dot, 2, C_PURPLE);
    rd_ring (e, (ph_u8) (a + 8), r, m_dot, 2, C_LTBLUE);
}

/* victory ditty (UQM, CC BY-NC-SA 2.5; tools/mod2sid.py) */
#include "../../data/music/ditty13.h"

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_melnorme =
{
    NULL, NULL, pre, fire, special, post, NULL, hit, NULL, NULL, ai, ditty_13, draw
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
