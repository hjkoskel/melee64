/*
 *  main_hyper.c - the HYPER mode program (game/res64.h,
 *  C64FULLUQMPORT.md §7.3, §7.4): hyperspace and QuasiSpace
 *  (game/hyper64.c) on the screen (game/hyrender64.c) at 25 frames a
 *  second.
 *
 *  Joystick (port 2) or cursor keys: left and right turn, up thrusts;
 *  fire or RETURN: the hyperspace menu, for now the STARMAP program
 *  (its RUN/STOP comes back here, the flagship as it was).
 *
 *  Until the programs of the later phases exist, stubs: a new game
 *  leaves Sol at once (as if the Starbase had been visited); meeting an
 *  encounter shows the race and ends in peace; a star's system shows
 *  its name; then the flagship appears again where it was.
 *
 *  HY_RCHK: the simulation check instead (game/hytest64.c), drawing
 *  every frame: each mark's hy_checksum and hr_hash in g_hy_out, then
 *  'H' 'Y' (tools/vicehy.sh reads it), and the cycles the simulation
 *  and the drawing took in g_hy_prof.
 *
 *  Strict C89.
 */

#include <string.h>

#include "game/physics64.h"

/* the program's own file (hyper.cfg) to $E000, after hr_setup has
 * copied the sprites and the font there into the VIC's bank: the code
 * and data run there; the rare game events' (gameev64.c GEV_LOAD), to
 * its slot.  PETSCII names: before the ASCII charmap. */
static const char nm_hi[] = "hyhi";
#ifdef GEV_LOAD
static const char nm_gev[] = "gevh";
#endif
#ifdef HY_MUSIC
static const char nm_hymus[] = "hymus";
static const char nm_qumus[] = "qumus";
#endif

/* the messages are ASCII, as the panel's font: cc65 would make the
 * literals PETSCII */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

#include "game/res64.h"
#include "game/gstate64.h"
#include "game/hyper64.h"
#include "game/hyrender64.h"
#include "game/hytest64.h"
#include "game/input64.h"
#ifndef HY_RCHK
#include "data/stars64.h"
#define FLEET64_NAMES
#define FLEET64_NO_COLOR
#undef FLEET64_DATA_H
#include "data/fleet64.h"
#include "game/campcall64.h"
#include "data/plan64.h"           /* (ARILOU_CONVERSATION) */
#endif

extern volatile unsigned char frame_count;  /* irq_c64.s */
extern unsigned char disk_device;           /* disk_c64.s */
extern unsigned char _LOWBSS_RUN__, _LOWBSS_SIZE__;     /* hyper.cfg */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
void irq_install (void);
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char in_keys (void);               /* keys_c64.s */

/* the matrix codes (kbd_c64.s) of the keys used */
#define K_RETURN 1
#define K_M      36

/* frames a stub's message stays (or until fire) */
#define STUB_FRAMES 75

#ifdef HY_RCHK
/* CIA #2's timers as one 32-bit cycle counter (A counts cycles, B its
 * underflows), as main_starmap.c */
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

/* hy_c64.s: the cycles from CIA 2's timers A and B, counting up */
unsigned long hy_cyc (void);

#define cyc hy_cyc
#ifdef HY_PROF
/* the parts of the frames of one segment (HY_PROF_SEG, default 1:
 * to_star, the flight from Sol to a star); [11]: the frames */
#ifndef HY_PROF_SEG
#define HY_PROF_SEG 1
#endif
/* (the zero page: no room elsewhere in this build; main zeroes them) */
#pragma bss-name (push, "ZEROPAGE")
unsigned long g_hy_parts[16];
unsigned long hy_prof_t;
unsigned char hy_prof_on;
#pragma bss-name (pop)
#pragma zpsym ("g_hy_parts")
#pragma zpsym ("hy_prof_t")
#pragma zpsym ("hy_prof_on")

void hy_lap (unsigned char i)
{
    unsigned long t;
    if (!hy_prof_on)
        return;
    t = hy_cyc ();
    if (i != 0xFF)
        g_hy_parts[i] += t - hy_prof_t;
    hy_prof_t = t;
}
#endif

/* 'H' 'Y', each mark's hy_checksum and hr_hash, then the cycles / 256
 * (3 bytes) each took from the last */
unsigned char g_hy_out[2 + HY_TEST_MARKS * 7];
/* the cycles of hy_step and of hr_frame, summed; the frames; the most
 * one frame took (both): the frames of the flight (rchk_stepped) */
#pragma bss-name (push, "ZEROPAGE")    /* (main zeroes it) */
unsigned long g_hy_prof[4];
#pragma bss-name (pop)
#pragma zpsym ("g_hy_prof")
static unsigned long rchk_mark;
#ifdef HY_SEGT
static unsigned char seg_t;         /* in segment HY_SEGT (rchk_stepped) */
#endif
#ifdef HY_ONESEG
/* HY_ONESEG=S (with HY_LOOP): the self-test to the end of segment S only,
 * again and again (tools/viceprof.py on one flight) */
#include <setjmp.h>
static jmp_buf seg_done;
#endif

#ifdef RNG_LOG
ph_u32 *rng_log;
#endif
#ifdef HY_TRACE
/* HY_TRACE=M: each frame's hy_checksum before mark M (test_hyper -t M) */
ph_u16 g_hy_trace[600];
static ph_u16 trace_i;
static ph_u8 seg;
#endif

static void
rchk_marked (ph_u8 n, const char *name)
{
    unsigned long t = cyc () - rchk_mark;
    ph_u16 h = hy_checksum (), r = hr_hash ();
    unsigned char *o = g_hy_out + 2 + n * 4;

    (void) name;
#ifdef HY_ONESEG
    if (n == HY_ONESEG)
        longjmp (seg_done, 1);
#endif
#ifdef HY_PROF
    hy_prof_on = (unsigned char) (n + 1 == HY_PROF_SEG);
#endif
#ifdef HY_SEGT
    seg_t = (unsigned char) (n + 1 == HY_SEGT);
#endif
#ifdef HY_TRACE
    seg = (ph_u8) (n + 1);
#endif
    o[0] = (unsigned char) h;
    o[1] = (unsigned char) (h >> 8);
    o[2] = (unsigned char) r;
    o[3] = (unsigned char) (r >> 8);
    o = g_hy_out + 2 + HY_TEST_MARKS * 4 + n * 3;
    o[0] = (unsigned char) (t >> 8);
    o[1] = (unsigned char) (t >> 16);
    o[2] = (unsigned char) (t >> 24);
    rchk_mark = cyc ();
}

/* hytest64.c's frame: hy_step is timed there (hy_rchk_sim) */
static unsigned long step_start;

static void
rchk_stepped (ph_u8 events)
{
    unsigned long t0, t1;

#ifdef HY_TRACE
    if (seg == HY_TRACE && trace_i < 600)
        g_hy_trace[trace_i++] = hy_checksum ();
#ifdef RNG_LOG
    if (seg == HY_TRACE && trace_i == HY_STOP)
        rng_log = (ph_u32 *) (g_hy_trace + 32);
#endif
#ifdef HY_STOP
    /* HY_STOP=F: stop after frame F of it, some state in g_hy_trace */
    if (seg == HY_TRACE && trace_i == HY_STOP + 1)
    {
        const enc64 *e = &g_uqm.enc[0];
        ph_u16 *d = g_hy_trace;
        *d++ = e->origin_x; *d++ = e->origin_y; *d++ = e->radius;
        *d++ = e->star_x; *d++ = e->star_y;
        *d++ = (ph_u16) e->log_x; *d++ = (ph_u16) (e->log_x >> 16);
        *d++ = (ph_u16) e->log_y; *d++ = (ph_u16) (e->log_y >> 16);
        *d++ = e->transition_state; *d++ = e->type; *d++ = e->index;
        *d++ = (ph_u16) g_uqm.seed; *d++ = (ph_u16) (g_uqm.seed >> 16);
        *d++ = g_hy.ux; *d++ = g_hy.uy;
        *d++ = g_uqm.fleet[e->type].actual_strength;
        *d++ = g_uqm.fleet[e->type].loc_x; *d++ = g_uqm.fleet[e->type].loc_y;
        g_hy_out[1] = 0x59;
        g_hy_out[0] = 0x48;
        for (;;)
            ;
    }
#endif
#endif
#ifdef HY_PROF
    if (hy_prof_on)
        ++g_hy_parts[15];
#endif
    t0 = cyc ();

    hr_frame (events);
    hr_commit ();
    t1 = cyc ();
    /* (not the frames after a mark, an entry or a return: those
     * include the test's own work and a mode's start, over 150000;
     * HY_SEGT=S: segment S's only) */
    if (t1 - step_start < 150000uL
#ifdef HY_SEGT
            && seg_t
#endif
            )
    {
        g_hy_prof[0] += t0 - step_start;
        g_hy_prof[1] += t1 - t0;
        ++g_hy_prof[2];
        if (t1 - step_start > g_hy_prof[3])
            g_hy_prof[3] = t1 - step_start;
    }
    step_start = cyc ();
}

static void
rchk_entered (void)
{
    hr_init ();
    step_start = cyc ();
}
#endif

#ifndef HY_RCHK
#ifdef __CC65__
#pragma code-name (push, "HICODE")
#endif
/* (stub_message, encounter: the code under the KERNAL, hyhi: run only
 * from the main loop, after it is loaded) */

/* the message of a stub: what the flagship met */
static void
stub_message (void)
{
    static char l1[11], l2[11];
    const char *s;

    if (g_hy.left_to == HT_ENCOUNTER)
    {
        ph_u8 race = GET_GAME_STATE (ARILOU_SPACE_SIDE) > 1 || !g_uqm.n_enc
                ? ARILOU_SHIP : g_uqm.enc[0].type;
        strncpy (l1, fleet_name[race], 10);
        hr_message ("ENCOUNTER:", l1, "IN PEACE");
    }
    else
    {
        ph_u16 cur = g_uqm.cur_star;
        if (cur == CUR_NONE)
            cur = hy_find_star ((ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x),
                    (ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y), 1, 1);
        l1[0] = l2[0] = 0;
        if (cur != CUR_NONE && cur < CUR_QUASI)
        {
            const star64 *sd = &star_table[cur - 1];
            s = star_names + star_name_off[sd->postfix];
            if (sd->prefix)
            {
                strncpy (l1, star_names + star_name_off[STAR_NAME_PREFIX
                        + sd->prefix - 1], 10);
                strncpy (l2, s, 10);
            }
            else
                strncpy (l1, s, 10);
        }
        hr_message ("SYSTEM:", l1, l2);
    }
}
#ifdef __CC65__
#pragma code-name (pop)
#endif

#endif

/* the program's files: until each loads (the border red while one
 * fails, e.g. a disk change) */
static void
load (const char *name)
{
    while (disk_load (name, 0) != 0)
        *(volatile unsigned char *) 0xD020 = 2;
    *(volatile unsigned char *) 0xD020 = 0;
}

#ifdef HY_MUSIC
/* the music (battle.c: UQM's hyperspace tune, or QuasiSpace's): a file
 * with its player in the rare events' slot (game/hymusovl_c64.s: the
 * jumps start +0, tick +3, stop +6), loaded as HYPER starts, after an
 * event's file took the slot and at a portal; mus_in (irq_c64.s
 * HY_MUSIC ticks it): 1 hyperspace's there, 2 QuasiSpace's, 0 none.
 * Stopped before each load (hr_off: the loads stop the IRQ, a note
 * would hang) */
extern ph_u8 gev_slot[];
ph_u8 mus_in;
#define MUS_CALL(o) ((void (*) (void)) (gev_slot + (o))) ()

static void
hy_off (void)
{
    if (mus_in)
    {
        mus_in = 0;                 /* (the IRQ's tick first) */
        MUS_CALL (6);
    }
    hr_off ();
}
#define hr_off() hy_off ()

/* the side's tune into the slot, unless there (the screen taken: the
 * caller's hr_init after) */
static void
mus_load (void)
{
    ph_u8 q = (ph_u8) (GET_GAME_STATE (ARILOU_SPACE_SIDE) > 1 ? 2 : 1);

    if (mus_in == q)
        return;
    hr_off ();
    load (q == 2 ? nm_qumus : nm_hymus);
    gev_unpack ();
    gev_in = 0;                     /* (the events' file gone) */
    MUS_CALL (0);
    mus_in = q;
}
#else
#define mus_load()
#endif

#ifdef GEV_LOAD
/* the rare game events' file (gameev64.c), when one falls due: into
 * its slot after the code under the KERNAL, where it stays until the
 * music's takes it back (main); the loader's save takes the screen
 * (hr_init after: main) */
void
gev_load (void)
{
    hr_off ();
    load (nm_gev);
    gev_unpack ();
    gev_in = 2;
}
#endif

#ifndef HY_RCHK
#ifdef __CC65__
#pragma code-name (push, "HICODE")
#endif
/* comm.c RaceCommunication: the first encounter's ships to COMM, the
 * conversation, maybe the battle */
static void
encounter (void)
{
    static ph_u8 i;

    g_res.u.camp.n = 0;
    g_res.u.camp.infinite = 0;
    for (i = 0; i < (ph_u8) (g_uqm.enc[0].index & 0x0F); ++i)
        camp_add (g_uqm.enc[0].type, g_uqm.enc[0].crew[i]);
    hr_off ();
    camp_call (PRG_ID_HYPER, COMM_SHIPS);
}
#ifdef __CC65__
#pragma code-name (pop)
#endif
#endif

int
main (void)
{
#ifndef HY_RCHK
    unsigned char last, joy, inp, ev, hold = 0, fire_was = 1;

#endif
    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    memset (&_LOWBSS_RUN__, 0, (unsigned) &_LOWBSS_SIZE__);  /* hyper64.c's */
    in_init ();
    hr_off ();
    disk_device = g_res.device;
    hr_setup ();                    /* (the sprites: the switch put them
                                     * at $E000, hyper.cfg SPR) */
    load (nm_hi);

#ifdef HY_RCHK
    memset (g_hy_prof, 0, sizeof g_hy_prof);
#ifdef HY_PROF
    memset (g_hy_parts, 0, sizeof g_hy_parts);
    hy_prof_on = 0;
#endif
    cyc_start ();
    rchk_mark = step_start = cyc ();
#ifdef HY_ONESEG
    if (setjmp (seg_done) == 0)
#endif
    hy_selftest (rchk_marked, rchk_stepped, rchk_entered);
    g_hy_out[1] = 0x59;             /* 'Y' */
    g_hy_out[0] = 0x48;             /* 'H' */
    for (;;)
    {
#ifdef HY_LOOP
        /* again and again: for tools/viceprof.py */
#ifdef HY_ONESEG
        if (setjmp (seg_done) == 0)
#endif
        hy_selftest (rchk_marked, rchk_stepped, rchk_entered);
#endif
    }
#else

    if (!g_res.game_ok)
    {
        /* a new game: in Sol's system (IN_INTERPLANETARY), as UQM's
         * (the starbase not yet available: the commander's first
         * conversation, COMM) */
        uqm_new_game ();
        g_uqm.cur_star = hy_find_star (SOL_X, SOL_Y, 1, 1);
        g_uqm.hyper_entry = HYPER_APPEAR;
        g_res.game_ok = 1;
        uqm_set_star (g_uqm.cur_star);
        g_res.next = PRG_ID_SOLARSYS;
        g_res.prev = PRG_ID_HYPER;
        res_switch ();
    }
    if (camp_back ())
    {
        /* comm.c: the encounter after the battle (or none), its ships
         * left; the flagship appears */
        static ph_u8 i, n;
        if (GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1)
        {                           /* (not the Arilou's world: no ships) */
            for (i = n = 0; i < g_res.u.camp.n; ++i)
                if (g_res.u.camp.crew[i])
                    g_uqm.enc[0].crew[n++] = g_res.u.camp.crew[i];
            hy_encounter_done (n, (ph_u8) (g_res.u.camp.over != RB_NONE));
        }
        g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
        g_uqm.hyper_entry = HYPER_APPEAR;
    }
    else if ((g_uqm.activity & START_ENCOUNTER) && g_uqm.n_enc)
        encounter ();               /* (the zap to the Ur-Quan: ORBIT's) */
    if (GET_GAME_STATE (CHMMR_BOMB_STATE) == 2)
    {
        /* starcon.c: the Chmmr's bomb to the starbase (VisitStarBase,
         * or InstallBombAtEarth), then Sol's system: COMM, then ORBIT
         * (the starbase's) takes it out into the system */
        g_uqm.cur_star = hy_find_star (SOL_X, SOL_Y, 1, 1);
        uqm_set_star (g_uqm.cur_star);
        g_uqm.ip_planet = 3;
        g_uqm.in_orbit = 2;
        g_uqm.activity = IN_INTERPLANETARY;
        g_res.u.camp.n = 0;
        hr_off ();
        camp_call (PRG_ID_ORBIT, COMM_STARBASE);
    }
    hy_enter ();
    mus_load ();
    hr_init ();
    hr_frame (0);
    last = frame_count;

    for (;;)
    {
        /* 25 frames a second: every other raster interrupt */
        while ((unsigned char) (frame_count - last) < 2)
            ;
        last = (unsigned char) (last + 2);
        if ((unsigned char) (frame_count - last) > 4)
            last = frame_count;     /* behind: do not catch up */
        hr_commit ();

        joy = in_joy (2) | in_keys ();
        inp = kb_scan ();
        if (inp == K_RETURN)
            joy |= IN_FIRE;
        if (inp == K_M || g_uqm.crew_enlisted == 0xFFFF)
        {
            /* the ship's menu (COMM; back as it was: HYPER_RESUME), or
             * the game's end (the Kohr-Ah's last cleansing) */
            hy_save ();
            hr_off ();
            camp_call (PRG_ID_HYPER, COMM_MENU);
        }

        if (hold)
        {
            /* a stub's message: until it times out or fire */
            --hold;
            if ((joy & IN_FIRE) && !fire_was)
                hold = 0;
            fire_was = (unsigned char) (joy & IN_FIRE);
            if (!hold)
            {
                hy_return ();
                hr_init ();
                hr_frame (0);
            }
            continue;
        }

        inp = 0;
        if (joy & IN_LEFT)
            inp |= B64_LEFT;
        if (joy & IN_RIGHT)
            inp |= B64_RIGHT;
        if (joy & IN_UP)
            inp |= B64_THRUST;
        if (joy & IN_FIRE)
            inp |= B64_WEAPON;
        fire_was = (unsigned char) (joy & IN_FIRE);

        ev = hy_step (inp);
#ifdef GEV_LOAD
        if (gev_in == 2)
        {
            gev_in = 1;             /* (the screen anew: gev_load) */
            mus_load ();            /* (HY_MUSIC: the slot the music's) */
            hr_init ();
        }
#endif
        if (ev & HE_MENU)
        {
            hy_save ();
            hr_off ();
            g_res.next = PRG_ID_STARMAP;
            g_res.prev = PRG_ID_HYPER;
            res_switch ();
        }
        hr_frame (ev);
        if ((ev & HE_LEFT) && g_hy.left_to == HT_INTERPLANETARY)
        {
            /* into the system: SOLARSYS (it has no star table: the
             * star's record goes with the game state) */
            if (g_uqm.cur_star == CUR_NONE)
                g_uqm.cur_star = hy_find_star (
                        (ph_i16) LOGX_TO_UNIVERSE (g_uqm.log_x),
                        (ph_i16) LOGY_TO_UNIVERSE (g_uqm.log_y), 1, 1);
            uqm_set_star (g_uqm.cur_star);
            hr_off ();
            g_res.next = PRG_ID_SOLARSYS;
            g_res.prev = PRG_ID_HYPER;
            res_switch ();
        }
        if (ev & HE_LEFT)
        {
            if (g_hy.left_to == HT_ENCOUNTER
                    && GET_GAME_STATE (ARILOU_SPACE_SIDE) >= 2)
            {
                /* QuasiSpace: the Arilou's world, no ships */
                g_res.u.camp.n = 0;
                hr_off ();
                camp_call (PRG_ID_HYPER, ARILOU_CONVERSATION);
            }
            if (g_hy.left_to == HT_ENCOUNTER && g_uqm.n_enc)
                encounter ();
            if (g_hy.left_to == HT_ARILOU)
            {
                /* through a portal: at once, as UQM's battle loop (the
                 * other side's tune) */
                hy_return ();
                mus_load ();
                hr_init ();
                hr_frame (0);
            }
            else
            {
                stub_message ();
                hold = STUB_FRAMES;
            }
        }
    }
#endif
    return 0;
}
