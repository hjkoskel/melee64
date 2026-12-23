/*
 *  test_solarsys.c - interplanetary flight on the host (game/ss64.c,
 *  game/ssr64.c): runs the check (game/sstest64.c) on a new game,
 *  drawing every frame, and prints each mark (the flight's checksum,
 *  the orbit's, the screen's hash), which the C64 build must match
 *  (make vice-solarsys).  -v: where the flagship is too; -p DIR: each
 *  mark's screen as DIR/NNN-NAME.ppm (with the flagship's sprite).
 *
 *  usage: test_solarsys [-v] [-p DIR]
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/sstest64.h"
#include "game/ssr64.h"
#include "game/bitmap64.h"

static int verbose;
static const char *ppm_dir;
static unsigned long all;
static unsigned char ship_spr[16 * 64];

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

static void
write_ppm (ph_u16 n, const char *name)
{
    static unsigned char pix[200][320];
    char path[512];
    FILE *f;
    int x, y, r, c;
    const unsigned char *spr = ship_spr + ssr_spr_frame * 64;

    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
        {
            unsigned cc = BM_SCREEN[(y >> 3) * 40 + (x >> 3)];
            unsigned b = BM_BITMAP[(y >> 3) * 320 + (x & ~7) + (y & 7)];
            pix[y][x] = (unsigned char) ((b & (0x80 >> (x & 7)))
                    ? cc >> 4 : cc & 15);
        }
    for (r = 0; r < 21; ++r)
        for (c = 0; c < 24; ++c)
            if (ssr_spr_on && (spr[r * 3 + (c >> 3)] & (0x80 >> (c & 7))))
            {
                x = ssr_spr_x - IP_SPR_HX + c;
                y = ssr_spr_y - IP_SPR_HY + r;
                if (x >= 0 && x < 320 && y >= 0 && y < 200)
                    pix[y][x] = 1;
            }
    sprintf (path, "%s/%03u-%s.ppm", ppm_dir, n, name);
    for (x = (int) strlen (path) - 5; path[x] != '/'; --x)
        if (path[x] == ' ')
            path[x] = '_';
    f = fopen (path, "wb");
    if (!f)
    {
        perror (path);
        exit (1);
    }
    fprintf (f, "P6\n320 200\n255\n");
    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
            fwrite (pal[pix[y][x]], 1, 3, f);
    fclose (f);
}

static void
marked (ph_u16 n, const char *name, ph_u16 star, ph_u16 frames,
        ph_u16 sum, ph_u16 osum)
{
    ph_u16 h;

    ssr_frame ();
    h = bm_hash ();
    printf ("%3u %-10s star %3u index %2u frames %4u ss %04x world %04x"
            " bm %04x mark %04x", n, name, star, g_uqm.star.index, frames,
            sum, osum, h, SS_MARK (sum, osum, h));
    if (verbose)
        printf ("  at %d,%d r%d inner %u ip %d,%d p0 %d,%d f%u",
                g_uqm.ship_x, g_uqm.ship_y, g_ss.radius, g_ss.inner,
                g_uqm.ip_x, g_uqm.ip_y, g_ss.planet[0].x,
                g_ss.planet[0].y, g_ss.planet[0].frame);
    printf ("\n");
    all = (all * 31 + sum + osum * 7u + frames + h * 3u) & 0xFFFFu;
    if (ppm_dir)
        write_ppm (n, name);
}

static void
stepped (ph_u8 ev)
{
    (void) ev;
    ssr_frame ();
}

int
main (int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; ++i)
        if (!strcmp (argv[i], "-v"))
            verbose = 1;
        else if (!strcmp (argv[i], "-p") && i + 1 < argc)
            ppm_dir = argv[++i];
        else
        {
            fprintf (stderr, "usage: test_solarsys [-v] [-p DIR]\n");
            return 2;
        }
    uqm_new_game ();
    ssr_ship_sprites (ship_spr);
    bm_init ();
    ss_selftest (marked, stepped);
    printf ("all %04lx\n", all);
    return 0;
}
