/*
 *  test_hyper.c - hyperspace on the host (game/hyper64.c,
 *  game/hyrender64.c): runs the simulation check (game/hytest64.c),
 *  drawing every frame, and prints each mark's checksum (hy_checksum)
 *  and render hash (hr_hash), which the C64 build must match (make
 *  vice-hyper), with where the flagship is.  -v: the encounters too;
 *  -p DIR: each mark's screen as DIR/NAME.ppm (the VIC's picture,
 *  without the border).
 *
 *  usage: test_hyper [-v] [-p DIR]
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/hyper64.h"
#include "game/hyrender64.h"
#include "game/hytest64.h"

static int verbose;
static const char *ppm_dir;

static const char *const left_name[3] = { "encounter", "system", "arilou" };

/* the C64 palette (Pepto), as test_starmap.c */
static const unsigned char pal[16][3] =
{
    { 0x00, 0x00, 0x00 }, { 0xFF, 0xFF, 0xFF }, { 0x68, 0x37, 0x2B },
    { 0x70, 0xA4, 0xB2 }, { 0x6F, 0x3D, 0x86 }, { 0x58, 0x8D, 0x43 },
    { 0x35, 0x28, 0x79 }, { 0xB8, 0xC7, 0x6F }, { 0x6F, 0x4F, 0x25 },
    { 0x43, 0x39, 0x00 }, { 0x9A, 0x67, 0x59 }, { 0x44, 0x44, 0x44 },
    { 0x6C, 0x6C, 0x6C }, { 0x9A, 0xD2, 0x84 }, { 0x6C, 0x5E, 0xB5 },
    { 0x95, 0x95, 0x95 }
};

static unsigned char pix[200][320], fg[200][320];

/* the screen as the VIC shows it: the characters (multicolour where the
 * colour has bit 3), then the sprites, 7 first */
static void picture (void)
{
    const hr_vic *v = &hr_shadow;
    int x, y, s;

    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
        {
            int cell = (y >> 3) * 40 + (x >> 3);
            unsigned char code = hr_screen[cell], c = hr_color[cell];
            unsigned char b = hr_chars[code * 8 + (y & 7)];
            if (c & 8)
            {
                int p = (b >> (6 - (x & 6))) & 3;
                static const unsigned char reg[3] = { 0, HR_RADAR_PAPER,
                        HR_PAPER_COL };
                pix[y][x] = (unsigned char) (p == 0 ? v->bg : p == 3
                        ? (c & 7) : reg[p]);
                fg[y][x] = (unsigned char) (p >= 2);
            }
            else
            {
                int on = (b >> (7 - (x & 7))) & 1;
                pix[y][x] = (unsigned char) (on ? (c & 7) : v->bg);
                fg[y][x] = (unsigned char) on;
            }
        }
    for (s = 7; s >= 0; --s)
    {
        const unsigned char *d;
        int sx, sy, ex, ey, r, k;
        if (!(v->on & (1 << s)))
            continue;
        d = hr_sprmem + (v->ptr[s] >= HR_SPR_BLOCK ? v->ptr[s] - HR_SPR_BLOCK
                : v->ptr[s] - HR_SPR_BLOCK2 + 64) * 64;
        sx = v->xy[s * 2] + ((v->msb >> s) & 1) * 256 - 24;
        if (sx >= 480)
            sx -= 504;
        sy = v->xy[s * 2 + 1] - 50;
        ex = (v->expx >> s) & 1;
        ey = (v->expy >> s) & 1;
        for (r = 0; r < 21; ++r)
            for (k = 0; k < 24; ++k)
            {
                int val, px, py, i, j;
                unsigned char col;
                if ((v->mc >> s) & 1)
                {
                    val = (d[r * 3 + k / 8] >> (6 - (k & 6))) & 3;
                    col = (unsigned char) (val == 1 ? HR_SPR_MC1 : val == 2
                            ? v->col[s] : HR_SPR_MC2);
                }
                else
                {
                    val = (d[r * 3 + k / 8] >> (7 - (k & 7))) & 1;
                    col = v->col[s];
                }
                if (!val)
                    continue;
                for (j = 0; j <= ey; ++j)
                    for (i = 0; i <= ex; ++i)
                    {
                        px = sx + (k << ex) + i;
                        py = sy + (r << ey) + j;
                        if (px < 0 || px >= 320 || py < 0 || py >= 200)
                            continue;
                        if (((v->prio >> s) & 1) && fg[py][px])
                            continue;
                        pix[py][px] = col;
                    }
            }
    }
}

static void write_ppm (const char *name)
{
    char path[512];
    FILE *f;
    int x, y;

    picture ();
    sprintf (path, "%s/%s.ppm", ppm_dir, name);
    f = fopen (path, "wb");
    if (!f)
    {
        perror (path);
        return;
    }
    fprintf (f, "P6\n320 200\n255\n");
    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
            fwrite (pal[pix[y][x]], 1, 3, f);
    fclose (f);
}

/* -t M: each frame's hy_checksum before mark M (as the C64's HY_TRACE) */
static int trace = -1, seg;
static unsigned trace_i;

static void stepped (ph_u8 events)
{
    if (seg == trace && trace_i < 600)
        printf ("t %u %04x\n", trace_i++, hy_checksum ());
    hr_frame (events);
    hr_commit ();
}

static void entered (void)
{
    hr_init ();
}

static void marked (ph_u8 n, const char *name)
{
    seg = n + 1;
    printf ("%u %-10s hy %04x hr %04x  frame %5u  at %4d,%4d  side %u"
            "  fuel %4lu  enc %u  cur %3u  day %u/%u/%u  %s\n",
            n, name, hy_checksum (), hr_hash (), g_hy.frame,
            (int) LOGX_TO_UNIVERSE (g_uqm.log_x),
            (int) LOGY_TO_UNIVERSE (g_uqm.log_y),
            GET_GAME_STATE (ARILOU_SPACE_SIDE), (unsigned long) g_uqm.fuel,
            g_uqm.n_enc, g_uqm.cur_star, g_uqm.month_index, g_uqm.day_index,
            g_uqm.year_index, g_hy.ship.mode == HM_GONE
                ? left_name[g_hy.left_to] : "flying");
    if (verbose)
    {
        ph_u8 k;
        for (k = 0; k < g_uqm.n_enc; ++k)
        {
            const enc64 *e = &g_uqm.enc[k];
            const hy_globe *g = &g_hy.globe[k];
            printf ("    enc %u: race %2u index %02x at %4d,%4d state %4d"
                    "  globe alive %u frame %2u solid %u shown %u\n", k,
                    e->type, e->index, e->star_x, e->star_y,
                    e->transition_state, g->alive, g->frame, !g->nonsolid,
                    g->shown);
        }
    }
    if (ppm_dir)
        write_ppm (name);
}

int main (int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; ++i)
    {
        if (!strcmp (argv[i], "-v"))
            verbose = 1;
        else if (!strcmp (argv[i], "-p") && i + 1 < argc)
            ppm_dir = argv[++i];
        else if (!strcmp (argv[i], "-t") && i + 1 < argc)
            trace = atoi (argv[++i]);
        else
        {
            fprintf (stderr, "usage: test_hyper [-v] [-p DIR] [-t MARK]\n");
            return 2;
        }
    }
    hy_selftest (marked, stepped, entered);
    return 0;
}
