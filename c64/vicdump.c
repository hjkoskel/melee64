/*
 *  vicdump.c - generic host contact-sheet viewer.
 *
 *  Reads a raw binary file of C64 sprite frames (produced by
 *  png2c64.py --raw), renders each frame through the fake VIC-II as a
 *  sprite, and writes a contact-sheet PBM.  Works for any race/graphics
 *  set without recompiling: the frame data comes from a file, not a C
 *  header.
 *
 *  Usage: vicdump <frames.bin> <out.pbm> [hires|mc] [cols]
 *
 *  Strict C89.
 */

#include "display.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCALE   4
#define FRAME   63    /* bytes per sprite frame (21 rows x 3) */

static disp_u8 *g_canvas;
static int g_cw, g_ch;

static void write_pbm (const char *path, const disp_u8 *rgb, int w, int h)
{
    FILE *f = fopen (path, "wb");
    int x, y;
    if (f == NULL) return;
    fprintf (f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; ++y)
        for (x = 0; x < w; ++x)
        {
            int i = (y * w + x) * 3;
            fputc (rgb[i], f);
            fputc (rgb[i + 1], f);
            fputc (rgb[i + 2], f);
        }
    fclose (f);
}

int main (int argc, char **argv)
{
    FILE *f;
    long fsz;
    unsigned char *frames;
    int count, i, cols, mcm;
    disp_u16 w = 0, h = 0;
    const disp_u8 *fb;
    int rows;

    if (argc < 3)
    {
        fprintf (stderr, "usage: %s <frames.bin> <out.pbm> [hires|mc] [cols]\n",
                argv[0]);
        return 1;
    }
    mcm = (argc > 3 && strcmp (argv[3], "mc") == 0) ? 1 : 0;
    cols = (argc > 4) ? atoi (argv[4]) : 8;
    if (cols < 1) cols = 8;

    f = fopen (argv[1], "rb");
    if (f == NULL)
    {
        fprintf (stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    fseek (f, 0, SEEK_END);
    fsz = ftell (f);
    fseek (f, 0, SEEK_SET);
    count = (int) (fsz / FRAME);
    if (count <= 0)
    {
        fprintf (stderr, "empty input\n");
        return 1;
    }
    frames = (unsigned char *) malloc ((size_t) fsz);
    if (frames == NULL || fread (frames, 1, (size_t) fsz, f) != (size_t) fsz)
    {
        fprintf (stderr, "read error\n");
        return 1;
    }
    fclose (f);

    rows = (count + cols - 1) / cols;
    {
        int sw = mcm ? 12 : 24;
        int sh = 21;
        g_cw = cols * sw * SCALE;
        g_ch = rows * sh * SCALE;
    }
    g_canvas = (disp_u8 *) malloc ((size_t) g_cw * g_ch * 3);
    if (g_canvas == NULL) return 1;
    memset (g_canvas, 0, (size_t) g_cw * g_ch * 3);

    disp_init ();
    /* hires/MC text mode background blank; sprites on top */
    disp_poke (0xD011, 0x1B);
    disp_poke (0xD016, 0xC8);
    disp_poke (0xD01C, mcm ? 0x01 : 0x00);   /* sprite 0 multicolour */
    disp_poke (0xD018, 0x14);
    disp_poke (0xDD00, 0x03);
    disp_poke (0xD020, 0x00);
    disp_poke (0xD021, 0x00);    /* background black */
    disp_poke (0x07F8, 13);      /* sprite 0 pointer -> $0340 */
    {
        int a;
        for (a = 0x1000; a < 0x1800; ++a)
            disp_poke ((disp_u16) a, 0x00);
    }
    disp_poke (0xD015, 0x01);
    disp_poke (0xD027, 0x01);    /* sprite color white */
    if (mcm)
    {
        disp_poke (0xD025, 0x03);    /* MM0 cyan-ish */
        disp_poke (0xD026, 0x02);    /* MM1 red-ish  */
    }

    for (i = 0; i < count; ++i)
    {
        int col = i % cols;
        int row = i / cols;
        int j;
        int sw = mcm ? 12 : 24;
        int sh = 21;

        for (j = 0; j < FRAME; ++j)
            disp_poke ((disp_u16) (0x0340 + j), frames[(size_t) i * FRAME + j]);
        disp_poke (0xD000, 24);
        disp_poke (0xD001, 50);

        disp_render_frame ();
        disp_frame_size (&w, &h);
        fb = disp_framebuffer (&w, &h);
        if (fb == NULL) continue;

        {
            int sy, sx;
            for (sy = 0; sy < sh; ++sy)
                for (sx = 0; sx < sw; ++sx)
                {
                    int si = (sy * (int) w + sx) * 3;
                    int r = fb[si], g = fb[si + 1], b = fb[si + 2];
                    int dy, dx;
                    for (dy = 0; dy < SCALE; ++dy)
                        for (dx = 0; dx < SCALE; ++dx)
                        {
                            int cx = (col * sw + sx) * SCALE + dx;
                            int cy = (row * sh + sy) * SCALE + dy;
                            int di = (cy * g_cw + cx) * 3;
                            g_canvas[di] = (disp_u8) r;
                            g_canvas[di + 1] = (disp_u8) g;
                            g_canvas[di + 2] = (disp_u8) b;
                        }
                }
        }
    }

    write_pbm (argv[2], g_canvas, g_cw, g_ch);
    printf ("wrote %s (%dx%d, %d frames, %s)\n", argv[2], g_cw, g_ch,
            count, mcm ? "mc" : "hires");
    free (frames);
    free (g_canvas);
    return 0;
}