/*
 *  Host-side test for the fake VIC-II.
 *
 *  Builds a procedural character set, fills screen RAM with text, sets up
 *  color RAM and a few sprites, renders a frame and writes it as a PPM
 *  image.  Also exercises the raster beam / IRQ path.
 *
 *  Build (host):  make -C c64 test
 *  Strict C89.
 */

#include "vicii.h"

#include <stdio.h>
#include <string.h>

static vicii_t g_vic;
static unsigned char g_charset[2048];
static unsigned char g_fb[320 * 200 * 3];
static int g_irq_count;

/* Build a trivial charset: glyph n draws a pattern derived from n so that
 * every code is visually distinct (top-left triangle + diagonal stripes). */
static void build_charset (void)
{
    int code;
    int row;
    for (code = 0; code < 256; ++code)
    {
        for (row = 0; row < 8; ++row)
        {
            int b = 0;
            int x;
            for (x = 0; x < 8; ++x)
            {
                int on = ((code >> (x & 3)) & 1) && (row >= x % 4);
                if (on || ((code & 0x80) && row == (code & 7)))
                    b |= 0x80 >> x;
            }
            g_charset[code * 8 + row] = (unsigned char) b;
        }
    }
}

static void on_irq (void *user)
{
    (void) user;
    ++g_irq_count;
}

static void write_pbm (const char *path, const unsigned char *rgb,
        int w, int h)
{
    FILE *f = fopen (path, "wb");
    int y, x;
    if (f == NULL)
    {
        printf ("could not open %s\n", path);
        return;
    }
    fprintf (f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; ++y)
    {
        for (x = 0; x < w; ++x)
        {
            int i = (y * w + x) * 3;
            fputc (rgb[i], f);
            fputc (rgb[i + 1], f);
            fputc (rgb[i + 2], f);
        }
    }
    fclose (f);
}

int main (void)
{
    vic_u16 w = 0, h = 0;
    int i;
    unsigned char *screen = &g_vic.ram[0x0400];
    unsigned char *color = &g_vic.io[0x800];

    vicii_init (&g_vic);
    build_charset ();
    vicii_set_charset (&g_vic, g_charset);
    vicii_set_irq_callback (&g_vic, on_irq, NULL);

    /* Screen RAM: fill with printable ASCII so the charset shows. */
    for (i = 0; i < 1000; ++i)
        screen[i] = (unsigned char) (32 + (i % 95));

    /* Color RAM: one byte per cell (low nibble), rainbow stripes. */
    for (i = 0; i < 1000; ++i)
        color[i] = (unsigned char) ((i * 7) & 0x0F);

    /* Sprites: enable 0 and 3, position them, give them data. */
    g_vic.io[0x015] = 0x09;              /* sprites 0 and 3 */
    g_vic.io[0x000] = 24 + 40;  g_vic.io[0x001] = 50 + 30;   /* sprite 0 */
    g_vic.io[0x006] = 24 + 200; g_vic.io[0x007] = 50 + 100;  /* sprite 3 */
    g_vic.ram[0x07F8] = 13;                /* sprite 0 data at $0340 */
    g_vic.ram[0x07FB] = 14;                /* sprite 3 data at $0380 */
    g_vic.io[0x027] = 0x06;              /* sprite 0 color: dark yellow */
    g_vic.io[0x02D] = 0x03;              /* sprite 3 color: light green */
    for (i = 0; i < 63; ++i)
        g_vic.ram[0x0340 + i] = 0xA5;       /* sprite 0 data */
    for (i = 0; i < 63; ++i)
        g_vic.ram[0x0380 + i] = 0x3C;       /* sprite 3 data */

    /* Raster test: run two frames worth of cycles; the IRQ should fire. */
    g_vic.io[0x012] = 100;               /* raster compare line 100 */
    g_vic.io[0x01A] = 0x01;              /* raster IRQ enable */
    vicii_advance (&g_vic, 63 * 312 * 2);
    printf ("raster after 2 frames: %u, irq fires: %d\n",
            (unsigned) vicii_get_raster (&g_vic), g_irq_count);

    /* Render text mode. */
    if (!vicii_frame_size (&g_vic, (unsigned short *) &w,
                (unsigned short *) &h))
        printf ("illegal mode!\n");
    printf ("frame: %dx%d\n", w, h);
    vicii_render (&g_vic, g_fb);
    write_pbm ("test_text.pbm", g_fb, w, h);

    /* Render hires bitmap mode.  Bitmap base is selected by $D018 bit 3:
     * 0 -> $0000-$1FFF, 1 -> $2000-$3FFF (within the VIC bank). */
    g_vic.io[0x011] &= (unsigned char) ~0x20;   /* BMM=0 */
    g_vic.io[0x011] |= 0x20;                    /* BMM=1 */
    g_vic.io[0x018] |= 0x08;                     /* bitmap at $2000 */
    for (i = 0; i < 8000; ++i)
        g_vic.ram[0x2000 + i] = (unsigned char) (i * 31 + 7);
    vicii_frame_size (&g_vic, (unsigned short *) &w,
            (unsigned short *) &h);
    printf ("bitmap frame: %dx%d\n", w, h);
    vicii_render (&g_vic, g_fb);
    write_pbm ("test_bitmap.pbm", g_fb, w, h);

    printf ("wrote test_text.pbm and test_bitmap.pbm\n");
    return 0;
}