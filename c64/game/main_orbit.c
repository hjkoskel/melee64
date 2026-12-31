/*
 *  main_orbit.c - the ORBIT program (C64FULLUQMPORT.md §7.6): the
 *  flagship in orbit (EnterPlanetOrbit) of the world SOLARSYS left in
 *  g_uqm.in_orbit, its conversations, the planet report and the scans
 *  (game/orbr64.c, the nodes game/side64.c) beside the turning planet
 *  (game/orbsph64.h: its overlays orbtopo, orbsph), the lander's dispatch (the
 *  LANDER program, §7.8: the spot picked on the map, the hand-over
 *  lander64.h lnd_ho; back from it, the orbit again).  Then
 *  SOLARSYS again (the inner
 *  view: ship_facing is set), or HYPER when the orbit ends the system's
 *  flight (END_INTERPLANETARY).
 *
 *  Until their programs exist: a conversation is a message (its ships
 *  destroyed, as if the player won), a battle the same; fire or RETURN
 *  goes on.  Under the report the scan menu: the joystick left and right
 *  choose, fire or RETURN scans (Mineral, Energy, Bio), lands or leaves
 *  orbit; either during a scan's sweep shows it whole.  Land: the
 *  joystick moves the spot on the map, fire or RETURN lands there,
 *  RUN/STOP does not.  OR_TRIP: the three scans, the landing at the
 *  map's centre (LANDER's trip build plays), then, back, out.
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
#include "game/campcall64.h"
#include "game/gstate64.h"
#include "game/worlds64.h"
#include "game/orbit64.h"
#include "game/grp64.h"
#include "game/orbr64.h"
#include "game/side64.h"
#include "game/bitmap64.h"
#include "game/input64.h"
#include "game/lander64.h"
#include "game/sis64.h"
#include "game/orbsph64.h"
#include "data/lander64.h"
#include "data/sphere64.h"
#ifdef OR_RCHK
#include "game/ortest64.h"
#endif
#ifdef MUS_MODE
#include "game/music64.h"
extern const unsigned char orb_tune[];  /* game/orbmus_c64.s */
#endif

void irq_install (void);
extern volatile unsigned char frame_count;  /* irq_c64.s */
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char in_keys (void);               /* keys_c64.s */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);

/* the turning planet's (orbsph64.h; orbtick_c64.s reads it: not cleared
 * at the start, as LOWBSS) */
#pragma bss-name (push, "LOWBSS")
orb_sph orb_sp;
ph_s8 orb_row[MAP_WIDTH];
#pragma bss-name (pop)

#define K_RETURN 1
#define K_M      36
#define K_STOP   63

/* (the files' names in PETSCII: its lower case letters are ASCII's
 * capitals' codes) */
static const char nm_otopo[] = "ORBTOPO", nm_osph[] = "ORBSPH";

/* orb_sp: the turning planet of world (its sun's place, a moon's
 * planet's; its band, tilt: g_sys.info); 0: not a world's (the
 * starbase, the Sa-Matra), none (test_orbit.c: the same) */
static ph_u8
planet_params (sys_desc *world)
{
    const sys_desc *p = worldIsMoon (world) ? world->prev : world;
    ph_i16 temp = g_sys.info.SurfaceTemperature;
    ph_u8 t = (ph_u8) (world->data_index & ~PLANET_SHIELDED);

    if (t >= NUMBER_OF_PLANET_TYPES)
        return 0;
    orb_sp.seed = world->rand_seed;
    orb_sp.type = world->data_index;
    orb_sp.band = (ph_u8) (temp > HOT_THRESHOLD ? 2
            : temp > COLD_THRESHOLD ? 1 : 0);
    orb_sp.sun_x = p->x;
    orb_sp.sun_y = p->y;
    orb_sp.tilt = (ph_u8) g_sys.info.AxialTilt;
    io_copy (orb_sp.terr, lnd_terrain[t][orb_sp.band], 5);
    io_copy (orb_sp.topo, plan_topo[t], sizeof orb_sp.topo);
    return 1;
}

#ifdef ORB_GEV
/* the clock moved (game/sysspec64.c ZapToUrquanEncounter, the only one
 * in ORBIT): the clock and the events are the file gevo
 * (game/orbclk64.c), loaded at ORB_OVL_AT as the planet's overlays, the
 * screen off (ORBIT leaves the system after it) */
ph_u16 orb_days;

void
MoveGameClockDays (ph_u16 days)
{
    bm_off ();
    orb_days = days;
    while (disk_load ("GEVO", 0) != 0)
        ;
    orb_unpack ();
    ((void (*) (void)) ORB_OVL_AT) ();
}
#endif

/* the planet of orb_sp: its half map, its picture (both overlays in the
 * bitmap's RAM: the screen off) */
static void
planet_build (void)
{
    ls_show ();                     /* (seconds: "Going into orbit") */
    while (disk_load (nm_otopo, 0) != 0)
        ;
    orb_unpack ();
    orb_topo ();
    while (disk_load (nm_osph, 0) != 0)
        ;
    orb_unpack ();
    orb_sph_init ();
}

#ifdef OR_RCHK
#define OR_PLANETS 10
#define OR_MARKS 64                 /* (ortest64.c's stars: 54) */
/* 'O' 'R', the marks (n), then each mark's orb_checksum, the star,
 * bm_hash (6 bytes); after the stars', the planets': the sprites' CRC
 * after the first picture, the records, after ORB_TURNS columns */
unsigned char g_or_out[4 + OR_MARKS * 6];

/* the planets checked: the first world of each type, OR_PLANETS (the
 * ones before the next stars' IODATA is gone) */
static orb_sph chk_sp[OR_PLANETS];
static ph_u8 chk_n;
static ph_u8 chk_types[NUMBER_OF_PLANET_TYPES];

/* CRC-16 (0x1021) of n bytes on from c (tools/orbcheck/orbmodel.c) */
static ph_u16
crc_of (const ph_u8 *p, ph_u16 n, ph_u16 c)
{
    ph_u8 b;

    for (; n; --n, ++p)
    {
        c ^= (ph_u16) (*p << 8);
        for (b = 0; b < 8; ++b)
            c = (ph_u16) (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1);
    }
    return c;
}

static void
rchk_planets (void)
{
    ph_u8 i, k, n = g_or_out[2];
    ph_u16 c;
    unsigned char *o;

    for (i = 0; i < chk_n && n < OR_MARKS; ++i, ++n)
    {
        orb_sp = chk_sp[i];
        planet_build ();
        o = g_or_out + 4 + n * 6;
        c = crc_of ((const ph_u8 *) ORB_SPR, 768, 0xFFFF);
        o[0] = (unsigned char) c;
        o[1] = (unsigned char) (c >> 8);
        o[2] = *(const ph_u8 *) (ORB_RENDT + SPH_SY - 1);
        o[3] = 0;
        for (k = 0; k < ORB_TURNS * 5; ++k)
            orb_tick_now ();
        c = crc_of ((const ph_u8 *) ORB_SPR, 768, 0xFFFF);
        c = crc_of ((const ph_u8 *) 0xC3F8u, 6, c);
        o[4] = (unsigned char) c;
        o[5] = (unsigned char) (c >> 8);
        g_or_out[2] = (unsigned char) (n + 1);
    }
}

static ph_u16
rchk_reported (sys_desc *world)
{
    ph_u16 h;
    ph_u8 s;

    if (chk_n < OR_PLANETS && planet_params (world)
            && !chk_types[orb_sp.type & ~PLANET_SHIELDED])
    {
        chk_types[orb_sp.type & ~PLANET_SHIELDED] = 1;
        chk_sp[chk_n++] = orb_sp;
    }

    orbr_init ((ph_u8) (planetIndex (world) + 1));
    orbr_count (world);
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
static unsigned char key;           /* controls ()'s key (kb_scan) */

/* the controls: the joystick, the keys, RETURN as fire */
static unsigned char
controls (void)
{
    unsigned char joy = (unsigned char) (in_joy (2) | in_keys ());

    key = kb_scan ();
    if (key == K_RETURN)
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
        orb_tick ();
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
        orb_tick ();
#ifdef OR_TRIP
    return 0;
#else
    return (unsigned char) ((controls () & IN_FIRE) != 0);
#endif
}

static ph_u8 orb_at;                /* g_uqm.in_orbit as it came */
/* the landing spot (scan.c's planetLoc, in map pixels) */
static ph_u8 land_x = MAP_WIDTH >> 1, land_y = MAP_HEIGHT >> 1;

#ifndef OR_TRIP
/* PickPlanetSide: the spot on the map (1), or not (0) */
static ph_u8
pick (sys_desc *world)
{
    ph_u8 joy, f = frame_count;

    orbr_land_map (world);
    orbr_cursor (land_x, land_y);
    while (controls () & IN_FIRE)
        ;
    for (;;)
    {
        while (f == frame_count)
            orb_tick ();
        f = frame_count;
        joy = controls ();
        if (joy & IN_FIRE)
            return 1;
        if (key == K_STOP)
            return 0;
        if (!(joy & (IN_LEFT | IN_RIGHT | IN_UP | IN_DOWN)))
            continue;
        orbr_cursor (land_x, land_y);
        if (joy & IN_LEFT)
            land_x = (ph_u8) (land_x ? land_x - 1 : MAP_WIDTH - 1);
        if (joy & IN_RIGHT)
            land_x = (ph_u8) (land_x + 1 < MAP_WIDTH ? land_x + 1 : 0);
        if ((joy & IN_UP) && land_y)
            --land_y;
        if ((joy & IN_DOWN) && land_y + 1 < MAP_HEIGHT)
            ++land_y;
        orbr_cursor (land_x, land_y);
    }
}
#endif

/* the storage bays' room (the bays' capacity - TotalElementMass) */
static ph_u16
bay_room (void)
{
    ph_u8 i;
    ph_u16 cap = 0;

    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        if (g_uqm.module_slots[i] == STORAGE_BAY)
            cap += STORAGE_BAY_CAPACITY;
    return (ph_u16) (cap > g_uqm.element_mass ? cap - g_uqm.element_mass
            : 0);
}

/* DispatchLander: the fuel (getLandingFuelNeeded), the hand-over, the
 * LANDER program; back here only if the lander cannot go (DoScan's
 * checks: a shield, a gas giant, too little fuel, no lander, no crew;
 * a message) or the spot is not picked */
static void
land (sys_desc *world)
{
    lnd_ho *h = (lnd_ho *) LND_HO_AT;
    ph_u16 fuel = (ph_u16) (g_sys.info.SurfaceGravity << 1);
    ph_u8 k;
    lnd_node *n;

    if (fuel > 3 * FUEL_TANK_SCALE)
        fuel = 3 * FUEL_TANK_SCALE;
    if ((world->data_index & PLANET_SHIELDED)
            || g_sys.info.AtmoDensity == GAS_GIANT_ATMOSPHERE
            || g_uqm.fuel < fuel || !g_uqm.landers || !g_uqm.crew_enlisted)
    {
        orbr_message ("NO LANDING", (world->data_index & PLANET_SHIELDED)
                ? "a shield" : g_sys.info.AtmoDensity == GAS_GIANT_ATMOSPHERE
                ? "a gas giant" : g_uqm.fuel < fuel ? "too little fuel"
                : !g_uqm.landers ? "no lander" : "no crew", 0);
        wait_fire ();
        return;
    }
#ifndef OR_TRIP
    if (!pick (world))
        return;
#endif
    g_uqm.fuel -= fuel;
    bm_off ();                      /* (its bitmap's RAM: the hand-over) */
    h->magic[0] = LND_HO_MAGIC0;
    h->magic[1] = LND_HO_MAGIC1;
    h->star = g_uqm.cur_star;
    h->planet = g_uqm.ip_planet;
    h->orbit = orb_at;
    memcpy (h->taken, g_sys.retrieved, sizeof h->taken);
    h->w.type = (ph_u8) (world->data_index & ~PLANET_SHIELDED);
    h->w.seed = world->rand_seed;
    h->w.tectonics = (ph_u8) g_sys.info.Tectonics;
    h->w.weather = (ph_u8) g_sys.info.Weather;
    h->w.temperature = g_sys.info.SurfaceTemperature;
    h->w.land_x = (ph_i16) ((ph_i16) land_x << MAG_SHIFT);
    h->w.land_y = (ph_i16) ((ph_i16) land_y << MAG_SHIFT);
    h->w.free_space = bay_room ();
    h->w.planet = (ph_u8) (g_uqm.ip_planet - 1);
    h->w.moon = (ph_u8) (orb_at == 1 ? MATCH_PLANET : orb_at - 2);
    h->w.disc = g_sys.info.disc;
    h->w.disc_index = g_sys.info.disc_index;
    h->w.disc_n = DISC_VISITS (g_sys.info.disc);
    h->w.n_nodes = side_n;
    for (k = 0, n = h->w.node; k < side_n; ++k, ++n)
    {
        n->scan_n = side_scan[k];
        n->x = side_x[k];
        n->y = side_y[k];
        n->type = side_type[k];
        n->size = side_size[k];
        n->amount = side_amt[k];
    }
    grp_park ();
    g_uqm.in_orbit = orb_at;
    g_res.next = PRG_ID_LANDER;
    g_res.prev = PRG_ID_ORBIT;
    res_switch ();
}

static void to_comm (ph_u8 conv);

/* the scan menu until Leave (scan.c's DoScan, in the window); M: the
 * ship's menu (COMM; back into this orbit, its scan menu again) */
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
    if (g_res.prev != PRG_ID_LANDER)
    {
        orbr_menu (ORBR_LAND);
        land (world);
    }
#else
    unsigned char joy, was = 0xFF;

    orbr_menu (lit);
    for (;;)
    {
        orb_tick ();
        joy = controls ();
        if (key == K_M)
            to_comm (COMM_MENU);
        if ((joy & ~was) & IN_LEFT)
            lit = (unsigned char) ((lit + ORBR_ITEMS - 1) % ORBR_ITEMS);
        else if ((joy & ~was) & IN_RIGHT)
            lit = (unsigned char) ((lit + 1) % ORBR_ITEMS);
        else if ((joy & ~was) & IN_FIRE)
        {
            if (lit == ORBR_LEAVE)
                break;
            if (lit == ORBR_LAND)
            {
                /* (back: no landing; the map shows the nodes) */
                land (world);
                orbr_menu (lit);
                was = controls ();
                continue;
            }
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

#ifndef OR_RCHK
/* the turning planet (orbsph64.h), then the screen anew; not a world's:
 * none */
static void
planet (sys_desc *world)
{
    if (!planet_params (world))
        return;
    planet_build ();
    spec_forget ();                 /* (its slot's RAM: the planet's) */
    orbr_init ((ph_u8) (planetIndex (world) + 1));
    *(volatile ph_u8 *) 0xD015 = 0x3F;
    orb_sp.last = frame_count;
    orb_sp.shown = 1;
}

/* to COMM (camp_call), to come back into this orbit */
static void
to_comm (ph_u8 conv)
{
    bm_off ();
    grp_park ();
    g_uqm.in_orbit = orb_at;
#ifdef OR_TRIP
    g_res.u.camp.flags |= RBF_AUTO; /* (the trip: COMM with no player) */
#endif
    camp_call (PRG_ID_ORBIT, conv);
}
#endif

int
main (void)
{
#ifndef OR_RCHK
    sys_desc *world;
    ph_u8 again, landed;
#endif

    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    in_init ();
    orb_sp.shown = 0;

#ifdef OR_RCHK
    uqm_new_game ();
    bm_init ();
    or_selftest (rchk_marked, rchk_reported);
    rchk_planets ();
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
    orb_at = g_uqm.in_orbit;
    world = orb_load ();
    /* the nodes the lander took here (GetPlanetInfo: the worlds' list,
     * game/worlds64.h) */
    {
        ph_u8 k[2];

        wl_key (k, g_uqm.cur_star, g_uqm.ip_planet, orb_at);
        wl_get (k, g_sys.retrieved);
    }
    if (g_res.battle == RES_BATTLE_CAMP
            && (LOBYTE (g_uqm.activity) == IN_LAST_BATTLE
            || LOBYTE (g_uqm.activity) == WON_LAST_BATTLE))
    {
        /* the Sa-Matra destroyed (its battle lost: BATTLE's game over):
         * the end, starcon.c's Victory (SLIDES: the ending's slides, a
         * test's at once), then COMM's outtakes and credits */
        ph_u8 test = (ph_u8) (g_res.u.camp.flags & RBF_AUTO);

        camp_back ();
        g_uqm.activity = WON_LAST_BATTLE;
        g_uqm.comm = COMM_ENDING;
        g_res.u.slides.which = RSL_FINAL;
        g_res.u.slides.back = PRG_ID_COMM;
        g_res.u.slides.flags = (ph_u8) (test ? RSLF_AUTO : 0);
        g_res.next = PRG_ID_SLIDES;
        g_res.prev = PRG_ID_ORBIT;
        res_switch ();
    }
    if (g_res.battle == RES_BATTLE_CAMP && g_uqm.comm == COMM_STARBASE)
    {
        /* back from the starbase: CleanupAfterStarBase, out into the
         * system (not the orbit again) */
        camp_back ();
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0);
        g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
        grp_park ();
        g_res.next = PRG_ID_SOLARSYS;
        g_res.prev = PRG_ID_ORBIT;
        res_switch ();
    }
    orbr_init ((ph_u8) (planetIndex (world) + 1));
    sys_side_hook = side_generate;  /* (LoadPlanet: the scan nodes) */

    again = g_res.battle == RES_BATTLE_CAMP
            && g_uqm.comm_resume == SYS_RESUME_ORBIT;
    if (g_res.battle == RES_BATTLE_CAMP && !again)
    {
        /* back from a conversation (COMM, maybe a battle): the
         * generator goes on where it asked for it, with the ships
         * left */
        sys_orbit_again (world);
        g_sys.resume = g_uqm.comm_resume;
        camp_to_npcs ();
        sys_comm_over (world);
    }
    else
    {
        camp_back ();               /* (Fwiffo's: as a game loaded) */
        g_uqm.comm_resume = 0;
        sys_enter_orbit (world);
    }
    landed = g_res.prev == PRG_ID_LANDER
            || (g_res.prev == PRG_ID_COMM && g_uqm.comm == COMM_REPORT);
    if (landed || again
            || (g_res.prev == PRG_ID_COMM && g_uqm.comm == COMM_MENU))
    {
        /* back from the surface, the ship's menu (a saved game loaded
         * too) or the reports: UQM's scan menu goes on (the orbit's
         * generator, made again here for the nodes, starts nothing; the
         * reports given are not given again) */
        g_sys.comm = SYS_NO_COMM;
        g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
        if (g_res.prev == PRG_ID_COMM && g_uqm.comm == COMM_REPORT)
        {
            g_sys.info.disc = g_res.u.lrep.disc_after;
            g_sys.info.disc_index = g_res.u.lrep.index_after;
        }
        g_sys.shown = 0;
        if (landed && GET_GAME_STATE (FOUND_PLUTO_SPATHI) == 1)
        {
            /* scan.c DispatchLander: Fwiffo's Eluder (1 crew), the
             * Spathi's conversation, then this orbit again */
            npc_reinit ();
            CloneShipFragment (SPATHI_SHIP, 1);
            g_sys.npc_name[0] = NAME_OFFSET + NUM_CAPTAINS_NAMES;
            camp_from_npcs ();
            g_uqm.comm_resume = SYS_RESUME_ORBIT;
            to_comm (SPATHI_CONVERSATION);
        }
    }
    else if (g_sys.shown)
    {
        /* DoDiscoveryReport: COMM shows it */
        g_res.u.lrep.n = 1;
        g_res.u.lrep.disc[0] = g_sys.shown;
        g_res.u.lrep.index[0] = g_sys.shown_index;
        g_res.u.lrep.disc_after = g_sys.info.disc;
        g_res.u.lrep.index_after = g_sys.info.disc_index;
        to_comm (COMM_REPORT);
    }
    if (g_sys.comm != SYS_NO_COMM)
    {
        /* InitCommunication: the COMM program, back here (in this
         * orbit, the system's groups kept) */
        camp_from_npcs ();
        g_uqm.comm_resume = g_sys.resume;
        to_comm ((ph_u8) g_sys.comm);
    }
    if (g_uqm.activity & START_ENCOUNTER)
    {
        if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == 0xFF)
        {
            /* the starbase (starcon.c: VisitStarBase) */
            g_res.u.camp.n = 0;
            g_res.u.camp.infinite = 0;
            to_comm (COMM_STARBASE);
        }
        if (LOBYTE (g_uqm.activity) != IN_HYPERSPACE)
        {
            /* RaceCommunication: the Sa-Matra's (IN_LAST_BATTLE: COMM
             * has its ship), back here after it */
            g_res.u.camp.n = 0;
            to_comm (COMM_SHIPS);
        }
        /* ZapToUrquanEncounter: out of the system, HYPER starts the
         * encounter (its first) */
        g_uqm.activity |= END_INTERPLANETARY;
    }
    if (g_sys.orbit && !(g_uqm.activity & END_INTERPLANETARY))
    {
        orbr_count (world);
        planet (world);
        orbr_report (world);
#ifdef MUS_MODE
        mus_start (orb_tune);       /* (after the setup: its loads and
                                     * its long sei) */
#endif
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
