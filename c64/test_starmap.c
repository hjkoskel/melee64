/*
 *  test_starmap.c - the starmap on the host (game/starmap64.c): runs the
 *  render check (game/smtest64.c) and prints each render's hash
 *  (bm_hash), which the C64 build must match (make vice-starmap).  With
 *  a directory argument it also writes each render as a PPM there.
 *
 *  usage: test_starmap [DIR]
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/starmap64.h"
#include "game/bitmap64.h"
#include "game/smtest64.h"

/* the C64 palette (Pepto), as tools/mkfleet.py */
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
write_ppm (const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    int x, y;

    if (!dir)
        return;
    sprintf (path, "%s/%s.ppm", dir, name);
    f = fopen (path, "wb");
    if (!f)
    {
        perror (path);
        exit (1);
    }
    fprintf (f, "P6\n320 200\n255\n");
    for (y = 0; y < 200; ++y)
        for (x = 0; x < 320; ++x)
        {
            unsigned c = BM_SCREEN[(y >> 3) * 40 + (x >> 3)];
            unsigned b = BM_BITMAP[(y >> 3) * 320 + (x & ~7) + (y & 7)];
            unsigned col = (b & (0x80 >> (x & 7))) ? c >> 4 : c & 15;

            fwrite (pal[col], 1, 3, f);
        }
    fclose (f);
}

static const char *out_dir;

static void
rendered (ph_u8 n, const char *name)
{
    printf ("%u %-12s hash %04x  cursor %4d,%4d star %3d %s\n", n, name,
            bm_hash (), sm_cux, sm_cuy, sm_star, sm_name);
    write_ppm (out_dir, name);
}

int
main (int argc, char **argv)
{
    out_dir = argc > 1 ? argv[1] : NULL;
    sm_selftest (rendered);
    return 0;
}
