/*
 *  ipgrp64.c - the IP groups in the flight (ipgrp64.h): ipdisp.c's
 *  DoMissions, ip_group_preprocess and the flagship's juggle of the
 *  display list, on ip_group_q's arrays (game/grp64.h).
 *
 *  An element's velocity is kept as UQM's GetCurrentVelocityComponents
 *  gives it back (SetVelocityComponents keeps the components exactly)
 *  and its TravelAngle: ARCTAN of them, FULL_CIRCLE if both are 0;
 *  ZeroVelocityComponents makes it 0.
 *
 *  Strict C89.
 */

#include "ipgrp64.h"
#include "ss64.h"
#include "sysgen64.h"
#include "physics64.h"

#ifdef __CC65__
#pragma static-locals (on)          /* (none of it is recursive) */
#endif
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name ("SSBSS")          /* ($CB00, prg.cfg) */
#endif

ph_u8 ipg_n;
ph_u8 ipg_order[MAX_BATTLE_GROUPS];
ph_u8 ipg_flags[MAX_BATTLE_GROUPS];
ph_i16 ipg_x[MAX_BATTLE_GROUPS];
ph_i16 ipg_y[MAX_BATTLE_GROUPS];

static ph_i16 el_vx[MAX_BATTLE_GROUPS], el_vy[MAX_BATTLE_GROUPS];
static ph_u8 el_ang[MAX_BATTLE_GROUPS];     /* TravelAngle             */
static ph_u8 el_wait[MAX_BATTLE_GROUPS];    /* thrust_wait             */
static ph_u8 flip_wait;                     /* the flagship's          */
static ph_i16 ipg_px[MAX_BATTLE_GROUPS];    /* drawn the frame before  */
/* COSINE and SINE of the facings at ORBIT_RADIUS (0) and STATION_RADIUS
 * (1): where an orbiting group heads (the same calls, made at entry:
 * ipg_tables) */
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "TOPBSS")   /* ($FF40, prg.cfg) */
#endif
static ph_i16 orb_c[2][NUM_FACINGS], orb_s[2][NUM_FACINGS];
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif
static ph_i16 ipg_py[MAX_BATTLE_GROUPS];

/* races.h RACE_IP_SPEED: LOG_TO_IP (s) = s << 1 */
static const ph_u8 race_ip_speed[NUM_AVAILABLE_RACES] =
{
    80, 54, 48, 80, 80, 70, 96, 80, 56, 60, 42, 60,
    80, 40, 50, 54, 120, 36, 60, 80, 72, 60, 60, 180
};

/* the group of the element being moved, and its state (ipdisp.c's
 * ip_group_preprocess's locals; file statics: cc65's code is smaller) */
static ph_u8 gi, task, target_loc, group_loc, flagship_loc, angle;
static ph_i16 radius, lx, ly, dpx, dpy, vdx, vdy, dx, dy, delta_x, delta_y;
static ph_u16 counter;

/* ZeroVelocityComponents */
static void
zero_vel (ph_u8 i)
{
    el_vx[i] = el_vy[i] = 0;
    el_ang[i] = 0;
}

/* the group stops: its velocity and vdx, vdy */
static void
stop (void)
{
    vdx = vdy = 0;
    zero_vel (gi);
}

/* SetVelocityComponents (vdx, vdy) */
static void
set_vel (void)
{
    ph_u8 a = ph_arctan (vdx, vdy);

    if (a == FULL_CIRCLE)
        vdx = vdy = 0;
    el_vx[gi] = vdx;
    el_vy[gi] = vdy;
    el_ang[gi] = a;
}

/* dx, dy: COSINE and SINE of the angle, r */
static void
polar (ph_i16 r)
{
    dx = COSINE (angle, r);
    dy = SINE (angle, r);
}

/* adjustDeltaVforZoom on dx, dy */
static void
zoom_delta (void)
{
    if (radius == MIN_ZOOM_RADIUS)
    {
        dx >>= 2;
        dy >>= 2;
    }
    else if (radius < MAX_ZOOM_RADIUS)
    {
        dx >>= 1;
        dy >>= 1;
    }
}

/* (COUNT)(dx * dx) + (COUNT)(dy * dy) >= delta_x² + delta_y², as UQM
 * computes it (the velocities' squares cut to 16 bits; |dx| < 182) */
static ph_u8
reaches (void)
{
    ph_u16 ax = (ph_u16) (delta_x < 0 ? -delta_x : delta_x);
    ph_u16 ay = (ph_u16) (delta_y < 0 ? -delta_y : delta_y);

    /* (a speed's square is below 2^15: a distance of 256 is not
     * reached; below it the squares are byte products) */
    if ((ax | ay) >= 256)
        return 0;
    return (ph_u32) (ph_u16) (dx * dx) + (ph_u16) (dy * dy)
            >= (ph_u32) (ph_u16) (ax * ax) + (ph_u16) (ay * ay);
}

static void
set_radius (void)
{
    radius = group_loc ? MAX_ZOOM_RADIUS : g_ss.radius;
}

static void
set_counter (void)
{
    grp_set_w (GRP_W_COUNTER, gi, counter);
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
void
ipg_tables (void)
{
    static const ph_i16 r[2] = { ORBIT_RADIUS, STATION_RADIUS };
    ph_u8 k, i, a;

    for (k = 0; k < 2; ++k)
        for (i = 0; i < NUM_FACINGS; ++i)
        {
            a = FACING_TO_ANGLE (i);
            orb_c[k][i] = COSINE (a, r[k]);
            orb_s[k][i] = SINE (a, r[k]);
        }
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

void
ipg_spawn (void)
{
    ph_u8 i;

    if (g_sys.enc_race >= 0)
    {   /* there was a battle: reinforcements */
        NotifyOthers ((ph_u8) g_sys.enc_race, IPNL_INTERCEPT_PLAYER);
        g_sys.enc_race = -1;
    }
    ipg_n = 0;
    for (i = 0; i < grp_n; ++i)
        if (grp_in_system[i])
        {
            ipg_order[ipg_n++] = i;
            zero_vel (i);
            el_wait[i] = 0;
            ipg_flags[i] = 0;
            /* (where it is drawn: before its first move) */
            ss_to_display ((ph_i16) GRP_W (GRP_W_X, i),
                    (ph_i16) GRP_W (GRP_W_Y, i), grp_sys_loc[i]
                    ? MAX_ZOOM_RADIUS : g_ss.radius, &ipg_x[i], &ipg_y[i]);
        }
    flip_wait = FLIP_WAIT;
}

void
ipg_flip (void)
{
    ph_u8 k, first;

    if (--flip_wait == 0)
    {   /* the element after the flagship to the end (if it is not
         * the end already) */
        if (ipg_n > 1)
        {
            first = ipg_order[0];
            for (k = 1; k < ipg_n; ++k)
                ipg_order[k - 1] = ipg_order[k];
            ipg_order[ipg_n - 1] = first;
        }
        flip_wait = FLIP_WAIT;
    }
}

/* ip_group_preprocess on group gi; 0: the group left the system */
static ph_u8
preprocess (void)
{
    ph_u8 i = gi, transition;

    ipg_px[i] = ipg_x[i];
    ipg_py[i] = ipg_y[i];
    ipg_flags[i] &= (ph_u8) ~EL_NONSOLID;
    group_loc = grp_sys_loc[i];
    lx = (ph_i16) GRP_W (GRP_W_X, i);
    ly = (ph_i16) GRP_W (GRP_W_Y, i);
    set_radius ();
    flagship_loc = ss_flagship_loc ();

    task = grp_task[i];
    counter = GRP_W (GRP_W_COUNTER, i);
    if ((task & REFORM_GROUP) && --counter == 0)
    {   /* finished reforming */
        task &= (ph_u8) ~REFORM_GROUP;
        grp_task[i] = task;
        if ((ph_u8) (task & ~IGNORE_FLAGSHIP) != EXPLORE)
            counter = 0;
        else
            counter = grp_revolutions ();
    }
    set_counter ();

    if ((ph_u8) (task & ~(IGNORE_FLAGSHIP | REFORM_GROUP)) == FLEE
            && (task & IGNORE_FLAGSHIP))
        ipg_flags[i] |= EL_NONSOLID;    /* fleeing: no collisions */

    target_loc = grp_dest_loc[i];
    if (!(task & (IGNORE_FLAGSHIP | REFORM_GROUP)))
    {
        if (target_loc == IPNL_INTERCEPT_PLAYER && task != FLEE)
        {   /* intercepting the flagship */
            target_loc = flagship_loc;
            if (el_wait[i] > TRACK_WAIT)
            {
                el_wait[i] = 0;
                zero_vel (i);
            }
        }
        else if (group_loc == flagship_loc)
        {
            ph_u32 detect = 1200L * 1200L;

            if (group_loc != 0)
            {   /* in a planet's view: (1200 * 8)², the drones' (* 2)² */
                detect = 9600L * 9600L;
                if (grp_race[i] == URQUAN_DRONE_SHIP)
                    detect = 19200L * 19200L;
            }
            dx = (ph_i16) (g_uqm.ip_x - lx);
            dy = (ph_i16) (g_uqm.ip_y - ly);
            /* (a component of the distance alone may be too far) */
            if ((ph_u16) (dx < 0 ? -dx : dx) < 19200
                    && (ph_u16) (dy < 0 ? -dy : dy) < 19200
                    && ph_velocity_squared (dx, dy) < detect)
            {
                el_wait[i] = 0;
                zero_vel (i);
                NotifyOthers (grp_race[i], IPNL_INTERCEPT_PLAYER);
                task = grp_task[i];
                target_loc = grp_dest_loc[i];
                if (target_loc == IPNL_INTERCEPT_PLAYER)
                    target_loc = flagship_loc;
            }
        }
    }

    vdx = el_vx[i];
    vdy = el_vy[i];

    task &= (ph_u8) ~IGNORE_FLAGSHIP;
    if (task <= ON_STATION)
    {
        transition = 0;
        dpx = (ph_i16) (lx << 1);       /* away (FLEE, out of a view) */
        dpy = (ph_i16) (ly << 1);
        if (task == FLEE)
            ;
        else if (((task != ON_STATION
                || grp_dest_loc[i] == IPNL_INTERCEPT_PLAYER)
                && group_loc == target_loc)
                || (task == ON_STATION
                && grp_dest_loc[i] != IPNL_INTERCEPT_PLAYER
                && group_loc == 0))
        {
            if (grp_dest_loc[i] == IPNL_INTERCEPT_PLAYER)
            {
                dpx = g_uqm.ip_x;
                dpy = g_uqm.ip_y;
            }
            else
            {
                ph_i16 ox, oy;
                ph_u8 k, f;

                /* (orbit_dist: ORBIT_RADIUS, STATION_RADIUS; the facings'
                 * COSINE and SINE from the table) */
                if (task != ON_STATION)
                {
                    k = 0;
                    ox = oy = 0;
                }
                else
                {
                    k = 1;
                    planetOuterLocation ((ph_u8) (target_loc - 1), &ox, &oy);
                }
                f = NORMALIZE_FACING (grp_orbit_pos[i] + 1);
                angle = FACING_TO_ANGLE (grp_orbit_pos[i] + 1);
                dpx = (ph_i16) (ox + orb_c[k][f]);
                dpy = (ph_i16) (oy + orb_s[k][f]);
                if (lx == dpx && ly == dpy)
                {
                    ph_u8 next_loc;

                    grp_orbit_pos[i] = NORMALIZE_FACING (ANGLE_TO_FACING (angle));
                    angle = (ph_u8) (angle + FACING_TO_ANGLE (1));
                    f = NORMALIZE_FACING (f + 1);
                    dpx = (ph_i16) (ox + orb_c[k][f]);
                    dpy = (ph_i16) (oy + orb_s[k][f]);

                    el_wait[i] = 0xFF;
                    counter = GRP_W (GRP_W_COUNTER, i);
                    if (counter)
                    {
                        --counter;
                        set_counter ();
                    }
                    else if (task == EXPLORE
                            && (next_loc = (ph_u8) ((ph_u16) TFB_Random ()
                            % g_sys.sun.NumPlanets + 1)) != target_loc)
                    {
                        el_wait[i] = 0;
                        target_loc = next_loc;
                        grp_dest_loc[i] = next_loc;
                    }
                }
            }
        }
        else if (group_loc == 0)
        {
            if (grp_dest_loc[i] == IPNL_INTERCEPT_PLAYER)
            {
                dpx = g_ss.sun_x;
                dpy = g_ss.sun_y;
            }
            else
                planetOuterLocation ((ph_u8) (target_loc - 1), &dpx, &dpy);
        }
        else if (task == ON_STATION)
            target_loc = 0;

        delta_x = (ph_i16) (dpx - lx);
        delta_y = (ph_i16) (dpy - ly);
        angle = ph_arctan (delta_x, delta_y);

        if (el_wait[i] && el_wait[i] != 0xFF)
            --el_wait[i];
        else if ((vdx == 0 && vdy == 0) || angle != el_ang[i])
        {
            ph_i16 speed;

            if (el_wait[i] && grp_dest_loc[i] != IPNL_INTERCEPT_PLAYER)
            {
                speed = ORBIT_SPEED;
                if (task == ON_STATION)
                    speed >>= 1;
            }
            else
            {
                speed = race_ip_speed[grp_race[i]];
                el_wait[i] = TRACK_WAIT;
            }
            polar (speed);
            vdx = dx;
            vdy = dy;
            set_vel ();
        }

        dx = vdx;
        dy = vdy;
        if (group_loc == target_loc)
        {
            if (target_loc == 0)
            {
                if (task == FLEE)
                    goto CheckGetAway;
            }
            else if (target_loc == grp_dest_loc[i])
            {
PartialRevolution:
                if (reaches ())
                {
                    lx = dpx;
                    ly = dpy;
                    stop ();
                }
            }
        }
        else
        {
            if (group_loc == 0)
            {   /* in the outer system */
                zoom_delta ();
                if (task == ON_STATION && grp_dest_loc[i])
                    goto PartialRevolution;
                else if (reaches ())
                    transition = 1;
            }
            else
            {   /* in a planet's view; also leaving the outer one */
CheckGetAway:
                ss_to_display (lx, ly, radius, &dpx, &dpy);
                if (dpx < 0 || dpx >= SS_W || dpy < 0 || dpy >= SS_H)
                    transition = 1;
            }

            if (transition)
            {   /* no collisions during the transition */
                ipg_flags[i] |= EL_NONSOLID;
                stop ();
                if (group_loc != 0)
                {
                    planetOuterLocation ((ph_u8) (group_loc - 1), &lx, &ly);
                    group_loc = 0;
                    grp_sys_loc[i] = 0;
                }
                else if (target_loc == 0)
                {   /* it left the star system */
                    grp_set_w (GRP_W_X, i, (ph_u16) lx);
                    grp_set_w (GRP_W_Y, i, (ph_u16) ly);
                    ipg_flags[i] = EL_NONSOLID;
                    grp_in_system[i] = 0;
                    return 0;
                }
                else
                {
                    if (target_loc == grp_dest_loc[i])
                    {
                        grp_orbit_pos[i] = NORMALIZE_FACING (
                                ANGLE_TO_FACING (angle + HALF_CIRCLE));
                        counter = grp_revolutions ();
                        set_counter ();
                    }
                    /* on a circle of 9/16 of the view round its centre */
                    ss_to_location ((ph_i16) ((SS_W >> 1)
                            - COSINE (angle, SS_W * 9 / 16)),
                            (ph_i16) ((SS_H >> 1)
                            - SINE (angle, SS_H * 9 / 16)),
                            MAX_ZOOM_RADIUS, &lx, &ly);
                    group_loc = target_loc;
                    grp_sys_loc[i] = target_loc;
                }
            }
        }
    }

    set_radius ();
    dx = vdx;
    dy = vdy;
    zoom_delta ();
    lx = (ph_i16) (lx + dx);
    ly = (ph_i16) (ly + dy);
    GRP_SET_W (GRP_W_X, i, lx);
    GRP_SET_W (GRP_W_Y, i, ly);
    ss_to_display (lx, ly, radius, &ipg_x[i], &ipg_y[i]);

    /* not drawn away from the flagship, flashing while it reforms */
    if (group_loc != flagship_loc
            || ((task & REFORM_GROUP) && (grp_b[2 * GRP_W_COUNTER][i] & 1)))
    {
        ipg_flags[i] &= (ph_u8) ~EL_SHOWN;
        ipg_flags[i] |= EL_NONSOLID;
    }
    else
    {
        ipg_flags[i] |= EL_SHOWN;
        if (task & REFORM_GROUP)
            ipg_flags[i] |= EL_NONSOLID;
    }
    return 1;
}

/* a group that collided with a moving one stays where it was drawn
 * (ip_group_collision: next = current), its loc that point: UQM takes
 * the stamp's display point for it */
static void
stay (ph_u8 a)
{
    ipg_x[a] = ipg_px[a];
    ipg_y[a] = ipg_py[a];
    grp_set_w (GRP_W_X, a, (ph_u16) ipg_x[a]);
    grp_set_w (GRP_W_Y, a, (ph_u16) ipg_y[a]);
}

static ph_u8
moved (ph_u8 a)
{
    return ipg_x[a] != ipg_px[a] || ipg_y[a] != ipg_py[a];
}

ph_u8
ipg_collide (void)
{
    ph_u8 k, j, a, b;

    if (g_uqm.activity & START_ENCOUNTER)
        return 0;
    /* the flagship (the list's head) first */
    if (!g_ss.nonsolid)
        for (k = 0; k < ipg_n; ++k)
        {
            a = ipg_order[k];
            if (!(ipg_flags[a] & EL_NONSOLID)
                    && ss_ship_hit (ipg_x[a], ipg_y[a]))
            {
                g_sys.enc_group = grp_id[a];
                grp_task[a] |= REFORM_GROUP;
                grp_set_w (GRP_W_COUNTER, a, 100);
                /* all clear for now: a battle sends the intercept again */
                NotifyOthers (grp_race[a], IPNL_ALL_CLEAR);
                ipg_flags[a] |= EL_NONSOLID;
                g_uqm.activity |= START_ENCOUNTER;
                return 1;
            }
        }
    /* the groups: not on one pixel */
    for (k = 0; k < ipg_n; ++k)
    {
        a = ipg_order[k];
        if (ipg_flags[a] & EL_NONSOLID)
            continue;
        for (j = (ph_u8) (k + 1); j < ipg_n; ++j)
        {
            b = ipg_order[j];
            if ((ipg_flags[b] & EL_NONSOLID)
                    || ipg_x[a] != ipg_x[b] || ipg_y[a] != ipg_y[b])
                continue;
            if (moved (b))
                stay (a);           /* (a, b) */
            else if (moved (a))
                stay (b);           /* (b, a) */
        }
    }
    return 0;
}

void
ipg_pass (void)
{
    ph_u8 k, n;

    for (k = 0; k < ipg_n; ++k)
        if (gi = ipg_order[k], !preprocess ())
            ipg_flags[ipg_order[k]] |= 0x80;    /* (gone) */
    /* PostProcessQueue: the elements that died */
    for (k = n = 0; k < ipg_n; ++k)
        if (!(ipg_flags[ipg_order[k]] & 0x80))
            ipg_order[n++] = ipg_order[k];
        else
            ipg_flags[ipg_order[k]] = 0;
    ipg_n = n;
}
