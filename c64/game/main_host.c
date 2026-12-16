/*
 *  main_host.c - MELEE64 host driver (PC, fake VIC-II).
 *
 *  Runs the real game flow (game64.c) headlessly:
 *    1. scripted menu input: HUMAN VS CPU, build a fleet, start
 *    2. a battle for a fixed number of steps (player 1 scripted, CPU
 *       side 2), then a CPU-vs-CPU battle to completion
 *  and writes PPM screenshots of the fake VIC-II output.
 *
 *  Usage: game_main_host [steps]
 *         game_main_host bench   (state checksum of the benchmark battle)
 *
 *  Strict C89.
 */

#include "display.h"
#include "game/game64.h"
extern unsigned short g_rchk;      /* game64.c render check */
#include "game/render64.h"
#include "game/input64.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static unsigned long g_frame;
static unsigned long g_dump_at[8];
static int g_ndump;

static unsigned long g_shot_frame;      /* races mode: one shot */
static char g_shot_name[64];

static void write_ppm (const char *name)
{
    disp_u16 w = 0, h = 0;
    const disp_u8 *fb = disp_framebuffer (&w, &h);
    FILE *f = fopen (name, "wb");
    if (f == NULL || fb == NULL)
        return;
    fprintf (f, "P6\n%u %u\n255\n", (unsigned) w, (unsigned) h);
    fwrite (fb, 1, (size_t) w * h * 3, f);
    fclose (f);
    printf ("wrote %s\n", name);
}

unsigned char plat_sync (unsigned char frames)
{
    int i;
    g_frame += frames;
    disp_advance ((disp_u32) frames * 63UL * 312UL);
    if (g_shot_frame && g_frame >= g_shot_frame)
    {
        disp_render_frame ();
        write_ppm (g_shot_name);
        g_shot_frame = 0;
    }
    for (i = 0; i < g_ndump; ++i)
    {
        if (g_dump_at[i] && g_frame >= g_dump_at[i])
        {
            char name[64];
            disp_render_frame ();
            sprintf (name, "shot_%02d.ppm", i);
            write_ppm (name);
            g_dump_at[i] = 0;
        }
    }
    return frames;
}

void plat_flip_request (void)
{
    plat_sync (GAME_FRAMES_PER_STEP);
    r64_battle_flip ();
}

unsigned char plat_flip_wait (void)
{
    return GAME_FRAMES_PER_STEP;
}

static void dump_at (unsigned long frame)
{
    if (g_ndump < 8)
        g_dump_at[g_ndump++] = frame;
}

static void push (unsigned char port, unsigned char state, int frames)
{
    while (frames-- > 0)
        in_push (port, state);
}

/* one CPU-vs-CPU battle: result, and the state checksum at its end */
static int cvc (b64_menu *m, const ph_u8 *f0, ph_u8 n0, const ph_u8 *f1,
        ph_u8 n1, unsigned short limit, ph_u16 *ck)
{
    int r;
    m->mode = MODE_CVC;
    memcpy (m->fleet[0], f0, n0);
    memcpy (m->fleet[1], f1, n1);
    m->count[0] = n0;
    m->count[1] = n1;
    m->seed = 1234;
    g_game_step_limit = limit;
    r = game_battle (m, 0);
    *ck = b64_checksum (&g_battle);
    return r;
}

/* game_main_host races [type]: every ship (or one) against ships of
 * the first eight races and itself, twice each (the same result: no hidden
 * state), with a screenshot race_<type>.ppm */
static int races (b64_menu *m, int only)
{
    int t, bad = 0;
    for (t = 0; t < B64_NUM_SHIPS; ++t)
    {
        ph_u8 a[3], o[3];
        ph_u16 c1, c2, c3, c4;
        int r1, r2, r3, r4;
        unsigned f1, f3;
        unsigned long shot;
        if (only >= 0 && t != only)
            continue;
        a[0] = a[1] = a[2] = (ph_u8) t;
        o[0] = (ph_u8) (t % 8);         /* the first eight races */
        o[1] = (ph_u8) ((t + 3) % 8);
        o[2] = 7;
        /* RACE_SHOT=<step> [RACE_MIRROR=1]: the screenshot's step */
        sprintf (g_shot_name, "race_%02d.ppm", t);
        shot = 2 * (getenv ("RACE_SHOT")
                ? (unsigned long) atol (getenv ("RACE_SHOT")) : 150);
        g_shot_frame = getenv ("RACE_MIRROR") ? 0 : g_frame + shot;
        r1 = cvc (m, a, 2, o, 3, 3000, &c1);
        f1 = g_battle.frame;
        r2 = cvc (m, a, 2, o, 3, 3000, &c2);
        if (getenv ("RACE_MIRROR"))
            g_shot_frame = g_frame + shot;
        r3 = cvc (m, a, 3, a, 3, 3000, &c3);
        f3 = g_battle.frame;
        r4 = cvc (m, a, 3, a, 3, 3000, &c4);
        printf ("%-10s vs res: result=%d steps=%4u ck=%04X  mirror: "
                "result=%d steps=%4u ck=%04X%s\n",
                b64_ship_get (t)->name, r1, f1, (unsigned) c1, r3, f3,
                (unsigned) c3,
                (r1 != r2 || c1 != c2 || r3 != r4 || c3 != c4)
                ? "  NOT REPEATABLE" : "");
        if (r1 != r2 || c1 != c2 || r3 != r4 || c3 != c4)
            ++bad;
    }
    return bad != 0;
}

int main (int argc, char **argv)
{
    b64_menu menu;
    int r, steps = argc > 1 ? atoi (argv[1]) : 400;

    disp_init ();
    r64_init ();
    in_init ();
    b64_menu_init (&menu, 4242);

    if (argc > 1 && argv[1][0] == 'r')
        return races (&menu, argc > 2 ? atoi (argv[2]) : -1);

    if (argc > 1 && argv[1][0] == 'b')
    {
        /* the C64 benchmark battle (melee64_perf.prg): same setup, same
         * number of steps -> the checksums must match */
        /* bench race1 / race2: the race code benchmarks */
        int rb = argc > 2 && argv[2][0] == 'r' ? argv[2][4] - '0' : 0;
        if (argc > 5)                   /* trace base shift */
        {
            g_trace_base = (unsigned short) atoi (argv[4]);
            g_trace_shift = (unsigned char) atoi (argv[5]);
        }
        {
            extern unsigned char g_trace_rchk;  /* game64.c */
            extern unsigned short g_rchk_until;
            g_trace_rchk = getenv ("RCHK_TRACE") != NULL;
            g_rchk_until = rb ? GAME_RBENCH_STEPS : GAME_BENCH_STEPS;
        }
        game_bench_setup (&menu, (unsigned char) rb);
        g_game_step_limit = rb ? GAME_RBENCH_STEPS : GAME_BENCH_STEPS;
        if (getenv ("BENCH_STOP"))      /* debugging: stop early, dump */
            g_game_step_limit = (unsigned short) atoi (getenv ("BENCH_STOP"));
        game_battle (&menu, 0);
        printf ("bench: frame=%u checksum=%04X render=%04X\n",
                (unsigned) g_battle.frame,
                (unsigned) b64_checksum (&g_battle), (unsigned) g_rchk);
        if (getenv ("BENCH_STOP"))
        {
            int i;
            for (i = 0; i < 2; ++i)
            {
                const b64_ship *sh = &g_battle.ship[i];
                printf ("ship%d type%u elem%u crew%u en%u face%u st%02X pi%02X wc%u sc%u tw%u thw%u ec%u xs", i,
                        sh->type, sh->elem, sh->crew, sh->energy, sh->facing,
                        sh->status, sh->prev_input, sh->weapon_counter,
                        sh->special_counter, sh->turn_wait, sh->thrust_wait,
                        sh->energy_counter);
                {
                    int k;
                    for (k = 0; k < 10; ++k)
                        printf (" %u", g_battle.xs[i].r[k]);
                }
                printf (" form%u conf%u\n", g_battle.xs[i].form, g_battle.xs[i].confuse);
            }
            for (i = 0; i < B64_MAX_ELEMENTS; ++i)
            {
                const b64_element *e = &g_battle.el[i];
                if (e->type == EL_FREE)
                    continue;
                printf ("el%2d t%u s%u f%02X hp%u dm%u r%u a%u tw%u aux%u life%u x%d y%d vw%d vh%d\n",
                        i, e->type, e->side, e->flags, e->hit_points, e->damage,
                        e->radius, e->angle, e->track_wait, e->aux,
                        e->life, e->x, e->y, e->vel.vector_w, e->vel.vector_h);
            }
        }
        if (argc > 3)                   /* bench race<n> trace */
        {
            int i;
            for (i = 0; i < GAME_TRACE_N && g_trace_base
                    + (i << g_trace_shift) <= (int) g_battle.frame; ++i)
                printf ("trace %4d %04X\n", g_trace_base + (i << g_trace_shift),
                        (unsigned) g_bench_trace[i]);
        }
        return 0;
    }

    /* menu script (port 2): mode screen shows HUMAN VS CPU preselected;
     * FIRE -> fleet screen; add EARTHLING, down x3 -> YEHAT add, DONE */
    dump_at (1);
    push (2, 0, 2);
    push (2, IN_FIRE, 1); push (2, 0, 1);           /* mode -> fleet */
    push (2, IN_FIRE, 1); push (2, 0, 1);           /* add EARTHLING */
    push (2, IN_DOWN, 1); push (2, 0, 1);
    push (2, IN_DOWN, 1); push (2, 0, 1);
    push (2, IN_DOWN, 1); push (2, 0, 1);
    push (2, IN_FIRE, 1); push (2, 0, 1);           /* add YEHAT */
    push (2, IN_UP, 1); push (2, 0, 1);
    push (2, IN_UP, 1); push (2, 0, 1);
    push (2, IN_UP, 1); push (2, 0, 1);
    push (2, IN_UP, 1); push (2, 0, 1);             /* wrap to RAND */
    push (2, IN_UP, 1); push (2, 0, 1);             /* DONE */
    push (2, IN_FIRE, 1); push (2, 0, 1);           /* DONE -> start */
    dump_at (24);
    push (2, IN_FIRE, 1);                           /* launch */

    r = game_menu (&menu);
    printf ("menu: mode=%d demo=%d fleet0=%u fleet1=%u\n", (int) menu.mode,
            r, (unsigned) menu.count[0], (unsigned) menu.count[1]);

    /* battle: player 1 turns and fires; CPU flies side 2 */
    {
        int i;
        for (i = 0; i < 250; ++i)
            push (2, (unsigned char) (IN_FIRE | (i % 40 < 10 ? IN_UP : 0)
                    | (i % 40 >= 30 ? IN_RIGHT : 0)), 1);
    }
    dump_at (g_frame + 60);
    dump_at (g_frame + 240);
    g_game_step_limit = (unsigned short) steps;
    r = game_battle (&menu, 0);
    printf ("battle 1: result=%d frame=%u crew=%u/%u energy=%u/%u ships=%d/%d\n",
            r, (unsigned) g_battle.frame,
            (unsigned) g_battle.ship[0].crew, (unsigned) g_battle.ship[1].crew,
            (unsigned) g_battle.ship[0].energy, (unsigned) g_battle.ship[1].energy,
            b64_ships_remaining (&g_battle, 0), b64_ships_remaining (&g_battle, 1));

    /* CPU vs CPU to the end (or 6000 steps) */
    menu.mode = MODE_CVC;
    b64_menu_random_fleet (&menu, 0);
    b64_menu_random_fleet (&menu, 1);
    g_game_step_limit = 6000;
    dump_at (g_frame + 400);
    r = game_battle (&menu, 0);
    printf ("battle 2 (CvC): result=%d steps=%u ships=%d/%d\n", r,
            (unsigned) g_battle.frame,
            b64_ships_remaining (&g_battle, 0), b64_ships_remaining (&g_battle, 1));
    return 0;
}
