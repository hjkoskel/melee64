/*
 *  test_pipeline.c - end-to-end pipeline check:
 *
 *    UQM PNG  --png2c64.py-->  C array  --this test-->  fake VIC  --> PBM
 *
 *  Loads a converted ship sprite (c64/data/ship_human_cruiser.h), places
 *  it as a C64 MC sprite through the display seam, renders a frame and
 *  writes a PBM + ASCII preview so we can eyeball the result.
 *
 *  Strict C89.
 */

#include "display.h"
#include "data/ship_human_cruiser.h"

#include <stdio.h>
#include <string.h>

/* The converted sprite array (static const) comes from the generated
 * header: ship_human_cruiser_cruiser_big_000_png[] */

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

static void ascii_preview (const disp_u8 *rgb, int w, int h)
{
    int by, bx;
    for (by = 0; by < h; by += 4)
    {
        char line[128];
        int n = 0;
        for (bx = 0; bx < w && n < 100; bx += 4)
        {
            int i = (by * w + bx) * 3;
            int lum = rgb[i] + rgb[i + 1] + rgb[i + 2];
            line[n++] = lum > 400 ? '#' : (lum > 100 ? '+' : '.');
        }
        line[n] = '\0';
        printf ("%s\n", line);
    }
}

int main (void)
{
    disp_u16 w = 0, h = 0;
    const disp_u8 *fb;
    int i;

    disp_init ();

    /* MC sprite mode: enable multicolor so sprites are 12 wide. */
    disp_poke (0xD01C, 0x01);          /* sprite 0 multicolour */
    disp_poke (0xD021, 0x00);          /* black background */
    disp_poke (0x07F8, 13);            /* sprite 0 data at $0340 */
    disp_poke (0xD011, disp_peek (0xD011) | 0x10);   /* DEN=1 */

    /* Sprite 0: enable, position, color. */
    disp_poke (0xD015, 0x01);          /* sprite 0 enabled */
    disp_poke (0xD000, 24 + 40);        /* X */
    disp_poke (0xD001, 50 + 30);        /* Y */
    disp_poke (0xD027, 0x01);           /* sprite 0 color: white */

    /* Load the converted MC sprite data into sprite block 13 ($0340).
     * Use the generated pointer table (frames_human-style) so the table
     * is referenced and the build stays warning-free. */
    {
        const unsigned char *src = ship_human_cruiser_ptrs[0];
        for (i = 0; i < 63; ++i)
            disp_poke ((disp_u16) (0x0340 + i), src[i]);
    }

    disp_render_frame ();

    disp_frame_size (&w, &h);
    fb = disp_framebuffer (&w, &h);
    printf ("frame %ux%u\n", (unsigned) w, (unsigned) h);
    ascii_preview (fb, (int) w, (int) h);
    write_pbm ("test_pipeline.pbm", fb, (int) w, (int) h);
    printf ("wrote test_pipeline.pbm\n");
    return 0;
}