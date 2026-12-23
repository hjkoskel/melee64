/*
 *  flagship.c - the campaign's flagship (race64.h), from UQM
 *  ships/sis_ship/sis_ship.c (GPL): its battle form, built from the
 *  SIS's modules (g_sis, the campaign's copy of the game state's).
 *
 *  The build (init_sis: InitModuleSlots, InitWeaponSlots, InitDriveSlots,
 *  InitJetSlots), as it enters:
 *    crew pods: 50 crew each, + 1 (the captain); dynamos: energy every
 *    2 frames sooner (to 4); Shiva furnaces: +1 energy; thrusters: +2
 *    speed, a shorter thrust wait; jets: a turn 2 frames sooner;
 *    tracking systems (3 count): the shots home, the weapon costs 3
 *    more each; point-defense lasers (8 count): the special.
 *  Weapon: the guns of the nose, spread (two), side (two) and tail
 *  slots, all at once; a gun 1, blaster 2, cannon 3: damage and hits 2,
 *  4, 6, life 12, 15, 18, each costing twice its level in energy.
 *  Special: the point-defense lasers shoot down the enemy's shots and
 *  fighters within 100 UQM px (as the Earthling's, races/earthling.c;
 *  UQM's also hit ships and asteroids), costing 4 energy a laser.
 *  The crew: more than the crew field holds (the build's, at most
 *  MAX_CREW_SIZE 42) waits in g_sis.reserve and fills it up before each
 *  hit.
 *
 *  Strict C89.
 */

#include "../race64.h"
#include "../ai64.h"
#include "../weapons64.h"
#include "../gstate64.h"

#define MAX_CREW_SIZE   42          /* element.h                       */
#define MAX_TRACKING    3
#define MAX_DEFENSE     8
#define SIS_VERT_OFFSET 28          /* UQM display px                  */
#define SIS_HORZ_OFFSET 20
#define BLASTER_OFFSET  8
#define BLASTER_LIFE    12
#define LASER_RANGE     100

/* the xs registers: the trackers' turn wait, the point-defense level */
#define R_TRACK 0
#define R_DEF   1

static void enter (ph_u8 side)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    b64_ship_desc *d = side ? &g_battle.sd[1] : &g_battle.sd[0];
    b64_xship *x = side ? &g_battle.xs[1] : &g_battle.xs[0];
    ph_u8 i, m, trackers = 0, defense = 0, thrusters = 0;
    ph_u16 max_crew = 0;

    /* InitModuleSlots */
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        switch (g_sis.module[i])
        {
            case CREW_POD:
                max_crew += CREW_POD_CAPACITY;
                break;
            case TRACKING_SYSTEM:
                ++trackers;
                break;
            case ANTIMISSILE_DEFENSE:
                ++defense;
                break;
            case SHIVA_FURNACE:
                ++d->energy_regen;
                break;
            case DYNAMO_UNIT:
                d->energy_wait = (ph_u8) (d->energy_wait - 2);
                if ((signed char) d->energy_wait < 4)
                    d->energy_wait = 4;
                break;
        }
    if (trackers > MAX_TRACKING)
        trackers = MAX_TRACKING;
    d->weapon_cost = (ph_u8) (d->weapon_cost + trackers * 3);
    x->r[R_TRACK] = (ph_u8) ((4 - trackers) & 3);
    if (defense > MAX_DEFENSE)
        defense = MAX_DEFENSE;
    x->r[R_DEF] = defense;
    d->special_cost = (ph_u8) (defense << 2);
    /* InitWeaponSlots: the energy (the guns: fire) */
    for (i = 0; i < 4; ++i)
    {
        m = g_sis.module[i == 3 ? 0 : NUM_MODULE_SLOTS - 1 - i];
        if (m >= GUN_WEAPON && m <= CANNON_WEAPON)
            d->weapon_cost = (ph_u8) (d->weapon_cost
                    + (m - (GUN_WEAPON - 1)) * 2);
    }
    /* InitDriveSlots, InitJetSlots */
    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        if (g_sis.drive[i] == FUSION_THRUSTER)
            ++thrusters;
    d->max_thrust = (ph_u8) (d->max_thrust + thrusters * 2);
    d->thrust_wait = (ph_u8) (d->thrust_wait - (thrusters >> 1));
    d->max_thrust = (ph_u8) ((d->max_thrust / d->thrust_inc + 1)
            * d->thrust_inc);
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        if (g_sis.jet[i] == TURNING_JETS)
            d->turn_wait = (ph_u8) (d->turn_wait - 2);

    /* the crew (with the captain) */
    ++max_crew;
    d->max_crew = (ph_u8) (max_crew > MAX_CREW_SIZE ? MAX_CREW_SIZE
            : max_crew);
    s->crew = (ph_u8) (g_sis.crew > d->max_crew ? d->max_crew : g_sis.crew);
    g_sis.reserve = (ph_u16) (g_sis.crew - s->crew);
    B64_EL (&g_battle, s->elem)->hit_points = s->crew;
}

/* a gun of level gun (1..3) at facing f, offset off (UQM px) */
static void blaster (ph_u8 side, ph_u8 f, ph_u8 off, ph_u8 gun)
{
    static const ph_u8 shape[3] = { SH_SMALL, SH_DOT, SH_BIG };
    static const ph_u8 color[3] = { C_YELLOW, C_LTRED, C_WHITE };
    b64_element *w;
    ph_u8 nt = g_battle.xs[side].r[R_TRACK];

    w = b64_spawn (side, FACING_TO_ANGLE (f & 15), off,
            DISPLAY_TO_WORLD (24),
            (ph_u16) (BLASTER_LIFE + (BLASTER_LIFE >> 2) * (gun - 1)));
    if (w == NULL)
        return;
    w->damage = (ph_u8) (2 * gun);
    w->hit_points = (ph_u8) (2 * gun);
    w->shape = shape[gun - 1];
    w->color = color[gun - 1];
    w->flags = EF_FINITE;
    if (nt)
    {
        w->flags |= EF_HOMING;
        w->track_reset = w->track_wait = nt;
    }
}

/* the guns of the nose, spread, side and tail slots (initialize_blasters) */
static ph_u8 fire (ph_u8 side)
{
    ph_u8 f = B64_SHIP (&g_battle, side)->facing, i, m, n = 0;

    for (i = 0; i < 4; ++i)
    {
        m = g_sis.module[i == 3 ? 0 : NUM_MODULE_SLOTS - 1 - i];
        if (m < GUN_WEAPON || m > CANNON_WEAPON)
            continue;
        m = (ph_u8) (m - (GUN_WEAPON - 1));
        ++n;
        switch (i)
        {
            case 0:                 /* nose */
                blaster (side, f, SIS_VERT_OFFSET + BLASTER_OFFSET, m);
                break;
            case 1:                 /* spread */
                blaster (side, (ph_u8) (f + 1),
                        SIS_VERT_OFFSET + BLASTER_OFFSET, m);
                blaster (side, (ph_u8) (f - 1),
                        SIS_VERT_OFFSET + BLASTER_OFFSET, m);
                break;
            case 2:                 /* side */
                blaster (side, (ph_u8) (f + 4),
                        SIS_HORZ_OFFSET + BLASTER_OFFSET, m);
                blaster (side, (ph_u8) (f - 4),
                        SIS_HORZ_OFFSET + BLASTER_OFFSET, m);
                break;
            default:                /* tail */
                blaster (side, (ph_u8) (f + 8),
                        SIS_VERT_OFFSET + BLASTER_OFFSET, m);
                break;
        }
    }
    return n;                       /* (no guns: nothing to pay) */
}

/* the point-defense lasers: 1 = something was shot down (pays) */
static ph_u8 special (ph_u8 side)
{
    b64_battle *b = &g_battle;
    b64_element *ship = B64_EL (b, B64_SHIP (b, side)->elem);
    b64_element *e, *end = b->el + B64_MAX_ELEMENTS;
    ph_u8 hit = 0;

    if (!b->xs[side].r[R_DEF])
        return 0;
    for (e = b->el; e != end; ++e)
    {
        if ((e->type != EL_WEAPON && e->type != EL_FIGHTER)
                || e->side == side)
            continue;
        if (b64_dist (ship, e) <= LASER_RANGE)
        {
            b64_add_line (ship, e->x, e->y, C_ORANGE);
            weapons64_spawn_blast (b, e->x, e->y);
            e->type = EL_FREE;
            hit = 1;
        }
    }
    return hit;
}

/* the crew waiting in the reserve fills the crew field up first */
static ph_u8 damage (ph_u8 side, ph_u8 dmg)
{
    b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 take = (ph_u8) (s->d->max_crew - s->crew);

    if (take > g_sis.reserve)
        take = (ph_u8) g_sis.reserve;
    s->crew = (ph_u8) (s->crew + take);
    g_sis.reserve = (ph_u16) (g_sis.reserve - take);
    return dmg;
}

/* sis_intelligence, simplified: the lasers when a shot comes close */
static ph_u8 ai (ph_u8 side, ph_u8 in)
{
    if (g_battle.xs[side].r[R_DEF] && ai_thr < 90)
        in |= B64_SPECIAL;
    return in;
}

#ifdef __CC65__
#pragma rodata-name (push, "RHDR")
#endif
const b64_race_ops race_flagship =
{
    NULL, enter, NULL, fire, special, NULL, NULL, NULL, damage, NULL, ai,
    NULL, NULL
};
#ifdef __CC65__
#pragma rodata-name (pop)
#endif
