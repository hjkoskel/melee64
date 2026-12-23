/*
 *  game64.h - MELEE64 game flow (menu -> fleets -> battle -> result),
 *  shared by the C64 build (main_c64.c) and the host build (main_host.c).
 *
 *  The platform provides:
 *    plat_sync(n)  wait until n frames have passed since the last sync
 *                  (C64: raster-IRQ frame counter, PAL 50 Hz;
 *                   host: renders the fake VIC frame)
 *    plat_flip_request / plat_flip_wait   battle frame flips (below)
 *
 *  Strict C89.
 */

#ifndef GAME64_H
#define GAME64_H

#include "menu64.h"

/* returns the number of frames that actually elapsed (>= frames) */
unsigned char plat_sync (unsigned char frames);

/* battle display: plat_flip_request() after drawing a frame into the
 * hidden buffer; it is shown (r64_battle_flip) at a vertical blank at
 * least GAME_FRAMES_PER_STEP frames after the previous one.
 * plat_flip_wait() waits until that happened (the hidden buffer is free
 * to draw again) and returns the frames between the last two flips.
 * C64: the flip is done by the raster IRQ, so the next sim step runs in
 * the meantime; host: at once. */
void plat_flip_request (void);
unsigned char plat_flip_wait (void);

/* Benchmark battle: fixed CPU-vs-CPU fleets and seed.  races 0: ships of
 * the first eight races, GAME_BENCH_STEPS steps (melee64_perf.prg,
 * game_main_host bench); races 1 or 2: the other 17 races,
 * GAME_RBENCH_STEPS steps (melee64_rbench<n>.prg, MELEE64_RBENCH=<n>,
 * game_main_host bench race<n>).  All load from disk. */
#define GAME_RBENCH_STEPS 3000
#ifndef GAME_BENCH_STEPS
#ifdef MELEE64_RBENCH
#define GAME_BENCH_STEPS GAME_RBENCH_STEPS
#else
#define GAME_BENCH_STEPS 500
#endif
#endif
void game_bench_setup (b64_menu *m, unsigned char races);
/* the checksum every 16 steps of a battle (host, melee64_rbench<n>.prg) */
#define GAME_TRACE_N 104   /* (1,664 steps: the race benchmarks' 1,600
                            * and 1,488; C64: in HIBSS) */
extern unsigned short g_bench_trace[GAME_TRACE_N];
extern unsigned short g_trace_base;
extern unsigned char g_trace_shift;

/* Host tests: stop a battle after this many sim steps (0 = no limit). */
extern unsigned short g_game_step_limit;

/* Run the setup menu until a battle should start.  Returns 0 (there is
 * no attract demo any more: CPU vs CPU is chosen as a mode). */
int game_menu (b64_menu *m);

/* Run one battle for the menu's fleets/mode.  Returns the winner side
 * (0/1), 2 for a draw, 3 if aborted. */
int game_battle (b64_menu *m, int demo);

/* Simulation steps per second: one step every 2 PAL frames = 25 Hz. */
#define GAME_FRAMES_PER_STEP 2

#endif /* GAME64_H */
