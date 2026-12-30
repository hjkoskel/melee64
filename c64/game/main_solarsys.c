/*
 *  main_solarsys.c - the SOLARSYS program (C64FULLUQMPORT.md §7.6):
 *  interplanetary flight in a solar system (game/ss64.c), its screen
 *  (game/ssr64.c).
 *
 *  From HYPER (it entered the system g_uqm.cur_star, ship_facing 0, and
 *  set g_uqm.star: uqm_set_star) or again after another program
 *  (ship_facing: the flagship's facing + 1: after ORBIT, the inner
 *  view).  Into orbit: the ORBIT program (g_uqm.in_orbit: the world).
 *  Out of the system: back to HYPER, the flagship appearing there.
 *
 *  SS_TRIP: the trip (tools/vicetrip.sh): game/sstrip64.c flies instead
 *  of the player.
 *
 *  SS_RCHK: the check (game/sstest64.c) instead of the player: each
 *  mark's checksums and screen hash into g_ss_out, then 'S' 'O'; the
 *  cycles of the frames (tools/vicess.sh).
 *
 *  Strict C89.
 */

#include <string.h>

#include "game/res64.h"
#include "game/gstate64.h"
#include "game/ss64.h"
#include "game/campcall64.h"
#include "game/ssr64.h"
#include "game/bitmap64.h"
#include "game/ipdraw64.h"
#include "game/input64.h"
#ifdef SS_RCHK
#include "game/sstest64.h"
#endif
#ifdef SS_TRIP
#include "game/sstrip64.h"
#endif
#ifdef MUS_MODE
#include "game/music64.h"
extern const unsigned char ss_tune[];   /* game/ssmus_c64.s */
#endif

extern volatile unsigned char frame_count;  /* irq_c64.s */
#define VIC_BORDER (*(volatile unsigned char *) 0xD020)
void irq_install (void);
unsigned char in_keys (void);               /* keys_c64.s */

#ifdef GEV_LOAD
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);

/* the rare game events' file (gameev64.c), when one falls due: into the
 * bitmap after the loader's save (gev_c64.s), the screen blank; the
 * view is drawn anew after (main) */
void
gev_load (void)
{
    /* (bit 7 read is the beam's line, written the raster IRQ's: 0, or
     * below line 255 the IRQ's line would be past the frame's end, the
     * game stopped for good) */
    *(volatile unsigned char *) 0xD011 &= (unsigned char) ~0x90;
    while (disk_load ("gevs", 0) != 0)
        VIC_BORDER = 2;
    VIC_BORDER = 0;
    gev_unpack ();
    gev_in = 1;
}
#endif

#ifdef SS_PANEL
void pn_unpack (void);

/* the panel's picture (game/sspanel64.c, the file spnl): loaded into the
 * bitmap's RAM where the events' file goes (GEV_SLOT, below the
 * picture), drawn there once; as the program starts (its entry code
 * done) and after the events' file took the bitmap */
static void
pn_load (void)
{
    while (disk_load ("spnl", 0) != 0)
        VIC_BORDER = 2;
    VIC_BORDER = 0;
    pn_unpack ();
    ((void (*) (void)) 0xE300) ();
}
#endif

#ifdef SS_RCHK
#define CIA2 ((volatile unsigned char *) 0xDD00)

static void
cyc_start (void)
{
    CIA2[0x0F] = 0;
    CIA2[0x0E] = 0;
    CIA2[0x04] = CIA2[0x05] = CIA2[0x06] = CIA2[0x07] = 0xFF;
    CIA2[0x0F] = 0x51;
    CIA2[0x0E] = 0x11;
}

static unsigned long
cyc (void)
{
    unsigned char a0, a1, b0, b1, c1;

    do
    {
        b0 = CIA2[0x06];
        b1 = CIA2[0x07];
        a1 = CIA2[0x05];
        a0 = CIA2[0x04];
        c1 = CIA2[0x06];
    } while (b0 != c1 || b1 != CIA2[0x07]);
    return ~((unsigned long) b1 << 24 | (unsigned long) b0 << 16
            | (unsigned) a1 << 8 | a0);
}

#ifdef SS_DBG
#define SS_MARKS 60                 /* (a visit's frames: sstest64.c) */
#define SS_REC 8                    /* + ip_x, ip_y, ship_x, ship_y */
#else
#define SS_REC 2
#define SS_MARKS 272                /* (54 systems x 5, the drift) */
#endif
/* 'S' 'O', the marks (n), then each mark's ss_checksum, the world for
 * ORBIT and bm_hash folded (SS_MARK: 2 bytes) */
/* where the flagship's sprites are (the check makes none; tools/vicess.sh
 * with SS_ADDR=c400) */
#define g_ss_out ((unsigned char *) 0xC400)
/* the frames' cycles: ss_step summed, ssr_frame summed (each / 16: a
 * sum of 88,000 frames' would overflow), the frames,
 * the most a frame took without a redraw, the most with one, the
 * redraws; the IP groups' passes summed (/ 16; ss64.c), the groups moved;
 * the redraws' ssr_frame summed (/ 16); the timers' own cycles: an empty
 * interval (cyc to cyc), the IP groups' timers in a step (tools/vicess.sh
 * takes them off) */
unsigned long g_ss_prof[11];
static unsigned long step_start;
static ph_i16 last_radius;
static ph_u8 last_inner;

static void
rchk_marked (ph_u16 n, const char *name, ph_u16 star, ph_u16 frames,
        ph_u16 sum, ph_u16 osum)
{
    unsigned char *o = g_ss_out + 4 + n * SS_REC;
    ph_u16 h;

    (void) star;
    (void) frames;
    if (n >= SS_MARKS)
        return;
    (void) name;
    ssr_frame ();
    h = SS_MARK (sum, osum, bm_hash ());
    o[0] = (unsigned char) h;
    o[1] = (unsigned char) (h >> 8);
#ifdef SS_DBG
    o[2] = (unsigned char) sum;
    o[3] = (unsigned char) (sum >> 8);
    o[4] = (unsigned char) g_uqm.ip_x;
    o[5] = (unsigned char) (g_uqm.ip_x >> 8);
    o[6] = (unsigned char) g_uqm.ip_y;
    o[7] = (unsigned char) (g_uqm.ip_y >> 8);
#endif
    g_ss_out[2] = (unsigned char) (n + 1);
    g_ss_out[3] = (unsigned char) ((n + 1) >> 8);
    last_radius = -1;               /* (the next frame: not timed) */
    step_start = cyc ();
}

static unsigned long grp_t0;

void
rchk_grp_t0 (void)
{
    grp_t0 = cyc ();
}

/* (sstest64.c: just before ss_step) */
void
rchk_step_t0 (void)
{
    step_start = cyc ();
}

void
rchk_grp_t1 (ph_u8 n)
{
    g_ss_prof[6] += (cyc () - grp_t0) >> 4;
    g_ss_prof[7] += n;
}

static void
rchk_stepped (ph_u8 ev)
{
    unsigned long t0, t1, d;
    ph_u8 redraw = last_radius != g_ss.radius || last_inner != g_ss.inner;

    (void) ev;
    t0 = cyc ();
    ssr_frame ();
    t1 = cyc ();
    if (last_radius >= 0)
    {
        g_ss_prof[0] += (t0 - step_start) >> 4;
        g_ss_prof[1] += (t1 - t0) >> 4;
        ++g_ss_prof[2];
        d = t1 - step_start;
        if (redraw)
        {
            ++g_ss_prof[5];
            g_ss_prof[8] += (t1 - t0) >> 4;
            if (d > g_ss_prof[4])
                g_ss_prof[4] = d;
        }
        else if (d > g_ss_prof[3])
            g_ss_prof[3] = d;
    }
    last_radius = g_ss.radius;
    last_inner = g_ss.inner;
    step_start = cyc ();
}

/* the timers' own cycles: the least of 8 tries (interrupts) */
#ifdef __CC65__
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
static void
rchk_calib (void)
{
    unsigned long a, e = ~0UL, g = ~0UL;
    ph_u8 k;

    for (k = 0; k < 8; ++k)
    {
        a = cyc ();
        a = cyc () - a;
        if (a < e)
            e = a;
        a = cyc ();
        rchk_grp_t0 ();
        rchk_grp_t1 (0);
        a = cyc () - a;
        if (a < g)
            g = a;
    }
    g_ss_prof[9] = e;
    g_ss_prof[10] = g - e;
    g_ss_prof[6] = 0;
}
#ifdef __CC65__
#pragma code-name (pop)
#endif
#endif

#ifdef __CC65__
extern unsigned char _SSBSS_RUN__[], _SSBSS_SIZE__[];
#endif

#ifndef SS_RCHK
/* to another program (the screen off) */
static void go (unsigned char next)
{
    bm_off ();
    g_res.next = next;
    g_res.prev = PRG_ID_SOLARSYS;
    res_switch ();
}
#endif

int
main (void)
{
#ifndef SS_RCHK
    unsigned char last, inp, ev;
#ifdef SS_TRIP
    unsigned char back;
#else
    unsigned char joy;
#endif
#endif

#ifdef __CC65__
    memset (_SSBSS_RUN__, 0, (unsigned) _SSBSS_SIZE__);  /* (prg.cfg) */
#endif
    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    in_init ();

#ifdef SS_RCHK
    memset (g_ss_prof, 0, sizeof g_ss_prof);
    uqm_new_game ();
    memset (g_ss_out, 0, 4 + SS_MARKS * SS_REC);
    cyc_start ();
    rchk_calib ();                  /* (ENTCODE: before the bitmap) */
    ssr_init ();
    step_start = cyc ();
    last_radius = -1;
    ss_selftest (rchk_marked, rchk_stepped);
    g_ss_out[1] = 0x4F;             /* 'O' */
    g_ss_out[0] = 0x53;             /* 'S' */
    for (;;)
        ;
#else

    if (!g_res.game_ok)
        go (PRG_ID_HYPER);          /* no game: HYPER makes one (SOLARSYS
                                     * has no star table) */
#ifdef SS_TRIP
    back = g_uqm.ship_facing != 0;  /* (from ORBIT: out of the system) */
#endif
    ss_enter ();
#ifdef SS_TRIP
    back |= ss_trip_init ();        /* (ENTCODE: before ssr_init) */
#endif
#ifdef SS_PANEL
    pn_load ();                     /* (over the entry code: after it) */
#endif
    ssr_init ();
#ifdef MUS_MODE
    mus_start (ss_tune);            /* solarsys.c SpaceMusic: as the
                                     * flight starts (after the setup's
                                     * loads) */
#endif
    last = frame_count;

    for (;;)
    {
        /* 25 frames a second: every other raster interrupt */
        while ((unsigned char) (frame_count - last) < 2)
            ;
        last = (unsigned char) (last + 2);
        if ((unsigned char) (frame_count - last) > 4)
            last = frame_count;     /* behind: do not catch up */

#ifdef SS_TRIP
        inp = ss_trip_input (back);
#else
        joy = in_joy (2) | in_keys ();
        inp = 0;
        if (joy & IN_LEFT)
            inp |= SS_LEFT;
        if (joy & IN_RIGHT)
            inp |= SS_RIGHT;
        if (joy & IN_UP)
            inp |= SS_THRUST;
#endif

#ifndef SS_TRIP
        if ((joy & IN_FIRE)
                || (unsigned char) (g_uqm.crew_enlisted >> 8) == 0xFF)
        {
            /* the ship's menu (COMM; back as it was: the groups
             * parked), or the game's end (the Kohr-Ah's last cleansing:
             * the crew ~0, the only one with its high byte $FF) */
            ss_save ();
            bm_off ();
            camp_call (PRG_ID_SOLARSYS, COMM_MENU);
        }
#endif
        ev = ss_step (inp);
        if (ev & SE_MEET)
        {
            /* an encounter: its ships to COMM, the conversation, maybe
             * the battle, then this system again (the trip: none, the
             * flight goes on) */
#ifndef SS_TRIP
            if (ss_meet ())
            {
                camp_from_npcs ();
                bm_off ();
                camp_call (PRG_ID_SOLARSYS, COMM_SHIPS);
            }
#endif
            ss_encounter_end ();
        }
        if (ev & SE_ORBIT)
        {
            /* EnterPlanetOrbit: the ORBIT program (it comes back here) */
            go (PRG_ID_ORBIT);
        }
        if (g_uqm.activity & END_INTERPLANETARY)
        {
            ss_end ();
            go (PRG_ID_HYPER);
        }
#ifdef GEV_LOAD
        if (gev_in)                 /* the rare events' file took the */
        {                           /* bitmap: the view anew */
            ssr_invalidate ();
#ifdef SS_PANEL
            pn_load ();
#endif
        }
#endif
        ssr_frame ();               /* (main's one call: vicecamp.py) */
#ifdef SS_PANEL
        ip_date ();
#endif
#ifdef GEV_LOAD
        if (gev_in)
        {
            gev_in = 0;
            *(volatile unsigned char *) 0xD011 =   /* (bit 7: gev_load) */
                (unsigned char) ((*(volatile unsigned char *) 0xD011 & 0x7F)
                                 | 0x10);
        }
#endif
    }
#endif
    return 0;
}
