/*
 *  grpinit64.c - the battle groups at a system's entry (grp64.h):
 *  grpinfo.c's BuildGroups and GetGroupInfo (GROUP_INIT_IP), the
 *  default generator's initNpcs, reinitNpcs, uninitNpcs
 *  (gendefault.c) and the special systems' (gencol.c, genmel.c,
 *  gensam.c, genshof.c, gensol.c, genutw.c, genzfpscout.c, genzoq.c),
 *  with solarsys.c's part around them.  Statement for statement where
 *  the random numbers are drawn (the solar system oracle holds it to
 *  UQM's).
 *
 *  SOLARSYS runs it only as it starts (ss_enter): in the RAM its bitmap
 *  takes after (prg.cfg ENTRY; the check build loads it again for each
 *  system, game/sstest64.c).  grp_uninit_npcs, at the system's end, is
 *  grp64.c's.
 *
 *  Strict C89.
 */

#include "grp64.h"

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name ("ENTCODE")
#pragma rodata-name ("ENTDATA")
#endif

/* races.h RACE_INTERPLANETARY_PERCENT, RACE_ENCOUNTER_MAKEUP */
static const ph_u8 ip_percent[NUM_AVAILABLE_RACES] = {
    0, 0, 0, 20, 20, 0, 10, 20, 20, 20, 20, 40,
    0, 20, 60, 20, 5, 20, 40, 0, 0, 40, 40, 0
};
static const ph_u8 makeup[NUM_AVAILABLE_RACES] = {
    0x51, 0, 0, 0x51, 0x51, 0, 0x51, 0x51, 0x51, 0x51, 0x51, 0x51,
    0x11, 0x51, 0x51, 0x51, 0x11, 0x51, 0x51, 0x51, 0, 0x51, 0x51, 0
};
/* BuildGroups' HomeWorld: the races always there */
static const ph_u8 home_world[NUM_AVAILABLE_RACES] = {
    0, 0, 0, ORZ_DEFINED, PKUNK_DEFINED, 0, SPATHI_DEFINED, SUPOX_DEFINED,
    THRADD_DEFINED, UTWIG_DEFINED, VUX_DEFINED, YEHAT_DEFINED, 0,
    DRUUGE_DEFINED, ILWRATH_DEFINED, MYCON_DEFINED, 0, UMGAH_DEFINED, 0,
    ZOQFOT_DEFINED, 0, 0, 0, 0
};

#define CUR_INDEX (g_sys.star->index)

/* --- GetGroupInfo (offset, GROUP_INIT_IP) ---------------------------- */

static ph_u8
fresh (void)
{
    ph_u16 month = g_uqm.grp_month, day = g_uqm.grp_day,
            year = g_uqm.grp_year;

    return ValidateEvent (ABSOLUTE_EVENT, &month, &day, &year);
}

ph_u8
GetGroupInfoInit (ph_u16 offset)
{
    ph_u8 *h, *r, which, n, task, group_loc, g;
    ph_u32 rand_val;
    ph_i16 ox, oy;
    ph_u8 angle;

    grp_n = 0;                      /* ReinitQueue (ip_group_q) */
    /* the requested groups valid for this system and still current */
    if (offset == GROUPS_RANDOM
            && (g_uqm.grp_star != g_sys.star_k || !fresh ()))
    {
        grp_random_wipe ();         /* (out of date) */
        return 0;
    }

    /* into ip_group_q, and on their missions */
    h = grp_header (offset);
    if (!h)
        return 0;                   /* (the file's: never) */
    for (which = 1; which <= h[2]; ++which)
    {
        r = grp_group (h, which);
        n = (ph_u8) (r[1] & GF_SHIPS);
        if ((r[1] & GF_GONE) || !n)
            continue;               /* not there; dead */
        g = BuildGroup (r[0]);
        if (g == 0xFF)
            break;
        grp_id[g] = which;
        grp_in_system[g] = 1;

        rand_val = TFB_Random ();
        task = (ph_u8) ((ph_u8) rand_val % ON_STATION);
        if (task == FLEE)
            task = ON_STATION;
        grp_orbit_pos[g] = NORMALIZE_FACING ((ph_u8) (rand_val >> 16));

        group_loc = g_sys.sun.NumPlanets;
        if (group_loc == 1 && task == EXPLORE)
            task = IN_ORBIT;
        else if (group_loc)         /* (UQM divides by it) */
            group_loc = (ph_u8) ((ph_u8) (rand_val >> 8) % group_loc + 1);
        grp_dest_loc[g] = group_loc;
        rand_val = TFB_Random ();
        ox = (ph_i16) ((ph_u16) rand_val % 10000 - 5000);
        oy = (ph_i16) ((ph_u16) (rand_val >> 16) % 10000 - 5000);
        if (task == EXPLORE)
            grp_set_w (GRP_W_COUNTER, g, (ph_u16) (((ph_u16) TFB_Random ()
                    % MAX_REVOLUTIONS) << FACING_SHIFT));
        else if (task == ON_STATION)
        {
            planetOuterLocation ((ph_u8) (group_loc - 1), &ox, &oy);
            angle = FACING_TO_ANGLE (grp_orbit_pos[g] + 1);
            ox = (ph_i16) (ox + COSINE (angle, STATION_RADIUS));
            oy = (ph_i16) (oy + SINE (angle, STATION_RADIUS));
            group_loc = 0;
        }
        grp_set_w (GRP_W_X, g, (ph_u16) ox);
        grp_set_w (GRP_W_Y, g, (ph_u16) oy);
        grp_task[g] = task;
        grp_sys_loc[g] = group_loc;
    }

    if (offset != GROUPS_RANDOM)
        grp_random_wipe ();         /* InitGroupInfo (FALSE) */
    else if (fresh ())
        return 1;                   /* (even with none left) */
    return grp_n != 0;
}

/* --- BuildGroups ------------------------------------------------------ */

void
BuildGroups (void)
{
    ph_u8 index, best_index = 0, which_group, num_groups, i, home[2];
    ph_u16 best_percent = 0, percent, radius;
    ph_i16 dx, dy;
    ph_u32 d_squared, rand_val;
    const fleet64 *f;

    /* the Utwig and the Supox on their mission: no new groups */
    index = GET_GAME_STATE (UTWIG_SUPOX_MISSION);
    home[0] = home[1] = 1;
    if (index > 1 && index < 5)
        home[0] = home[1] = 0;

    for (index = 0, f = g_uqm.fleet; index < NUM_AVAILABLE_RACES;
            ++index, ++f)
    {
        percent = ip_percent[index];
        if (index == SLYLANDRO_SHIP)
            percent = (ph_u16) (percent
                    * GET_GAME_STATE (SLYLANDRO_MULTIPLIER));
        radius = f->actual_strength;
        if (!radius || !percent)
            continue;
        i = home_world[index];
        if ((index == UTWIG_SHIP && !home[0])
                || (index == SUPOX_SHIP && !home[1]))
            i = 0;
        if (i && CUR_INDEX == i)
        {   /* the homeworld's: always ships there; the loop ends */
            best_index = index;
            best_percent = 70;
            if (i == SPATHI_DEFINED || i == SUPOX_DEFINED)
                best_percent = 2;
            break;
        }

        if (radius == INFINITE_RADIUS)
            radius = (MAX_X_UNIVERSE + 1) << 1;
        else
            radius = (ph_u16) ((radius * SPHERE_RADIUS_INCREMENT) >> 1);
        dx = (ph_i16) (g_sys.star->x - f->loc_x);
        if (dx < 0)
            dx = (ph_i16) -dx;
        dy = (ph_i16) (g_sys.star->y - f->loc_y);
        if (dy < 0)
            dy = (ph_i16) -dy;
        if ((ph_u16) dx < radius && (ph_u16) dy < radius
                && (d_squared = (ph_u32) dx * (ph_u16) dx
                + (ph_u32) dy * (ph_u16) dy)
                < (ph_u32) radius * radius)
        {
            /* (the chance falls with the distance from the homeworld,
             * but for the Slylandro probes, everywhere) */
            if (f->actual_strength != INFINITE_RADIUS)
                percent = (ph_u16) (70 - (ph_u16) ((ph_u32) square_root
                        (d_squared) * 60 / radius));

            rand_val = TFB_Random ();
            if ((ph_i16) ((ph_u16) rand_val % 100) < (ph_i16) percent
                    && (best_percent == 0
                    || (ph_u16) (rand_val >> 16) % (percent + best_percent)
                    < percent))
            {
                if (f->actual_strength == INFINITE_RADIUS)
                    percent = 4;    /* (the probes: at most 4%) */
                best_percent = percent;
                best_index = index;
            }
        }
    }

    if (best_percent)
    {
        which_group = 0;
        num_groups = (ph_u8) ((ph_u16) TFB_Random ()
                % (best_percent >> 1) + 1);
        i = home_world[best_index];
        if ((best_index == UTWIG_SHIP && !home[0])
                || (best_index == SUPOX_SHIP && !home[1]))
            i = 0;
        if (num_groups > MAX_BATTLE_GROUPS)
            num_groups = MAX_BATTLE_GROUPS;
        else if (num_groups < 5 && i && CUR_INDEX == i)
            num_groups = 5;
        do
        {
            for (index = (ph_u8) (makeup[best_index] >> 4); index;
                    --index)
                if (index <= (makeup[best_index] & 0x0F)
                        || (ph_u16) TFB_Random () % 100 < 50)
                    CloneShipFragment (best_index, 0);
            PutGroupInfo (GROUPS_RANDOM, ++which_group);
            npc_reinit ();
        } while (--num_groups);
    }

    GetGroupInfoInit (GROUPS_RANDOM);
}

/* --- the generators' hooks ------------------------------------------- */

/* gendefault.c */
static void
default_init (void)
{
    if (!GetGroupInfoInit (g_uqm.grp_ref))
    {
        g_uqm.grp_ref = 0;
        BuildGroups ();
    }
}

/* off out of the system (the flags but REFORM_GROUP dropped) */
static void
flee (ph_u8 i)
{
    grp_task[i] = (ph_u8) ((grp_task[i] & REFORM_GROUP)
            | FLEE | IGNORE_FLAGSHIP);
    grp_dest_loc[i] = 0;
}

static void
check_yehat_rebellion (void)
{
    ph_u8 i;

    if (!GET_GAME_STATE (YEHAT_CIVIL_WAR) || g_sys.enc_race >= 0)
        return;
    for (i = 0; i < grp_n; ++i)
        if (grp_race[i] == YEHAT_SHIP && (grp_task[i] & IGNORE_FLAGSHIP))
            flee (i);
}

static void
default_reinit (void)
{
    GetGroupInfo (GROUPS_RANDOM, GROUP_LOAD_IP);
    check_yehat_rebellion ();
}

/* a defined group of one ship: made once, its offset in game state
 * var (GRPOFFS) */
static void
defined_one (ph_u16 var, ph_u8 race)
{
    g_uqm.grp_ref = (ph_u16) GET_GAME_STATE_32 (var);
    if (!g_uqm.grp_ref)
    {
        CloneShipFragment (race, 0);
        g_uqm.grp_ref = PutGroupInfo (GROUPS_ADD_NEW, 1);
        npc_reinit ();
        SET_GAME_STATE_32 (var, g_uqm.grp_ref);
    }
}

/* the first group (genshof.c check_old_shofixti, gensol.c check_probe,
 * genzfpscout.c): REFORM_GROUP (a collision with the flagship) sends
 * it away */
static ph_u8
first_reformed (ph_u8 race)
{
    return (ph_u8) (g_uqm.grp_ref && grp_n && grp_race[0] == race
            && (grp_task[0] & REFORM_GROUP));
}

static void
check_old_shofixti (void)
{
    if (first_reformed (SHOFIXTI_SHIP) && GET_GAME_STATE (SHOFIXTI_RECRUITED))
        flee (0);
}

/* the first group in orbit of planet p (gencol.c, gensol.c
 * init_probe) */
static void
first_in_orbit (ph_u8 p)
{
    grp_task[0] = IN_ORBIT;
    grp_sys_loc[0] = grp_dest_loc[0] = (ph_u8) (p + 1);
    grp_set_w (GRP_W_X, 0, 0);
    grp_set_w (GRP_W_Y, 0, 0);
    grp_set_w (GRP_W_COUNTER, 0, 0);
}

/* gensam.c BuildUrquanGuard */
#define NUM_URQUAN_GUARDS0 12
#define NUM_URQUAN_GUARDS1 4

/* guard g on station at angle around (ox, oy), planet 4's */
static void
guard_station (ph_u8 g, ph_u8 angle, ph_i16 ox, ph_i16 oy)
{
    if (g >= grp_n)
        return;                     /* (UQM: the queue has them all) */
    grp_task[g] = ON_STATION | IGNORE_FLAGSHIP;
    grp_sys_loc[g] = 0;
    grp_dest_loc[g] = 4 + 1;
    grp_orbit_pos[g] = NORMALIZE_FACING (ANGLE_TO_FACING (angle));
    grp_set_w (GRP_W_COUNTER, g, 0);
    grp_set_w (GRP_W_X, g, (ph_u16) (ox + COSINE (angle, STATION_RADIUS)));
    grp_set_w (GRP_W_Y, g, (ph_u16) (oy + SINE (angle, STATION_RADIUS)));
}

static void
build_urquan_guard (void)
{
    ph_u8 ship1, ship2, b0, b1, g;
    ph_i16 ox, oy;

    g_uqm.grp_ref = (ph_u16) GET_GAME_STATE_32 (SAMATRA_GRPOFFS0);
    if (!GET_GAME_STATE (KOHR_AH_FRENZY))
    {
        ship1 = URQUAN_SHIP;
        ship2 = BLACK_URQUAN_SHIP;
    }
    else
    {
        ship1 = BLACK_URQUAN_SHIP;
        ship2 = URQUAN_SHIP;
    }

    for (b0 = 0; b0 < MAX_SHIPS_PER_SIDE; ++b0)
        CloneShipFragment (ship1, 0);
    if (!g_uqm.grp_ref)
    {
        g_uqm.grp_ref = PutGroupInfo (GROUPS_ADD_NEW, 1);
        SET_GAME_STATE_32 (SAMATRA_GRPOFFS0, g_uqm.grp_ref);
    }
    for (b0 = 1; b0 <= NUM_URQUAN_GUARDS0; ++b0)
        PutGroupInfo (g_uqm.grp_ref, b0);

    npc_reinit ();
    for (b0 = 0; b0 < MAX_SHIPS_PER_SIDE; ++b0)
        CloneShipFragment (ship2, 0);
    for (b0 = 1; b0 <= NUM_URQUAN_GUARDS1; ++b0)
        PutGroupInfo (g_uqm.grp_ref, (ph_u8) (NUM_URQUAN_GUARDS0 + b0));
    npc_reinit ();

    GetGroupInfoInit (g_uqm.grp_ref);

    planetOuterLocation (4, &ox, &oy);
    for (b0 = 0, b1 = 0, g = 0; b0 < NUM_URQUAN_GUARDS0;
            ++b0, b1 += FULL_CIRCLE / (NUM_URQUAN_GUARDS0
            + NUM_URQUAN_GUARDS1))
    {
        if (b1 % (FULL_CIRCLE / NUM_URQUAN_GUARDS1) == 0)
            b1 += FULL_CIRCLE / (NUM_URQUAN_GUARDS0 + NUM_URQUAN_GUARDS1);
        guard_station (g++, b1, ox, oy);
    }
    for (b0 = 0, b1 = 0; b0 < NUM_URQUAN_GUARDS1;
            ++b0, b1 += FULL_CIRCLE / NUM_URQUAN_GUARDS1)
        guard_station (g++, b1, ox, oy);
}

/* genmel.c SelectMelnormeRefVar */
static ph_u16
melnorme_var (void)
{
    return (ph_u16) (MELNORME0_GRPOFFS0 + (CUR_INDEX - MELNORME0_DEFINED)
            * (MELNORME1_GRPOFFS0 - MELNORME0_GRPOFFS0));
}

void
grp_init_npcs (void)
{
    ph_u8 index = CUR_INDEX;

    /* solarsys.c InitSolarSys: not a reentry */
    g_sys.enc_race = -1;
    g_sys.enc_group = 0;
    g_uqm.grp_ref = 0;
    grp_n = 0;
    npc_reinit ();

    if (index >= MELNORME0_DEFINED && index <= MELNORME8_DEFINED)
    {
        defined_one (melnorme_var (), MELNORME_SHIP);
        default_init ();
        return;
    }
    switch (index)
    {
        case SOL_DEFINED:
            defined_one (URQUAN_PROBE_GRPOFFS0, URQUAN_DRONE_SHIP);
            /* init_probe */
            if (!GET_GAME_STATE (PROBE_MESSAGE_DELIVERED)
                    && GetGroupInfoInit (g_uqm.grp_ref) && grp_n)
                first_in_orbit (2);         /* orbiting the earth */
            else
                default_init ();
            return;
        case START_COLONY_DEFINED:
            defined_one (COLONY_GRPOFFS0, URQUAN_SHIP);
            default_init ();
            if (g_uqm.grp_ref && grp_n)
                first_in_orbit (0);         /* orbiting the colony */
            return;
        case ZOQ_SCOUT_DEFINED:
            if (!GET_GAME_STATE (MET_ZOQFOT))
                defined_one (ZOQFOT_GRPOFFS0, ZOQFOTPIK_SHIP);
            default_init ();
            return;
        case SHOFIXTI_DEFINED:
            if (!GET_GAME_STATE (SHOFIXTI_RECRUITED)
                    && (!GET_GAME_STATE (SHOFIXTI_KIA)
                    || (!GET_GAME_STATE (SHOFIXTI_BRO_KIA)
                    && GET_GAME_STATE (MAIDENS_ON_SHIP))))
            {
                g_uqm.grp_ref = (ph_u16) GET_GAME_STATE_32 (SHOFIXTI_GRPOFFS0);
                if (!g_uqm.grp_ref || !GetGroupInfoInit (g_uqm.grp_ref))
                {
                    if (!g_uqm.grp_ref)
                        g_uqm.grp_ref = GROUPS_ADD_NEW;
                    CloneShipFragment (SHOFIXTI_SHIP, 1);
                    if (g_sys.npc_n)
                        /* Tanaka, or his brother Katana if he died */
                        g_sys.npc_name[g_sys.npc_n - 1] = (ph_u8) (NAME_OFFSET
                                + NUM_CAPTAINS_NAMES
                                + (GET_GAME_STATE (SHOFIXTI_KIA) & 1));
                    g_uqm.grp_ref = PutGroupInfo (g_uqm.grp_ref, 1);
                    npc_reinit ();
                    SET_GAME_STATE_32 (SHOFIXTI_GRPOFFS0, g_uqm.grp_ref);
                }
            }
            default_init ();
            check_old_shofixti ();
            return;
        case SAMATRA_DEFINED:
            if (!GET_GAME_STATE (URQUAN_MESSED_UP))
                build_urquan_guard ();
            else
                PutGroupInfo (GROUPS_RANDOM, GROUP_SAVE_IP);
            return;
        case BOMB_DEFINED:
            if (!GET_GAME_STATE (UTWIG_BOMB))
            {
                grp_n = 0;
                return;
            }
            break;
        case ZOQFOT_DEFINED:
            if (GET_GAME_STATE (ZOQFOT_DISTRESS) == 1)
                return;
            break;
    }
    default_init ();
}

void
grp_reinit_npcs (void)
{
    ph_u8 i, engaged;
    ph_i16 ox, oy;
    ph_u8 angle;

    switch (CUR_INDEX)
    {
        case SOL_DEFINED:
            if (GET_GAME_STATE (CHMMR_BOMB_STATE) != 3)
            {
                default_reinit ();
                if (first_reformed (URQUAN_DRONE_SHIP))
                {   /* (the probe off as fast as it can) */
                    grp_task[0] = FLEE | IGNORE_FLAGSHIP;
                    grp_dest_loc[0] = 0;
                }
            }
            else
            {
                g_uqm.grp_ref = 0;
                grp_n = 0;
            }
            return;
        case SHOFIXTI_DEFINED:
            default_reinit ();
            check_old_shofixti ();
            return;
        case ZOQ_SCOUT_DEFINED:
            default_reinit ();
            if (first_reformed (ZOQFOTPIK_SHIP))
                flee (0);
            return;
        case SAMATRA_DEFINED:
            GetGroupInfo (GROUPS_RANDOM, GROUP_LOAD_IP);
            g_sys.enc_group = 0;
            g_sys.enc_race = -1;    /* (no guards after the player) */
            engaged = 0;
            for (i = 0; i < grp_n; ++i)
                if (GET_GAME_STATE (URQUAN_MESSED_UP))
                    flee (i);
                else if (grp_task[i] & REFORM_GROUP)
                {
                    grp_task[i] &= ~REFORM_GROUP;
                    grp_set_w (GRP_W_COUNTER, i, 0);
                    engaged = 1;
                }
            if (engaged)
            {
                planetOuterLocation (4, &ox, &oy);
                angle = ARCTAN ((ph_i16) (g_uqm.ip_x - ox),
                        (ph_i16) (g_uqm.ip_y - oy));
                g_uqm.ip_x = (ph_i16) (ox + COSINE (angle, 3000));
                g_uqm.ip_y = (ph_i16) (oy + SINE (angle, 3000));
                grp_ship_moved ();  /* XFormIPLoc: the ShipStamp */
            }
            return;
    }
    default_reinit ();
}
