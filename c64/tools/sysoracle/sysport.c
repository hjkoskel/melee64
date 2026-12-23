/*
 *  sysport.c - the port side of the solar system oracle (sysside.h):
 *  game/sysgen64.c and sysspec64.c, the game state of the event
 *  oracle's port side (tools/evoracle/evport.c).  The walk is the one
 *  sysuqm.c makes UQM do; a conversation is the C64's loop
 *  (sysgen64.h): asked for, "played" (its ships destroyed or not:
 *  sys_mode), then the generator goes on.  Host and C64; the IP groups
 *  (-g: game/ss64.c's entry, game/grp64.c, grpinit64.c) the host's only.
 *
 *  Strict C89.
 */

#include <string.h>

#include "game/sysgen64.h"
#if !defined (__CC65__) && !defined (SYS_NO_GROUPS)
#include "game/ss64.h"
#include "game/grp64.h"
#include "game/ipgrp64.h"
#endif

#include "evside.h"
#include "sysside.h"
#ifndef SYS_NO_SIDE
#include "game/side64.h"
#endif

/* sysside.h's report numbers are the port's */
typedef char sys_chk_disc[1 / !(SYS_STR_COUNT - DISC_COUNT)];
typedef char sys_chk_wreck[1 / !(SYS_STR_WRECK - DISC_WRECK)];
typedef char sys_chk_stars[1 / !(SYS_STARS - NUM_STARS)];
typedef char sys_chk_fuzz[1 / !(SYS_FUZZ_STATE - GAME_STATE_BYTES)];

unsigned char sys_mode;

static unsigned char *rp;

static void put8 (unsigned v) { *rp++ = (unsigned char) v; }
static void put16 (unsigned v) { put8 (v); put8 (v >> 8); }

/* CRC-16-CCITT */
static unsigned
crc16 (const unsigned char *p, unsigned n)
{
    unsigned crc = 0xFFFF;
    unsigned char b;

    while (n--)
    {
        crc ^= (unsigned) *p++ << 8;
        for (b = 0; b < 8; ++b)
            crc = (crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1) & 0xFFFF;
    }
    return crc;
}

static unsigned char ev[EV_REC_SIZE];
static ph_u8 saved_state[GAME_STATE_BYTES];
static fleet64 saved_fleet[NUM_AVAILABLE_RACES];

void
sys_fuzz_state (const unsigned char *b)
{
    ph_u8 i;

    memcpy (g_uqm.state, b, SYS_FUZZ_STATE);
    b += SYS_FUZZ_STATE;
    for (i = 0; i < NUM_AVAILABLE_RACES; ++i, ++b)
    {
        g_uqm.fleet[i].allied_state = (ph_u8) (*b % 3);
        if (*b & 4)
            g_uqm.fleet[i].actual_strength = 0;
    }
}

static unsigned cur_k;

/* -p: the scan nodes (game/side64.c) at each LoadPlanet */
unsigned char sys_side;
#ifndef SYS_NO_SIDE
static ph_u8 side_calls;

static void
side_hook (sys_desc *w)
{
    ++side_calls;
    side_generate (w);
}
#endif

static void
world (sys_desc *w, unsigned planet, unsigned moon)
{
    unsigned long masks[3];
    sys_info *si = &g_sys.info;
    ph_u8 comms[8];
    ph_u8 n_comms = 0, n, i;
    ph_u16 act = g_uqm.activity;

    memcpy (saved_state, g_uqm.state, sizeof saved_state);
    memcpy (saved_fleet, g_uqm.fleet, sizeof saved_fleet);

    sys_world_masks (cur_k, planet, moon, masks);
    for (i = 0; i < NUM_SCAN_TYPES; ++i)
        g_sys.retrieved[i] = masks[i];
#ifndef SYS_NO_SIDE
    sys_side_hook = sys_side ? side_hook : 0;
#endif
    sys_enter_orbit (w);
    while (g_sys.comm != SYS_NO_COMM)
    {
        if (n_comms < sizeof comms)
            comms[n_comms] = g_sys.comm;
        ++n_comms;
        if (sys_mode == SYS_KILLED)
            npc_reinit ();
        sys_comm_over (w);
    }

    put8 (n_comms);
    for (i = 0; i < n_comms; ++i)
        put8 (comms[i]);
    put8 (g_sys.orbit);
    put8 (si->disc);
    put8 (si->disc ? si->disc_index : 0);
    put8 (g_sys.shown);
    put8 (g_sys.shown ? g_sys.shown_index : 0);
    if (g_sys.orbit)
    {
        put16 ((ph_u16) si->SurfaceTemperature);
        put16 (si->PlanetDensity);
        put16 (si->PlanetRadius);
        put16 (si->SurfaceGravity);
        put16 (si->RotationPeriod);
        put16 ((ph_u16) si->AxialTilt);
        put16 (si->Tectonics);
        put16 (si->Weather);
        put16 (si->AtmoDensity);
        put16 ((ph_u16) si->LifeChance);
        put16 (si->PlanetToSunDist);

        n = g_sys.gen->minerals (w, SYS_COUNT);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            g_sys.gen->minerals (w, i);
            put8 (si->CurPt_x);
            put8 (si->CurPt_y);
            put8 ((ph_u8) si->CurType);
            put16 (si->CurDensity);
        }
        n = g_sys.gen->energy (w, SYS_COUNT);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            g_sys.gen->energy (w, i);
            put8 (si->CurPt_x);
            put8 (si->CurPt_y);
        }
        n = g_sys.gen->life (w, SYS_COUNT);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            g_sys.gen->life (w, i);
            put8 (si->CurPt_x);
            put8 (si->CurPt_y);
            put8 ((ph_u8) si->CurType);
        }
    }
#ifndef SYS_NO_SIDE
    if (sys_side)
    {
        put8 (side_calls);
        put8 (side_n);
        for (i = 0; i < side_n; ++i)
        {
            put8 (side_scan[i]);
            put8 (side_x[i]);
            put8 (side_y[i]);
            put8 (side_type[i]);
            put8 (side_size[i]);
        }
        put16 ((ph_u16) g_uqm.seed);
        put16 ((ph_u16) (g_uqm.seed >> 16));
        side_calls = 0;
    }
#endif
    put8 (g_sys.enc_group);
    put8 ((ph_u8) g_sys.enc_race);
    put16 ((ph_u16) g_uqm.fuel);
    put16 ((ph_u16) (g_uqm.fuel >> 16));
    put16 ((ph_u16) g_uqm.log_x);
    put16 ((ph_u16) ((ph_u32) g_uqm.log_x >> 16));
    put16 ((ph_u16) g_uqm.log_y);
    put16 ((ph_u16) ((ph_u32) g_uqm.log_y >> 16));
    put8 (g_uqm.n_enc);
    if (g_uqm.n_enc)
    {
        const enc64 *e = &g_uqm.enc[0];
        put8 (e->type);
        put8 (e->index);
        put16 ((ph_u16) e->origin_x);
        put16 ((ph_u16) e->origin_y);
        put16 (e->radius);
        put16 ((ph_u16) e->star_x);
        put16 ((ph_u16) e->star_y);
        put16 ((ph_u16) e->log_x);
        put16 ((ph_u16) ((ph_u32) e->log_x >> 16));
        put16 ((ph_u16) e->log_y);
        put16 ((ph_u16) ((ph_u32) e->log_y >> 16));
    }
    side_record (ev);
    put16 (crc16 (ev, EV_REC_SIZE));

    memcpy (g_uqm.state, saved_state, sizeof saved_state);
    memcpy (g_uqm.fleet, saved_fleet, sizeof saved_fleet);
    g_uqm.activity = act;
}

unsigned char sys_groups;

#if !defined (__CC65__) && !defined (SYS_NO_GROUPS)
#include <stdio.h>
#include <stdlib.h>

/* the group pool's use (stderr) */
static void
pool_use (void)
{
    fprintf (stderr, "sysport: group pool: at most %u of %u bytes, %u "
            "writes lost\n", grp_pool_max, GRP_POOL, grp_pool_lost);
}

#define FLY_FRAMES 600
#define FLY_EVERY  100

/* sysside.h's flight record */
static void
fly_rec (void)
{
    ph_u8 k;

    put16 ((ph_u16) g_uqm.seed);
    put16 ((ph_u16) (g_uqm.seed >> 16));
    grp_record_queue (put8);
    put8 (ipg_n);
    for (k = 0; k < ipg_n; ++k)
    {
        ph_u8 g = ipg_order[k];

        put8 (grp_id[g]);
        put8 ((ipg_flags[g] & EL_SHOWN ? 2 : 0)
                | (ipg_flags[g] & EL_NONSOLID ? 1 : 0));
    }
}

/* the groups fly from the system's entry (ss_enter: spawned, the first
 * pass), the flagship at rest (sysuqm.c's fly) */
static void
fly (void)
{
    ph_u16 f;
    ph_u8 ec;
    ph_i16 ip_x = g_uqm.ip_x, ip_y = g_uqm.ip_y;

    fly_rec ();
    for (f = 1; f <= 2 * FLY_FRAMES; ++f)
    {
        if (f == FLY_FRAMES + 1)
        {   /* then in planet 0's view (sysuqm.c) */
            put8 (g_sys.sun.NumPlanets != 0);
            if (!g_sys.sun.NumPlanets)
                break;
            g_uqm.ip_x = 500;       /* near the view's middle */
            g_uqm.ip_y = 2500;
            g_ss.inner = 1;
            g_ss.orbital = &g_sys.planet[0];
            ipg_spawn ();
            ipg_pass ();
        }
        /* flag_ship_preprocess: the juggle, ESCAPE_COUNTER */
        ipg_flip ();
        if ((ec = GET_GAME_STATE (ESCAPE_COUNTER)) != 0
                && !(g_uqm.activity & START_ENCOUNTER))
            SET_GAME_STATE (ESCAPE_COUNTER, ec - 1);
        ipg_pass ();
        if (f % FLY_EVERY == 0)
            fly_rec ();
    }
    g_ss.inner = 0;
    g_ss.orbital = 0;
    g_uqm.ip_x = ip_x;
    g_uqm.ip_y = ip_y;
}

/* the system's groups (sysside.h), as sysuqm.c walks them: in from
 * hyperspace (ss_enter), the first group met, out, in and out again */
static void
groups (unsigned k)
{
    ph_u16 act = g_uqm.activity;
    ph_u8 i, ok;
    static ph_u8 once;

    if (!once++)
        atexit (pool_use);
    g_uqm.cur_star = (ph_u16) (k + 1);
    g_uqm.ship_facing = 0;
    g_uqm.ip_planet = g_uqm.in_orbit = 0;
    ss_enter ();
    grp_record (put8);

    if (!grp_n)
        put8 (0xFF);
    else
    {
        /* ipdisp.c ip_group_collision, then the encounter's ships */
        g_sys.enc_group = grp_id[0];
        grp_task[0] |= REFORM_GROUP;
        grp_set_w (GRP_W_COUNTER, 0, 100);
        ok = GetGroupInfo (g_uqm.grp_ref, g_sys.enc_group);
        put8 (g_sys.enc_group);
        put8 (ok);
        put8 (g_sys.npc_n);
        g_sys.enc_race = -1;
        for (i = 0; i < g_sys.npc_n; ++i)
        {
            put8 (g_sys.npc_race[i]);
            put8 (g_sys.npc_name[i]);
            put8 (g_sys.npc_infinite[i] ? 0xFF : g_sys.npc_crew[i]);
            if (sys_mode == SYS_KILLED)
            {   /* a battle (encount.c): its race */
                if (g_sys.enc_race < 0)
                    g_sys.enc_race = (ph_s8) g_sys.npc_race[i];
            }
            else if (!g_sys.npc_infinite[i])
                g_sys.npc_crew[i] = (ph_u8) ((g_sys.npc_crew[i] + 1) >> 1);
        }
        if (sys_mode == SYS_KILLED)
            npc_reinit ();
        /* back in the system (ss_enter, a reentry) */
        g_uqm.ship_facing = 1;
        grp_reinit_npcs ();
        grp_record (put8);
    }

    grp_uninit_npcs ();
    grp_record (put8);

    g_uqm.ship_facing = 0;
    ss_enter ();
    grp_record (put8);
    fly ();
    grp_uninit_npcs ();
    grp_record (put8);

    g_uqm.ship_facing = 0;
    g_uqm.activity = act;
}
#endif

unsigned
sys_star (unsigned k, unsigned char *rec)
{
    static sys_info outer;          /* LoadSolarSys's analysis */
    ph_u8 i, j;

    rp = rec;
    cur_k = k;
    g_uqm.star_index = star_table[k].index;
    sys_load ((ph_u16) k);

    put8 (g_sys.sun.NumPlanets);
    for (i = 0; i < g_sys.sun.NumPlanets; ++i)
    {
        sys_desc *p = &g_sys.planet[i];

        memset (&outer, 0, sizeof outer);
        DoPlanetaryAnalysis (&outer, p);
        put8 (p->data_index);
        put16 ((ph_u16) p->radius);
        put16 ((ph_u16) p->x);
        put16 ((ph_u16) p->y);
        put8 (p->NumPlanets);
        put16 ((ph_u16) outer.SurfaceTemperature);

        sys_moons (p);
        world (p, i, 0xFF);
        for (j = 0; j < p->NumPlanets; ++j)
        {
            sys_desc *m = &g_sys.moon[j];

            put8 (m->data_index);
            put16 ((ph_u16) m->radius);
            put16 ((ph_u16) m->x);
            put16 ((ph_u16) m->y);
            world (m, i, j);
        }
    }
#if !defined (__CC65__) && !defined (SYS_NO_GROUPS)
    if (sys_groups)
        groups (k);
#endif
    g_uqm.star_index = 0;
    return (unsigned) (rp - rec);
}
