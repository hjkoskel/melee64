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

#if defined(PRG_MELEE) || defined(PRG_BATTLE)
/* A mode program (game/res64.h): MELEE runs the SuperMelee menu, then
 * switches to BATTLE, which fights one battle and switches back.  The
 * menu's set-up (mode, fleets, seed, music, level) goes through the
 * resident state.  The boot program checked PAL already. */
#include <string.h>
#include "game/res64.h"
#if defined(PRG_BATTLE) && defined(UQM_CAMP)
#define B64_CAMP                    /* UQM64's BATTLE (battlec.prg) */
#include "game/camp64.h"
#endif

#ifdef UQM_MELEE
/* UQM64's SuperMelee (from its title, on its disk 2: C64FULLUQMPORT.md
 * section 7.1): back to the title, on the game's disk (disk 1, its
 * boot file "uqm64" there), asked for until it is in the drive */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);

void uqm_title (void)
{
    ph_u8 e, last = 0xFF;

    r64_text_mode ();
    r64_clear ();
    for (;;)
    {
        if (g_res.fast)
            g_res.fast |= 0x80;     /* (another disk: game/drive.s) */
        if (disk_load ("uqm64", 0x4000u) == 0)
            break;
        r64_print_centered (10, "INSERT DISK 1 (THE GAME DISK)", C_WHITE);
        r64_print_centered (12, "AND PRESS FIRE", C_GREY);
        do
        {
            plat_sync (1);
            e = (ph_u8) (in_joy (1) | in_joy (2) | in_keys ());
            e = (ph_u8) (e & ~last & IN_FIRE);
            last = (ph_u8) (in_joy (1) | in_joy (2) | in_keys ());
        } while (!e);
        r64_clear ();
    }
    memset (&g_res.u, 0, sizeof g_res.u);
    g_res.melee_ok = 0;
    g_res.game_ok = 0;              /* COMM: the title */
    g_res.next = PRG_ID_COMM;
    g_res.prev = PRG_ID_MELEE;
    res_switch ();
}
#endif

/* PRG_AUTOTEST (make vice-switch): no player.  MELEE starts a CPU vs
 * CPU battle of random fleets at once, BATTLE stops it after
 * AUTOTEST_STEPS steps; after AUTOTEST_SWITCHES switches MELEE stops
 * with RES_TEST_DONE (tools/viceswitch.sh reads the switch times) */
#define AUTOTEST_STEPS 100
#define AUTOTEST_SWITCHES 5

int main (void)
{
    b64_menu menu;

    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
#ifdef PRG_BATTLE
    disk_device = g_res.device;     /* the race files (race64.c) */
#ifdef B64_CAMP
    if (g_res.battle != RES_BATTLE_CAMP && !g_res.melee_ok)
#else
    if (!g_res.melee_ok)
#endif
    {                               /* (no set-up: to the menu) */
        g_res.next = PRG_ID_MELEE;
        res_switch ();
    }
#endif
    irq_install ();
#ifdef PRG_BATTLE
    r64_init ();
    mul_init ();
#else
    r64_text_init ();
    r64_text_mode ();
#endif
    in_init ();
    g_last_sync = frame_count;

#ifdef PRG_MELEE
    if (g_res.melee_ok)
        memcpy (&menu, &g_res.u.melee, sizeof menu);
    else
        b64_menu_init (&menu, (ph_u16) (disp_peek (0xD012) * 257u + 1u));
#else
    memcpy (&menu, &g_res.u.melee, sizeof menu);
#endif
#ifdef PRG_MELEE
#ifdef PRG_AUTOTEST
    if (g_res.switches >= AUTOTEST_SWITCHES)
    {
        r64_print_centered (11, "SWITCH TEST DONE", C_GREEN);
        g_res.test_done = RES_TEST_DONE;
        for (;;)
            ;
    }
    menu.mode = MODE_CVC;
    menu.count[0] = menu.count[1] = 0;
    b64_menu_random_fleet (&menu, 0);
    b64_menu_random_fleet (&menu, 1);
#elif defined (UQM_MELEE)
    if (game_menu (&menu))
        uqm_title ();               /* (never returns) */
#else
    game_menu (&menu);
#endif
    r64_text_mode ();
    r64_print_centered (11, "LOADING", C_GREY);
    g_res.next = PRG_ID_BATTLE;
    g_res.battle = RES_BATTLE_MELEE;
#else
#ifdef PRG_AUTOTEST
    g_game_step_limit = AUTOTEST_STEPS;
#endif
#ifdef B64_CAMP
    if (g_res.battle == RES_BATTLE_CAMP)
        camp_run ();                /* (never returns) */
#endif
    game_battle (&menu, 0);
    /* keep the chosen mode/fleets, back to the mode screen */
    menu.screen = MENU_MODE;
    menu.cursor = (ph_u8) menu.mode;
    r64_text_mode ();
    r64_print_centered (11, "LOADING", C_GREY);
    g_res.next = PRG_ID_MELEE;
#endif
    memcpy (&g_res.u.melee, &menu, sizeof menu);
    g_res.melee_ok = 1;
#ifdef PRG_MELEE
    g_res.prev = PRG_ID_MELEE;
#else
    g_res.prev = PRG_ID_BATTLE;
#endif
    res_switch ();
    return 0;
}

#else /* the one-program build (melee64.prg, the benchmarks) */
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
#endif
