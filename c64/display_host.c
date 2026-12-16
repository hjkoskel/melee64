/*
 *  display_host.c - display seam backed by the fake VIC-II.
 *
 *  Used for PC development: the game's display code runs unmodified,
 *  frames are rendered into an RGB888 framebuffer that tests can inspect.
 */

#include "display.h"
#include "vicii.h"

#include <stdlib.h>
#include <string.h>

static vicii_t g_vic;
static disp_u8 *g_fb;
static disp_u16 g_fb_w, g_fb_h;
static disp_u16 g_max_w = 320, g_max_h = 200;

void disp_init (void)
{
    vicii_init (&g_vic);
    if (g_fb == NULL)
        g_fb = (disp_u8 *) malloc ((size_t) g_max_w * g_max_h * 3);
    g_fb_w = 0;
    g_fb_h = 0;
}

void disp_ram_begin (void)
{
    g_vic.ram_under_io = 1;
}

void disp_ram_end (void)
{
    g_vic.ram_under_io = 0;
}

void disp_reset (void)
{
    vicii_reset (&g_vic);
}

void disp_poke (disp_u16 addr, disp_u8 val)
{
    vicii_poke (&g_vic, addr, val);
}

disp_u8 disp_peek (disp_u16 addr)
{
    return vicii_peek (&g_vic, addr);
}

void disp_advance (disp_u32 cycles)
{
    vicii_advance (&g_vic, cycles);
}

disp_u16 disp_raster (void)
{
    return vicii_get_raster (&g_vic);
}

void disp_set_irq_callback (disp_irq_fn cb, void *user)
{
    vicii_set_irq_callback (&g_vic,
            (vic_irq_fn) cb, user);
}

void disp_render_frame (void)
{
    disp_u16 w = 0, h = 0;
    disp_frame_size (&w, &h);
    if (w == 0 || h == 0)
        return;
    if ((disp_u16) (w * h * 3) > (disp_u16) (g_max_w * g_max_h * 3))
        return;    /* framebuffer too small - shouldn't happen */
    g_fb_w = w;
    g_fb_h = h;
    vicii_render (&g_vic, g_fb);
}

void disp_frame_size (disp_u16 *w, disp_u16 *h)
{
    vic_u16 fw = 0, fh = 0;
    if (!vicii_frame_size (&g_vic, &fw, &fh))
    {
        if (w != NULL) *w = 0;
        if (h != NULL) *h = 0;
        return;
    }
    if (w != NULL) *w = fw;
    if (h != NULL) *h = fh;
}

const disp_u8 *disp_framebuffer (disp_u16 *w, disp_u16 *h)
{
    if (w != NULL) *w = g_fb_w;
    if (h != NULL) *h = g_fb_h;
    return g_fb;
}