/*
 *  vicshow.c - host viewer: render converted UQM graphics (in VIC sprite
 *  format) back to viewable PBM images through the fake VIC-II.
 *
 *  For each graphic set it builds a contact sheet: every animation frame
 *  is loaded as a C64 hires sprite (24x21), rendered by the fake VIC, and
 *  blitted (4x upscaled) into a grid.  Writes one PBM per set.
 *
 *  This is the "VIC format -> PBM for viewing" round trip the port needs
 *  to sanity-check conversions without a real C64.
 *
 *  Strict C89.
 */

#include "display.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/frames_human.h"
#include "data/frames_asteroid.h"

#define SCALE       4
#define SPRITE_W    24
#define SPRITE_H    21
#define COLS        8

static disp_u8 *g_canvas;
static int g_cw, g_ch;

static void canvas_init (int w, int h)
{
    g_cw = w;
    g_ch = h;
    g_canvas = (disp_u8 *) malloc ((size_t) w * h * 3);
}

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

/* Render one contact sheet for a frame set and write a PBM. */
static void sheet (const unsigned char *const *ptrs, int count,
        const char *path)
{
    disp_u16 w = 0, h = 0;
    const disp_u8 *fb;
    int rows, i;

    rows = (count + COLS - 1) / COLS;
    canvas_init (COLS * SPRITE_W * SCALE, rows * SPRITE_H * SCALE);
    /* clear canvas to black */
    for (i = 0; i < g_cw * g_ch * 3; ++i)
        g_canvas[i] = 0;

    disp_init ();
    /* hires text mode, blank charset -> black background; sprites on top */
    disp_poke (0xD011, 0x1B);
    disp_poke (0xD018, 0x14);
    disp_poke (0xDD00, 0x03);
    disp_poke (0xD020, 0x00);
    disp_poke (0xD021, 0x00);    /* background black */
    disp_poke (0x07F8, 13);      /* sprite 0 pointer -> $0340 */    /* border black */
    /* blank the charset (char 0 = blank) by clearing $1000..$17FF */
    {
        int a;
        for (a = 0x1000; a < 0x1800; ++a)
            disp_poke ((disp_u16) a, 0x00);
    }

    disp_poke (0xD015, 0x01);    /* sprite 0 enabled */
    disp_poke (0xD027, 0x01);    /* sprite 0 color: white */

    for (i = 0; i < count; ++i)
    {
        int col = i % COLS;
        int row = i / COLS;
        int j;

        /* load sprite 0 data */
        for (j = 0; j < 63; ++j)
            disp_poke ((disp_u16) (0x0340 + j), ptrs[i][j]);
        disp_poke (0xD000, 24);   /* X: left edge of the display window */
        disp_poke (0xD001, 50);   /* Y: top edge */

        disp_render_frame ();
        disp_frame_size (&w, &h);
        fb = disp_framebuffer (&w, &h);
        if (fb == NULL)
            continue;

        /* blit the 24x21 sprite region, upscaled, into the canvas */
        {
            int sy, sx;
            for (sy = 0; sy < SPRITE_H; ++sy)
                for (sx = 0; sx < SPRITE_W; ++sx)
                {
                    int si = (sy * (int) w + sx) * 3;
                    int r = fb[si], g = fb[si + 1], b = fb[si + 2];
                    int dy, dx;
                    for (dy = 0; dy < SCALE; ++dy)
                        for (dx = 0; dx < SCALE; ++dx)
                        {
                            int cx = (col * SPRITE_W + sx) * SCALE + dx;
                            int cy = (row * SPRITE_H + sy) * SCALE + dy;
                            int di = (cy * g_cw + cx) * 3;
                            g_canvas[di] = (disp_u8) r;
                            g_canvas[di + 1] = (disp_u8) g;
                            g_canvas[di + 2] = (disp_u8) b;
                        }
                }
        }
    }

    write_pbm (path, g_canvas, g_cw, g_ch);
    printf ("wrote %s (%dx%d, %d frames)\n", path, g_cw, g_ch, count);
    free (g_canvas);
    g_canvas = NULL;
}

int main (void)
{
    sheet (frames_human_ptrs, frames_human_COUNT, "vicshow_human.pbm");
    sheet (frames_asteroid_ptrs, frames_asteroid_COUNT,
            "vicshow_asteroid.pbm");
    return 0;
}