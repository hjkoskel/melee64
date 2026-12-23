/*
 *  main_orbit.c - the ORBIT program (C64FULLUQMPORT.md §7.6): the
 *  flagship in orbit (EnterPlanetOrbit) of the world SOLARSYS left in
 *  g_uqm.in_orbit, its conversations, the planet report and the scans
 *  (game/orbr64.c, the nodes game/side64.c); later the lander.  Then
 *  SOLARSYS again (the inner
 *  view: ship_facing is set), or HYPER when the orbit ends the system's
 *  flight (END_INTERPLANETARY).
 *
 *  Until their programs exist: a conversation is a message (its ships
 *  destroyed, as if the player won), a battle the same; fire or RETURN
 *  goes on.  Under the report the scan menu: the joystick left and right
 *  choose, fire or RETURN scans (Mineral, Energy, Bio) or leaves orbit;
 *  either during a scan's sweep shows it whole.  OR_TRIP: the three
 *  scans, then out.
 *
 *  OR_RCHK: the check (game/ortest64.c) instead of the player: each
 *  mark's checksums and screen hash into g_or_out, then 'O' 'R'
 *  (tools/vicess.sh).
 *
 *  Strict C89.
 */

#include <string.h>

/* the messages are ASCII, as the font */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "game/res64.h"
#include "game/gstate64.h"
#include "game/orbit64.h"
#include "game/grp64.h"
#include "game/orbr64.h"
#include "game/side64.h"
#include "game/bitmap64.h"
#include "game/input64.h"
#ifdef OR_RCHK
#include "game/ortest64.h"
#endif

void irq_install (void);
extern volatile unsigned char frame_count;  /* irq_c64.s */
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char in_keys (void);               /* keys_c64.s */

#define K_RETURN 1

#ifdef OR_RCHK
#define OR_MARKS 60
/* 'O' 'R', the marks (n), then each mark's orb_checksum, the star,
 * bm_hash (6 bytes) */
unsigned char g_or_out[4 + OR_MARKS * 6];

static ph_u16
rchk_reported (sys_desc *world)
{
    ph_u16 h;
    ph_u8 s;

    orbr_init ((ph_u8) (planetIndex (world) + 1));
    orbr_report (world);
    orbr_menu (ORBR_MINERAL);
    h = bm_hash ();
    for (s = 0; s < NUM_SCAN_TYPES; ++s)
    {
        orbr_scan (world, s, 0);
        h = (ph_u16) ((h << 1 | h >> 15) ^ bm_hash ());
    }
    return h;
}

static void
rchk_marked (ph_u8 n, ph_u16 star, ph_u16 sum)
{
    unsigned char *o = g_or_out + 4 + n * 6;
    ph_u16 h = bm_hash ();

    if (n >= OR_MARKS)
        return;
    o[0] = (unsigned char) sum;
    o[1] = (unsigned char) (sum >> 8);
    o[2] = (unsigned char) star;
    o[3] = (unsigned char) (star >> 8);
    o[4] = (unsigned char) h;
    o[5] = (unsigned char) (h >> 8);
    g_or_out[2] = (unsigned char) (n + 1);
    g_or_out[3] = 0;
}
#else

#ifndef OR_TRIP
/* the controls: the joystick, the keys, RETURN as fire */
static unsigned char
controls (void)
{
    unsigned char joy = (unsigned char) (in_joy (2) | in_keys ());

    if (kb_scan () == K_RETURN)
        joy |= IN_FIRE;
    return joy;
}
#endif

/* a message until fire or RETURN (OR_TRIP, tools/vicetrip.sh: none) */
static void
wait_fire (void)
{
#ifdef OR_TRIP
}
#else
    unsigned char joy, was = 1;

    for (;;)
    {
        joy = controls ();
        if ((joy & IN_FIRE) && !was)
            break;
        was = (unsigned char) (joy & IN_FIRE);
    }
}
#endif

/* a frame of a scan's sweep: 1 if fire was pressed (show it whole) */
static unsigned char
sweep_wait (void)
{
    unsigned char f = frame_count;

    while (f == frame_count)
        ;
#ifdef OR_TRIP
    return 0;
#else
    return (unsigned char) ((controls () & IN_FIRE) != 0);
#endif
}

/* the scan menu until Leave (scan.c's DoScan, in the window) */
static void
scan_menu (sys_desc *world)
{
    unsigned char lit = ORBR_MINERAL;

#ifdef OR_TRIP
    for (lit = 0; lit < NUM_SCAN_TYPES; ++lit)
    {
        orbr_menu (lit);
        orbr_scan (world, lit, sweep_wait);
    }
#else
    unsigned char joy, was = 0xFF;

    orbr_menu (lit);
    for (;;)
    {
        joy = controls ();
        if ((joy & ~was) & IN_LEFT)
            lit = (unsigned char) ((lit + ORBR_ITEMS - 1) % ORBR_ITEMS);
        else if ((joy & ~was) & IN_RIGHT)
            lit = (unsigned char) ((lit + 1) % ORBR_ITEMS);
        else if ((joy & ~was) & IN_FIRE)
        {
            if (lit == ORBR_LEAVE)
                break;
            orbr_scan (world, lit, sweep_wait);
            /* (fire held through the sweep: not a new press) */
            joy = controls ();
        }
        if ((joy ^ was) & (IN_LEFT | IN_RIGHT))
            orbr_menu (lit);
        was = joy;
    }
#endif
}
#endif

int
main (void)
{
#ifndef OR_RCHK
    sys_desc *world;
#endif

    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    in_init ();

#ifdef OR_RCHK
    uqm_new_game ();
    bm_init ();
    or_selftest (rchk_marked, rchk_reported);
    g_or_out[1] = 0x52;             /* 'R' */
    g_or_out[0] = 0x4F;             /* 'O' */
    for (;;)
        ;
#else
    if (!g_res.game_ok || !g_uqm.in_orbit)
    {
        /* no game, no orbit: HYPER makes one */
        g_res.next = PRG_ID_HYPER;
        g_res.prev = PRG_ID_ORBIT;
        res_switch ();
    }
    world = orb_load ();
    orbr_init ((ph_u8) (planetIndex (world) + 1));
    sys_side_hook = side_generate;  /* (LoadPlanet: the scan nodes) */

    sys_enter_orbit (world);
    while (g_sys.comm != SYS_NO_COMM)
    {
        /* the conversation: its program is to come */
        orbr_message ("CONVERSATION", "(to come)", 0);
        wait_fire ();
        npc_reinit ();              /* (as if its ships were destroyed) */
        sys_comm_over (world);
    }
    if (g_uqm.activity & START_ENCOUNTER)
    {
        /* a battle: its program is to come */
        orbr_message ("ENCOUNTER", "(to come)", 0);
        wait_fire ();
        g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
    }
    if (g_sys.orbit && !(g_uqm.activity & END_INTERPLANETARY))
    {
        orbr_report (world);
        scan_menu (world);
    }
    bm_off ();
    if (g_uqm.activity & END_INTERPLANETARY)
    {
        /* the flagship taken out of the system (the Chmmr, the Ur-Quan:
         * later phases): hyperspace */
        orb_end ();
        g_res.next = PRG_ID_HYPER;
    }
    else
    {
        grp_park ();                /* (the flight goes on with them) */
        g_res.next = PRG_ID_SOLARSYS;
    }
    g_res.prev = PRG_ID_ORBIT;
    res_switch ();
#endif
    return 0;
}
