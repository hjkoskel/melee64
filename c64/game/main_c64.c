/*
 *  main_c64.c - MELEE64 entry point for a PAL Commodore 64 (cc65).
 *
 *  PAL only: the game is paced by a 50 Hz raster IRQ and its timings
 *  (UQM's 24 fps battle -> 25 sim steps per second) assume PAL.  On an
 *  NTSC machine it prints a message and stops.
 *
 *  Strict C89.
 */

#include "display.h"
#include "game/game64.h"
#include "game/render64.h"
#include "game/input64.h"

extern volatile unsigned char frame_count;   /* irq_c64.s */
extern volatile unsigned char flip_pending, flip_took;
void irq_install (void);     /* banks the KERNAL out (irq_c64.s) */
void irq_flip_request (void);
void mul_init (void);        /* multiply tables (math_c64.s) */
extern unsigned char disk_device;           /* disk_c64.s */

static unsigned char g_last_sync;

unsigned char plat_sync (unsigned char frames)
{
    unsigned char now, n;
    while ((unsigned char) (frame_count - g_last_sync) < frames)
        ;
    now = frame_count;
    n = (unsigned char) (now - g_last_sync);
    g_last_sync = now;
    return n;
}

/* battle frames: the raster IRQ shows the drawn buffer at the first
 * vertical blank at least GAME_FRAMES_PER_STEP frames after the previous
 * flip (irq_c64.s), so the next sim step runs while the frame waits */
void plat_flip_request (void)
{
    irq_flip_request ();
}

unsigned char plat_flip_wait (void)
{
    while (flip_pending)
        ;
    return flip_took;
}

int main (void)
{
    b64_menu menu;
#ifndef MELEE64_PERF
    int demo;
#endif

    /* the drive the game was loaded from (KERNAL FA): the race files
     * come from there (race64.c) */
    disk_device = *(volatile unsigned char *) 0xBA;
    if (disk_device < 8)
        disk_device = 8;

    /* KERNAL PAL/NTSC flag (set at power-on from the raster line count):
     * $02A6 = 1 on PAL, 0 on NTSC. */
    if (*(volatile unsigned char *) 0x02A6 == 0)
    {
        disp_poke (0xD020, 2);
        r64_init ();
        r64_print_centered (10, "MELEE64 NEEDS A PAL C64", C_WHITE);
        r64_print_centered (12, "(NTSC IS NOT SUPPORTED)", C_GREY);
        for (;;)
            ;
    }

    irq_install ();         /* KERNAL out, HIBSS cleared: before anything */
    r64_init ();
    mul_init ();
    in_init ();
    g_last_sync = frame_count;

    b64_menu_init (&menu, (ph_u16) (disp_peek (0xD012) * 257u + 1u));
#ifdef MELEE64_PERF
    /* benchmark: always the same CPU-vs-CPU battle (deterministic); the
     * results screen appears after GAME_BENCH_STEPS steps */
#ifdef MELEE64_RBENCH
    game_bench_setup (&menu, MELEE64_RBENCH);   /* race ships, from disk */
#else
    game_bench_setup (&menu, 0);
#endif
    game_battle (&menu, 0);         /* (ends on the results screen) */
#else
    for (;;)
    {
        demo = game_menu (&menu);
        game_battle (&menu, demo);
        /* keep the chosen mode/fleets, back to the mode screen */
        menu.screen = MENU_MODE;
        menu.cursor = (ph_u8) menu.mode;
    }
#endif
}
