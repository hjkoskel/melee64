/*
 *  game64.c - MELEE64 game flow (see game64.h).
 *
 *  Controls (melee64port.md section 4):
 *    HUMAN vs HUMAN   player 1 = joystick port 1, player 2 = port 2
 *    HUMAN vs CPU     the human may use either port
 *    menus            either port
 *    battle           left/right turn, up thrust, fire = weapon,
 *                     down = special (UQM's second button)
 *
 *  Strict C89.
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "game64.h"

#include <string.h>
#include "display.h"
#include "render64.h"
#include "ai64.h"
#include "sound64.h"
#include "input64.h"
#include "race64.h"
/* the campaign's BATTLE (battlec.prg, UQM64), not SuperMelee's */
#if defined(PRG_BATTLE) && defined(UQM_CAMP)
#define B64_CAMP
#include "camp64.h"
#endif


unsigned short g_game_step_limit = 0;

/* (C64: only the benchmark builds) */
#if !defined(__CC65__) || defined(MELEE64_PERF)
void game_bench_setup (b64_menu *m, unsigned char races)
{
    /* the other 17 races: two fleet sets (races 1, 2) between them
     * meet every one */
    static const ph_u8 r[4][MENU_MAX_FLEET] =
    {
        {  8, 10, 12, 14, 16, 18, 20 }, {  9, 11, 13, 15, 17, 19, 21 },
        { 22, 24,  9, 13, 17, 21, 11 }, { 23,  8, 12, 16, 20, 10, 14 }
    };
    /* the heavy match-ups first (Ur-Quan fighters vs Earthling point
     * defense), ship indices as in ships64.c */
#ifdef MELEE64_BENCH_LIGHT
    /* lighter: no fighters, no point defense */
    static const ph_u8 f0[MENU_MAX_FLEET] = { 1, 3, 4, 5, 2, 6, 1 };
    static const ph_u8 f1[MENU_MAX_FLEET] = { 3, 1, 5, 4, 6, 2, 3 };
#else
    static const ph_u8 f0[MENU_MAX_FLEET] = { 7, 0, 6, 3, 5, 1, 2 };
    static const ph_u8 f1[MENU_MAX_FLEET] = { 0, 7, 1, 2, 6, 5, 3 };
#endif
    ph_u8 i;
    m->mode = MODE_CVC;
    for (i = 0; i < MENU_MAX_FLEET; ++i)
    {
        m->fleet[0][i] = races ? r[races * 2 - 2][i] : f0[i];
        m->fleet[1][i] = races ? r[races * 2 - 1][i] : f1[i];
    }
#ifdef GAME_BENCH_TYPE
    /* profiling one race (tools/raceprof.sh): mirror fleets of it */
    for (i = 0; i < MENU_MAX_FLEET; ++i)
        m->fleet[0][i] = m->fleet[1][i] = GAME_BENCH_TYPE;
#ifdef GAME_BENCH_TYPE2                 /* ... or against another race */
    for (i = 0; i < MENU_MAX_FLEET; ++i)
        m->fleet[1][i] = GAME_BENCH_TYPE2;
#endif
#endif
    m->count[0] = m->count[1] = MENU_MAX_FLEET;
    m->seed = 1234;
    /* AI_AWESOME: the checksums assume it (-DGAME_BENCH_LEVEL=0/1 to
     * check the other ratings' 6502 code against the host) */
#ifndef GAME_BENCH_LEVEL
#define GAME_BENCH_LEVEL 2
#endif
    m->level = GAME_BENCH_LEVEL;
}
#endif

#if defined(MELEE64_PERF) && defined(__CC65__)
/* CIA #2 timer A divides the clock by 256, timer B counts its underflows:
 * timer B is a free-running 256-cycle clock. */
extern unsigned long g_perf_t[10];         /* perf_c64.s */
/* for perf_c64.s: the sim frame of each phase's worst step */
const unsigned short *const g_perf_framep = &g_battle.frame;
extern unsigned short g_perf_last;
static unsigned long g_perf_frames;
static unsigned short g_perf_steps;

static unsigned short perf_now (void)
{
    /* the two bytes can't be read at once: re-read if the high byte
     * moved in between (else one carry adds 65280 to a phase) */
    unsigned char hi, lo;
    do
    {
        hi = *(volatile unsigned char *) 0xDC07;
        lo = *(volatile unsigned char *) 0xDC06;
    } while (hi != *(volatile unsigned char *) 0xDC07);
    return (unsigned short) ~(lo | ((unsigned short) hi << 8));
}

/* the clock: CIA #1 timer B counting timer A's underflows (256 cycles);
 * CIA #1 because the digitized sounds play by CIA #2 timer A
 * (digi_c64.s).  Set again after each disk load (render64.c), as the
 * KERNAL's serial bus code uses CIA #1 timer B. */
void perf_clock (void)
{
    *(volatile unsigned char *) 0xDC0E = 0;      /* stop timers */
    *(volatile unsigned char *) 0xDC0F = 0;
    *(volatile unsigned char *) 0xDC04 = 0xFF;   /* A: 256 cycles */
    *(volatile unsigned char *) 0xDC05 = 0x00;
    *(volatile unsigned char *) 0xDC06 = 0xFF;
    *(volatile unsigned char *) 0xDC07 = 0xFF;
    *(volatile unsigned char *) 0xDC0F = 0x51;   /* B: count A underflows, load, start */
    *(volatile unsigned char *) 0xDC0E = 0x11;   /* A: continuous, load, start */
    g_perf_last = perf_now ();
}

static void perf_start (void)
{
    perf_clock ();
    memset (g_perf_t, 0, sizeof g_perf_t);
    g_perf_frames = 0;
    g_perf_steps = 0;
}


/* wall-clock frames per step, from the raster-IRQ frame counter (the
 * first step counts as 2: it includes the battle set-up) */
extern volatile unsigned char frame_count;  /* irq_c64.s */
static unsigned char g_perf_fc;

/* steps that loaded a ship from disk are left out (the IRQ frame
 * counter stops during a load, and the difference below is mod 256) */
#define PERF_LOAD_FRAMES 12
#ifdef MELEE64_RBENCH
/* race benchmark: frames and steps per ship type in play (both sides
 * count), read by tools/vicebench.sh */
#pragma bss-name (push, "LOWBSS")   /* (the program area is full) */
unsigned short g_race_fr[B64_NUM_SHIPS], g_race_st[B64_NUM_SHIPS];
#pragma bss-name (pop)
#endif

static void perf_frames (unsigned char took)
{
    unsigned char now = frame_count;
    unsigned char d = g_perf_steps ? (unsigned char) (now - g_perf_fc)
            : GAME_FRAMES_PER_STEP;
    (void) took;
    g_perf_fc = now;
    if (d > PERF_LOAD_FRAMES)
        return;
#ifdef MELEE64_RBENCH
    {
        ph_u8 s;
        for (s = 0; s < 2; ++s)
        {
            const b64_ship *sh = B64_SHIP (&g_battle, s);
            if (sh->active)
            {
                g_race_fr[sh->type] += d;
                ++g_race_st[sh->type];
            }
        }
    }
#endif
    g_perf_frames += d;
    ++g_perf_steps;
}

/* results table after PERF_STEPS steps; never returns */
/* results for tools/vicebench.sh (read over the VICE remote monitor):
 * 'B','N', frames per step x100, checksum, sim frame, 10 phases, and
 * the render check of melee64_rchk.prg (all 16-bit LE) */
unsigned short g_bench_out[15];
#endif

#if defined(MELEE64_RBENCH) || !defined(__CC65__)
/* the race benchmark: the state checksum every 16 steps, to find the
 * first step where the C64 and the host differ (tools/vicebench.sh) */
#ifdef __CC65__
#pragma bss-name (push, "HIBSS")    /* (the program area is full) */
#endif
unsigned short g_bench_trace[GAME_TRACE_N];
#ifdef __CC65__
#pragma bss-name (pop)
#endif
/* traced: step base + (i << shift), i < GAME_TRACE_N (C64: -D, host:
 * game_main_host bench race<n> trace [base shift]) */
#ifndef GAME_TRACE_BASE
#define GAME_TRACE_BASE 0
#define GAME_TRACE_SHIFT 4
#endif
/* the render hash (up to the previous frame) instead of the checksum:
 * the C64's render check build, the host with RCHK_TRACE set */
extern unsigned short g_rchk;
#ifndef __CC65__
unsigned char g_trace_rchk;
#endif
unsigned short g_trace_base = GAME_TRACE_BASE;
unsigned char g_trace_shift = GAME_TRACE_SHIFT;
static void trace (const b64_battle *b)
{
    unsigned short n = (unsigned short) (b->frame - g_trace_base);
    if (b->frame < g_trace_base || (n & ((1u << g_trace_shift) - 1)))
        return;
    n >>= g_trace_shift;
    if (n < GAME_TRACE_N)
#ifdef MELEE64_RCHK
        g_bench_trace[n] = g_rchk;          /* the render check's trace */
#elif !defined(__CC65__)
        g_bench_trace[n] = g_trace_rchk ? g_rchk : b64_checksum (b);
#else
        g_bench_trace[n] = b64_checksum (b);
#endif
}
#define TRACE(b) trace (b)
#else
#define TRACE(b)
#endif
#if defined(MELEE64_PERF) && defined(__CC65__)
#ifdef MELEE64_RCHK
extern unsigned short g_rchk;
#else
extern unsigned short g_draw_skips;
#endif

static void perf_results (void)
{
    static const char *const names[10] =
    {
        "WAIT+FLIP", "SHIP PRE", "WEAPON PRE", "GRAVITY", "MOVE+LIST",
        "COLLISIONS", "SHIP POST", "STEP TAIL", "INPUT+AI", "RENDER"
    };
    unsigned char i;
    unsigned long sum = 0;
    r64_battle_end ();
    r64_print (2, 1, "MELEE64 BENCHMARK, STEPS:", C_YELLOW);
    r64_print_num (28, 1, (ph_u16) (g_perf_steps - 1), 5, C_WHITE);
    r64_print (2, 3, "FRAMES PER STEP X100:", C_YELLOW);
    r64_print_num (28, 3, (ph_u16) (g_perf_frames * 100 / g_perf_steps), 5,
            C_WHITE);
    r64_print (2, 5, "CYCLES/256 PER STEP:", C_YELLOW);
    for (i = 0; i < 10; ++i)
    {
        r64_print (4, (ph_u8) (7 + i), names[i], C_GREY);
        r64_print_num (28, (ph_u8) (7 + i),
                (ph_u16) (g_perf_t[i] / g_perf_steps), 5, C_WHITE);
        if (i != 0)
            sum += g_perf_t[i];
    }
    g_bench_out[1] = (unsigned short) (g_perf_frames * 100 / g_perf_steps);
    g_bench_out[2] = b64_checksum (&g_battle);
    g_bench_out[3] = g_battle.frame;
    for (i = 0; i < 10; ++i)
        g_bench_out[4 + i] = (unsigned short) (g_perf_t[i] / g_perf_steps);
#ifdef MELEE64_RCHK
    g_bench_out[14] = g_rchk;
#else
    g_bench_out[14] = g_draw_skips;     /* (DRAW_SKIP below) */
#endif
    g_bench_out[0] = 0x4E42;                     /* "BN": done */
    r64_print (4, 18, "WORK (ALL BUT WAIT)", C_GREY);
    r64_print_num (28, 18, (ph_u16) (sum / g_perf_steps), 5, C_WHITE);
    r64_print (2, 20, "BUDGET: 2 FRAMES = 153 X 256", C_GREY);
    r64_print (2, 22, "SIM FRAME", C_GREY);
    r64_print_num (12, 22, g_battle.frame, 5, C_WHITE);
    r64_print (20, 22, "CHECKSUM", C_GREY);
    {
        static const char hex[] = "0123456789ABCDEF";
        char buf[5];
        ph_u16 h = b64_checksum (&g_battle);
        buf[0] = hex[h >> 12];
        buf[1] = hex[(h >> 8) & 15];
        buf[2] = hex[(h >> 4) & 15];
        buf[3] = hex[h & 15];
        buf[4] = 0;
        r64_print (30, 22, buf, C_WHITE);
    }
    for (;;)
        ;
}
#endif

static unsigned char g_prev_joy;

/* the benchmark builds go straight to their battle and stop at the
 * results: no menu (it would not fit next to the measuring code); the
 * BATTLE mode program has no menu either (the MELEE program has it,
 * game/res64.h) */
#if !(defined(MELEE64_PERF) && defined(__CC65__)) && !defined(PRG_BATTLE)
#define GAME_MENU
#endif
#ifdef GAME_MENU
/* edge-triggered menu input from either port */
static unsigned char menu_edges (void)
{
    unsigned char j = (unsigned char) (in_joy (1) | in_joy (2) | in_keys ());
    unsigned char e = (unsigned char) (j & ~g_prev_joy);
    g_prev_joy = j;
    return e;
}

/* the menu screen on show (0xFF: none): a redraw on the same screen
 * writes over it without clearing (a clear blinks the whole screen), so
 * every text that changes is drawn at a fixed width, and the cursor's
 * old place is blanked */
static ph_u8 g_menu_shown;
/* the fleet screen as drawn: cursor, points, ships (a plain cursor move
 * redraws only the two rows) */
static ph_u8 g_menu_cur, g_menu_val, g_menu_cnt;
/* RAND presses when drawn (RAND may give other ships at the same count
 * and points) */
static ph_u8 g_menu_rands;

/* fleet screen row i (ship i, DONE or RAND) at the budget used so far */
static void fleet_row (const b64_menu *m, ph_u8 i, ph_u8 value)
{
    ph_u8 x = 2, y = (ph_u8) (6 + i), col;
    if (i >= MENU_COL_ROWS)
    {
        x = 22;
        y = (ph_u8) (y - MENU_COL_ROWS);
    }
    if (i >= MENU_DONE_ROW)
    {
        const char *s = "DONE";
        col = m->count[m->side] ? C_LGREY : C_DGREY;
        if (i == MENU_RAND_ROW)         /* beside DONE */
        {
            x = 30;
            --y;
            s = "RAND";
            col = C_LGREY;
        }
        r64_print (x, y, s, i == m->cursor ? C_CYAN : col);
    }
    else
    {
        const b64_ship_desc *d = b64_ship_get (i);
        col = i == m->cursor ? C_CYAN
                : (value + d->cost > MENU_BUDGET ? C_DGREY : C_LGREY);
        r64_print (x, y, d->name, col);
        r64_print_num ((ph_u8) (x + 11), y, d->cost, 2, col);
    }
    r64_print ((ph_u8) (x - 1), y, i == m->cursor ? ">" : " ", C_CYAN);
}

static void draw_menu (const b64_menu *m)
{
    ph_u8 i, key = (ph_u8) (m->screen << 1 | m->side);
    ph_u8 fresh = (ph_u8) (key != g_menu_shown);
    if (fresh)
    {
        g_menu_shown = key;
        r64_clear ();
        r64_print_centered (1, "M E L E E   6 4", C_YELLOW);
        r64_print_centered (2, "A C64 PORT OF UQM SUPER MELEE", C_GREY);
    }

    if (m->screen == MENU_MODE)
    {
        r64_print_centered (6, "SELECT MODE", C_WHITE);
        for (i = 0; i < 3; ++i)
        {
            r64_print (10, (ph_u8) (9 + i * 2), b64_menu_mode_name (i),
                    i == m->cursor ? C_CYAN : C_LGREY);
            r64_print (8, (ph_u8) (9 + i * 2), i == m->cursor ? ">" : " ",
                    C_CYAN);
        }
        r64_print_centered (15, m->music ? "MUSIC: ON " : "MUSIC: OFF",
                m->music ? C_LGREY : C_DGREY);
        r64_print_centered (17, "UP/DOWN, FIRE: MODE  LEFT/RIGHT: MUSIC", C_GREY);
        r64_print_centered (19, "P1 = PORT 1   P2 = PORT 2", C_GREY);
#ifdef UQM_MELEE
        r64_print_centered (21, "RUN/STOP: BACK TO THE TITLE", C_GREY);
#endif
        r64_print_centered (22, "PAL C64 ONLY", C_DGREY);
        /* licences (melee64port.md section 1): UQM content is CC BY-NC-SA
         * 2.5, its code GPL */
        r64_print_centered (23, "GRAPHICS+MUSIC (C) UQM, CC BY-NC-SA 2.5",
                C_DGREY);
        r64_print_centered (24, "CODE GPL", C_DGREY);
    }
    else if (m->screen == MENU_FLEET)
    {
        ph_u8 side = m->side;
        ph_u8 value = b64_menu_fleet_value (m, side);
        ph_u8 old = g_menu_val, cur = g_menu_cur;
        if (!fresh && value == old && m->count[side] == g_menu_cnt
                && m->rands == g_menu_rands)
        {
            fleet_row (m, cur, value);          /* only the cursor moved */
            fleet_row (m, m->cursor, value);
            g_menu_cur = m->cursor;
            return;
        }
        g_menu_cur = m->cursor;
        g_menu_val = value;
        g_menu_cnt = m->count[side];
        g_menu_rands = m->rands;
        /* two columns: ships 0..12, then 13..24, DONE and RAND; after an add or
         * remove only the rows whose colour (affordable or not) changes */
        {
            /* a cost c changes colour if lo < c <= hi */
            ph_u8 lo = old, hi = value;
            if (lo < hi)
            {
                lo = value;
                hi = old;
            }
            lo = (ph_u8) (MENU_BUDGET - lo);
            hi = (ph_u8) (MENU_BUDGET - hi);
            for (i = 0; i <= MENU_RAND_ROW; ++i)
            {
                ph_u8 c;
                if (fresh || i == cur || i == m->cursor || i >= MENU_DONE_ROW
                        || ((c = b64_ship_get (i)->cost) > lo && c <= hi))
                    fleet_row (m, i, value);
            }
        }
        r64_print (2, 4, side ? "PLAYER 2 FLEET" : "PLAYER 1 FLEET", C_YELLOW);
        r64_print (24, 4, "POINTS", C_GREY);
        r64_print_num (31, 4, value, 3, C_WHITE);
        r64_print (34, 4, "/", C_GREY);
        r64_print_num (35, 4, MENU_BUDGET, 3, C_GREY);

        /* the fleet so far: 3 names per row (empty places blanked) */
        r64_print (2, 20, "FLEET:", C_GREY);
        for (i = 0; i < MENU_MAX_FLEET; ++i)
            r64_print ((ph_u8) (9 + (i % 3) * 10), (ph_u8) (20 + i / 3),
                    i < m->count[side]
                    ? r64_short_name (m->fleet[side][i]) : (const char *) "        ",
                    C_WHITE);
        r64_print_centered (24, "FIRE: ADD  LEFT: REMOVE  RIGHT: COLUMN",
                C_GREY);
    }
    else
    {
        ph_u8 s;
        for (s = 0; s < 2; ++s)
        {
            ph_u8 col = (ph_u8) (s ? 21 : 2);
            r64_print (col, 5, s ? "PLAYER 2" : "PLAYER 1", C_YELLOW);
            r64_print (col, 6, b64_menu_is_cpu (m, s) ? "(CPU)" : "(HUMAN)",
                    C_GREY);
            for (i = 0; i < m->count[s]; ++i)
                r64_print (col, (ph_u8) (8 + i),
                        b64_ship_get (m->fleet[s][i])->name, C_WHITE);
        }
        if (m->mode != MODE_HVH)
        {
            static const char *const lv[MENU_LEVELS] =
                { "CPU: STANDARD", "CPU: GOOD    ", "CPU: AWESOME " };
            /* below the fleets (rows 8..14) */
            r64_print (13, 16, lv[m->level], C_CYAN);
            r64_print_centered (17, "UP/DOWN: CPU LEVEL", C_GREY);
        }
        r64_print_centered (19, "READY - PRESS FIRE", C_GREEN);
        r64_print_centered (21, "IN BATTLE: FIRE = WEAPON", C_GREY);
        r64_print_centered (22, "DOWN = SPECIAL  UP = THRUST", C_GREY);
        r64_print_centered (23, "RUN/STOP = BACK TO MENU", C_GREY);
    }
}

#ifdef UQM_MELEE
/* a test's keys (tools/vicemelee.py): IN_* bits, or MELEE_STOP (the
 * RUN/STOP key), one a frame, until a 0 */
#define MELEE_STOP 0x80
ph_u8 melee_script[12];
static ph_u8 ms_i;
#endif

int game_menu (b64_menu *m)
{
    ph_u8 dirty = 1;

    r64_text_mode ();
    g_menu_shown = 0xFF;
    g_prev_joy = 0xFF;                 /* ignore a held button */
    for (;;)
    {
        unsigned char e;
        /* redraw after every input, over the screen (draw_menu) */
        if (dirty)
        {
            draw_menu (m);
            dirty = 0;
        }
        plat_sync (1);
        e = menu_edges ();
#ifdef UQM_MELEE
        if (melee_script[ms_i])
            e = (unsigned char) melee_script[ms_i++];
#endif
        if (e == 0)
            continue;                   /* (no attract demo: user's choice) */
        dirty = 1;
        if (m->screen == MENU_START && (e & IN_FIRE))
            return 0;
#ifdef UQM_MELEE
        /* (UQM64's SuperMelee, from its title: back there) */
        if (m->screen == MENU_MODE && (in_stop () || e == MELEE_STOP))
            return 1;
#endif
        if (e & IN_UP)
            b64_menu_event_do (m, MENU_UP);
        else if (e & IN_DOWN)
            b64_menu_event_do (m, MENU_DOWN);
        else if (e & IN_LEFT)
            b64_menu_event_do (m, MENU_LEFT);
        else if (e & IN_RIGHT)
            b64_menu_event_do (m, MENU_RIGHT);
        else if (e & IN_FIRE)
            b64_menu_event_do (m, MENU_FIRE);
    }
}

#endif /* menu */

/* the MELEE mode program has no battle (the BATTLE program has it) */
#ifndef PRG_MELEE
static ph_u8 joy_to_battle (unsigned char j)
{
    ph_u8 in = 0;
    if (j & IN_LEFT)  in |= B64_LEFT;
    if (j & IN_RIGHT) in |= B64_RIGHT;
    if (j & IN_UP)    in |= B64_THRUST;
    if (j & IN_FIRE)  in |= B64_WEAPON;
    if (j & IN_DOWN)  in |= B64_SPECIAL;
    return in;
}
/* render check: a hash of everything the battle renderer leaves for the
 * VIC (both screens with the sprite pointers in use, the charset,
 * colour RAM, the sprite registers it will write) after each draw of the benchmark battle.  The host bench
 * prints it and melee64_rchk.prg (tools/vicebench.sh) must give the same:
 * the 6502 render kernels draw exactly what the C reference draws. */
#if !defined(__CC65__) || defined(MELEE64_RCHK)
unsigned short g_rchk;
extern ph_u8 g_spr_x[8], g_spr_y[8], g_spr_col[8], g_spr_en, g_spr_msb;
#define RCHK_ADD(h, v) (h) = (unsigned short) ((((h) << 1) | ((h) >> 15)) + (v))
static void rchk_add (void)
{
    unsigned short a, h = g_rchk;
    unsigned char k;
    for (a = 0xC000; a < 0xD000; ++a)       /* both screens, charset */
        if ((a & 0x3FF) < 1000 || ((a & 0x3FF) >= 0x3F8 && (a & 0x3FF) < 0x3FF)
                || a >= 0xC800)             /* (not the unused 1000..1015) */
            RCHK_ADD (h, disp_peek (a));
    for (a = 0xD800; a < 0xD800 + 1000; ++a)
        RCHK_ADD (h, disp_peek (a) & 15);
    for (k = 0; k < 8; ++k)
    {
        RCHK_ADD (h, g_spr_x[k]);
        RCHK_ADD (h, g_spr_y[k]);
        RCHK_ADD (h, g_spr_col[k]);
    }
    RCHK_ADD (h, g_spr_en);
    RCHK_ADD (h, g_spr_msb);
    g_rchk = h;
}
/* over the benchmark's steps: the host runs both kinds of benchmark, the
 * race ones for GAME_RBENCH_STEPS (main_host.c sets it) */
#ifdef __CC65__
#define RCHK_UNTIL GAME_BENCH_STEPS
#else
unsigned short g_rchk_until = GAME_BENCH_STEPS;
#define RCHK_UNTIL g_rchk_until
#endif
/* (not the frame that decides the battle: the C64 benchmark shows its
 * results instead of drawing it) */
#define RCHK(b) if ((b)->frame < RCHK_UNTIL && (b)->winner == 0xFF) \
    rchk_add ()
#else
#define RCHK(b)
#endif

/* C64: a step that ends behind its schedule (GAME_FRAMES_PER_STEP frames
 * a step from the battle's start) leaves its drawing out, so the game
 * keeps its speed when the work is heavy; never two in a row (the screen
 * shows at least every other step; the status panel's sides, which go
 * by the step's frame, both come within 4 steps).  Far behind (a ship
 * loaded, the computer busy elsewhere): the schedule starts over.  Not
 * in the render check (its hashes are the host's, every step drawn) */
#if defined(__CC65__) && !defined(MELEE64_RCHK)
#define DRAW_SKIP
#define DRAW_SKIP_LAG 12            /* (irq_c64.s MAX_LAG) */
extern volatile unsigned char frame_count;  /* irq_c64.s */
static unsigned char g_step_due, g_skipped;
unsigned short g_draw_skips;        /* (the benchmarks: how many) */

/* 1: leave this step's drawing out */
static ph_u8 draw_skip (void)
{
    signed char late = (signed char) (frame_count - g_step_due);

    if (late > DRAW_SKIP_LAG || late < -DRAW_SKIP_LAG)
    {
        g_step_due = frame_count;
        late = 0;
    }
    g_step_due += GAME_FRAMES_PER_STEP;
    if (late > 0 && !g_skipped)
    {
        g_skipped = 1;
        ++g_draw_skips;
        return 1;
    }
    g_skipped = 0;
    return 0;
}
#endif

/* after a ship was loaded, with a human playing: "READY - PRESS FIRE"
 * on the loading screen, so the battle does not start or go on while
 * nobody watches (the disk is slow).  C64 only: the host's scripted
 * battles go straight on, and the render check (CPU vs CPU, no room).
 * 1: RUN/STOP was pressed instead (to the menu) */
static ph_u8 ready_wait (const b64_menu *m, int demo)
{
#if defined(__CC65__) && !defined(MELEE64_RCHK)
    if (!race_loaded || demo || m->mode == MODE_CVC)
        return 0;
    r64_print_centered (R64_LOAD_TEXT_ROW, "READY - PRESS FIRE", C_GREEN);
    while ((in_joy (1) | in_joy (2)) & IN_FIRE)     /* a fresh press */
        ;
    while (!((in_joy (1) | in_joy (2)) & IN_FIRE))
        if (in_stop ())
            return 1;
    while ((in_joy (1) | in_joy (2)) & IN_FIRE)
        ;
#else
    (void) m;
    (void) demo;
#endif
    return 0;
}

int game_battle (b64_menu *m, int demo)
{
    b64_battle *b = &g_battle;
    ph_u8 input[2], ai_in[2];
    /* b64_menu_is_cpu (the BATTLE program links no menu64.c) */
    int cpu0 = m->mode == MODE_CVC, cpu1 = m->mode != MODE_HVH;
    unsigned short steps = 0;
    int result;
    ph_u8 stop;

#ifdef B64_CAMP
    if (g_camp)                         /* a campaign battle (camp64.c) */
        camp_setup (b, m->seed);
    else
#endif
    b64_init (b, (ph_u16) (m->seed ^ 0x5A5A), m->fleet[0], m->count[0],
            m->fleet[1], m->count[1]);
    m->seed = (ph_u16) (m->seed * 75u + 74u);
    stop = ready_wait (m, demo);        /* the first ships were loaded */
    r64_battle_begin (b);
#ifdef DRAW_SKIP
    g_step_due = (unsigned char) (frame_count + GAME_FRAMES_PER_STEP);
    g_skipped = 0;
    g_draw_skips = 0;
#endif
    snd_init ();
    g_snd_music = m->music;
    snd_music ();
#if defined(MELEE64_PERF) && defined(__CC65__)
    perf_start ();
#endif
    g_prev_joy = 0xFF;
    ai_in[0] = ai_in[1] = 0;

    for (;;)
    {
        unsigned char j1, j2, took, skip = 0;

        j1 = in_joy (1);
        j2 = in_joy (2);
        if (m->mode == MODE_HVH)
        {
            input[0] = joy_to_battle (j1);
            input[1] = joy_to_battle (j2);
        }
        else
            input[0] = input[1] = joy_to_battle ((unsigned char) (j1 | j2));
        /* computer sides think on alternate steps (side 0 on even, side 1
         * on odd sim frames) and hold their last decision in between:
         * halves the AI cost on the 1 MHz 6502; the ships still react
         * within 2 frames, and turning/thrust/weapon waits are >= 1.
         * STANDARD thinks every 4th frame only (side 0 on frames 0 mod 4,
         * side 1 on 3 mod 4): slow reactions are what makes it easier */
        {
            ph_u8 slot = (ph_u8) (b->frame & (m->level ? 1 : 3));
            if (cpu0)
            {
                if (slot == 0)
                    ai_in[0] = b64_ai_input (b, 0, (b64_ai_rating) m->level);
                input[0] = ai_in[0];
            }
            if (cpu1)
            {
                if (slot == (m->level ? 1 : 3))
                    ai_in[1] = b64_ai_input (b, 1, (b64_ai_rating) m->level);
                input[1] = ai_in[1];
            }
        }

        /* demo / CPU-vs-CPU: any fire press goes back to the menu */
        if (demo || m->mode == MODE_CVC)
        {
            unsigned char e = (unsigned char) ((j1 | j2) & ~g_prev_joy);
            g_prev_joy = (unsigned char) (j1 | j2);
            if (e & IN_FIRE)
                stop = 1;
        }
        /* RUN/STOP, in any mode: back to the menu (not in the render
         * check: CPU vs CPU, no room) */
#ifdef MELEE64_RCHK
        if (stop)
#else
        if (stop || in_stop ())
#endif
        {
#ifdef B64_CAMP
            stop = 0;
            if (g_camp)
            {                           /* the campaign: run away */
                if ((g_camp_run & 1) && !((g_camp_run & 2)
                        && g_battle.ship[0].type == B64_FLAGSHIP))
                    b64_flee (0);
            }
            else
#endif
            {
                result = 3;
                break;
            }
        }

        B64_PERF (8);                   /* input + AI */
        b64_step (b, input);
        TRACE (b);
        stop |= ready_wait (m, demo);   /* a new ship was loaded? */
        snd_events (b->sfx);
        B64_PERF (7);                   /* tail of step + sound */

        /* the previous frame must be on screen before drawing the next
         * one into its (now hidden) buffer: on the C64 the step above ran
         * while it waited for the vertical blank */
#ifdef DRAW_SKIP
        skip = draw_skip ();
#endif
        took = skip ? 0 : plat_flip_wait ();
#ifdef MELEE64_PERF
        /* frames per sim step and the cost of each phase in 256-cycle
         * units (see perf_mark); the results after GAME_BENCH_STEPS */
        perf_frames (took);
        if (b->frame >= GAME_BENCH_STEPS        /* after step 500 */
                || b->winner != 0xFF)           /* (race benchmark) */
            perf_results ();
#else
        (void) took;
#endif
        B64_PERF (0);                   /* waiting for the flip */
        if (!skip)
        {
            r64_battle_draw (b);
            plat_flip_request ();
        }
        B64_PERF (9);                   /* render */
        RCHK (b);

        if (b->winner != 0xFF)
        {
            result = b->winner;
            break;
        }
        if (g_game_step_limit && ++steps >= g_game_step_limit)
        {
            result = 3;
            break;
        }
    }

    /* last frame on screen, then the result */
    plat_flip_wait ();
    snd_off ();
    r64_battle_end ();
#ifdef B64_CAMP
    if (result < 3 && !g_camp)
#else
    if (result < 3)
#endif
    {
        r64_print_centered (11, result == 2 ? "BOTH FLEETS DESTROYED"
                : result == 0 ? "PLAYER 1 WINS" : "PLAYER 2 WINS",
                C_YELLOW);
        plat_sync (150);
    }
    return result;
}
#endif /* !PRG_MELEE: battle */
