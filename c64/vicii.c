/*
 *  fake VIC-II (MOS 6569, PAL) - C89 software model of the C64 video chip.
 *
 *  See vicii.h for the API and the list of remaining approximations.
 *  Strict C89: compiles with gcc -std=c89 -pedantic-errors.
 *
 *  Hardware facts modelled (checked against the C64 Programmer's Reference
 *  and VICE behaviour):
 *    - colour RAM: ONE byte per cell at $D800+cell, low nibble significant
 *    - character ROM visible to the VIC at $1000-$1FFF of banks 0 and 2
 *      (CPU RAM there is invisible to the VIC)
 *    - sprite data pointers live at screen_base + $3F8 + n; data address
 *      = bank_base + pointer * 64
 *    - sprite coordinates: X=24 / Y=50 is the top-left pixel of the
 *      320x200 display window
 *    - multicolour sprite bit pairs: 01 = $D025, 10 = sprite colour,
 *      11 = $D026; pixels are 2 wide
 *    - multicolour text: only cells whose colour RAM bit 3 is set are
 *      multicolour (00=$D021 01=$D022 10=$D023 11=colour&7); pixels 2 wide
 *    - bitmap mode memory is laid out in 8x8 cells (8 consecutive bytes
 *      per cell, 320 bytes per character row)
 *    - $D01B sprite/background priority
 *    - PAL timing: 63 cycles per line, 312 lines per frame
 */

#include "vicii.h"

#include <string.h>

/* ---------------------------------------------------------------------- */
/*  Palette ("pepto" PAL palette, as used by VICE)                          */
/* ---------------------------------------------------------------------- */

const vic_u8 vicii_palette[16][3] =
{
    { 0x00, 0x00, 0x00 },    /* 0 black       */
    { 0xFF, 0xFF, 0xFF },    /* 1 white       */
    { 0x68, 0x37, 0x2B },    /* 2 red         */
    { 0x70, 0xA4, 0xB2 },    /* 3 cyan        */
    { 0x6F, 0x3D, 0x86 },    /* 4 purple      */
    { 0x58, 0x8D, 0x43 },    /* 5 green       */
    { 0x35, 0x28, 0x79 },    /* 6 blue        */
    { 0xB8, 0xC7, 0x6F },    /* 7 yellow      */
    { 0x6F, 0x4F, 0x25 },    /* 8 orange      */
    { 0x43, 0x39, 0x00 },    /* 9 brown       */
    { 0x9A, 0x67, 0x59 },    /* A light red   */
    { 0x44, 0x44, 0x44 },    /* B dark grey   */
    { 0x6C, 0x6C, 0x6C },    /* C grey        */
    { 0x9A, 0xD2, 0x84 },    /* D light green */
    { 0x6C, 0x5E, 0xB5 },    /* E light blue  */
    { 0x95, 0x95, 0x95 }     /* F light grey  */
};

/* ---------------------------------------------------------------------- */
/*  Internal helpers                                                        */
/* ---------------------------------------------------------------------- */

static vic_u8 reg (const vicii_t *v, vic_u16 off)
{
    return v->io[off];
}

/* CIA #2 $DD00 bits 0-1 select the 16 KiB VIC bank:
 *   %11 -> bank 0 ($0000)  %10 -> bank 1 ($4000)
 *   %01 -> bank 2 ($8000)  %00 -> bank 3 ($C000)
 */
static vic_u16 vic_bank_base (const vicii_t *v)
{
    vic_u16 sel = (vic_u16) (v->io[CIA2_VICBANK - 0xD000] & 3);
    return (vic_u16) ((3 - sel) << 14);
}

/* One VIC memory fetch (14-bit address inside the current bank).  The
 * character ROM shadows $1000-$1FFF in banks 0 and 2. */
static vic_u8 vic_fetch (const vicii_t *v, vic_u16 bank, vic_u16 off)
{
    off &= 0x3FFF;
    if ((bank == 0x0000 || bank == 0x8000) && off >= 0x1000 && off < 0x2000)
    {
        if (v->charset != NULL)
            return v->charset[off & 0x0FFF & 0x07FF];
        return 0;
    }
    return v->ram[(vic_u16) (bank + off)];
}

static vic_u8 cell_color (const vicii_t *v, vic_u16 cell)
{
    return (vic_u8) (v->io[0x800 + cell] & 0x0F);
}

/* ---------------------------------------------------------------------- */
/*  Lifecycle                                                               */
/* ---------------------------------------------------------------------- */

void vicii_init (vicii_t *v)
{
    memset (v, 0, sizeof (*v));
    v->charset = NULL;
    v->irq_cb = NULL;
    v->irq_user = NULL;
    vicii_reset (v);
}

void vicii_reset (vicii_t *v)
{
    v->io[0x011] = 0x1B;    /* DEN=1, RSEL=1 (25 rows), YSCROLL=3 */
    v->io[0x016] = 0xC8;    /* CSEL=1 (40 columns) */
    v->io[0x018] = 0x14;    /* screen $0400, charset $1000 (ROM) */
    v->io[0x020] = 0x0E;    /* border light blue */
    v->io[0x021] = 0x06;    /* background blue */
    v->io[CIA2_VICBANK - 0xD000] = 0x03;
    v->cycles = 0;
    v->raster = 0;
    v->irq_pending = 0;
}

static int is_io (const vicii_t *v, vic_u16 addr)
{
    return addr >= 0xD000 && addr < 0xE000 && !v->ram_under_io;
}

vic_u8 vicii_peek (vicii_t *v, vic_u16 addr)
{
    if (!is_io (v, addr))
        return v->ram[addr];
    if (addr == 0xD012)
        return (vic_u8) (v->raster & 0xFF);
    if (addr == 0xD011)
        return (vic_u8) ((v->io[0x011] & 0x7F) | ((v->raster >> 1) & 0x80));
    return v->io[addr - 0xD000];
}

void vicii_poke (vicii_t *v, vic_u16 addr, vic_u8 val)
{
    if (is_io (v, addr))
        v->io[addr - 0xD000] = val;
    else
        v->ram[addr] = val;
}

void vicii_set_charset (vicii_t *v, const vic_u8 *rom2k)
{
    v->charset = rom2k;
}

void vicii_set_irq_callback (vicii_t *v, vic_irq_fn cb, void *user)
{
    v->irq_cb = cb;
    v->irq_user = user;
}

/* ---------------------------------------------------------------------- */
/*  Raster timing (PAL)                                                     */
/* ---------------------------------------------------------------------- */

static vic_u16 irq_compare (const vicii_t *v)
{
    vic_u16 c = reg (v, VIC_RASTER);
    if (reg (v, VIC_CR1) & VIC_CR1_RST8)
        c |= 0x100;
    return c;
}

static int raster_irq_enabled (const vicii_t *v)
{
    return v->io[0x01A] & 1;     /* $D01A bit 0: raster IRQ enable */
}

void vicii_advance (vicii_t *v, vic_u32 cycles)
{
    vic_u32 old_line = v->cycles / VIC_CYCLES_PER_LINE;
    vic_u32 new_line;
    vic_u32 line;

    v->cycles += cycles;
    new_line = v->cycles / VIC_CYCLES_PER_LINE;
    v->raster = (vic_u16) (new_line % VIC_LINES_PER_FRAME);

    if (raster_irq_enabled (v))
    {
        vic_u16 cmp = irq_compare (v);
        for (line = old_line + 1; line <= new_line; ++line)
        {
            if ((line % VIC_LINES_PER_FRAME) == (vic_u32) cmp)
            {
                v->irq_pending = 1;
                v->io[0x019] |= 0x81;
                if (v->irq_cb != NULL)
                    v->irq_cb (v->irq_user);
            }
        }
    }
}

vic_u16 vicii_get_raster (const vicii_t *v)
{
    return v->raster;
}

/* ---------------------------------------------------------------------- */
/*  Mode handling                                                           */
/* ---------------------------------------------------------------------- */

int vicii_frame_size (const vicii_t *v, vic_u16 *w, vic_u16 *h)
{
    vic_u8 cr1 = reg (v, VIC_CR1);
    vic_u8 cr2 = reg (v, VIC_CR2);
    /* ECM together with BMM or MCM is an invalid mode (black screen) but
     * still a 320x200 window. */
    *w = 320;
    *h = 200;
    if ((cr1 & VIC_CR1_ECM) && ((cr1 & VIC_CR1_BMM) || (cr2 & VIC_CR2_MCM)))
        return 0;
    return 1;
}

/* ---------------------------------------------------------------------- */
/*  Rendering                                                               */
/* ---------------------------------------------------------------------- */

/* Per-pixel layers of the 320x200 window, built before compositing. */
static vic_u8 g_bg_color[320 * 200];
static vic_u8 g_bg_fore[320 * 200];   /* 1 = foreground pixel (priority/collision) */

static void put_rgb (vic_u8 *rgb, vic_u32 i, vic_u8 color)
{
    rgb[i * 3 + 0] = vicii_palette[color & 15][0];
    rgb[i * 3 + 1] = vicii_palette[color & 15][1];
    rgb[i * 3 + 2] = vicii_palette[color & 15][2];
}

static void render_background (const vicii_t *v)
{
    vic_u8 cr1 = reg (v, VIC_CR1);
    vic_u8 cr2 = reg (v, VIC_CR2);
    vic_u8 ecm = (vic_u8) ((cr1 & VIC_CR1_ECM) != 0);
    vic_u8 bmm = (vic_u8) ((cr1 & VIC_CR1_BMM) != 0);
    vic_u8 mcm = (vic_u8) ((cr2 & VIC_CR2_MCM) != 0);
    vic_u16 bank = vic_bank_base (v);
    vic_u16 screen = (vic_u16) (((reg (v, VIC_MEMSETUP) >> 4) & 0x0F) * 1024);
    vic_u16 charset = (vic_u16) (((reg (v, VIC_MEMSETUP) >> 1) & 7) * 2048);
    vic_u16 bitmap = (vic_u16) ((reg (v, VIC_MEMSETUP) & 8) ? 0x2000 : 0);
    vic_u8 bg0 = (vic_u8) (reg (v, VIC_BG0) & 15);
    vic_u16 cx, cy;

    if (ecm && (bmm || mcm))
    {
        memset (g_bg_color, 0, sizeof g_bg_color);
        memset (g_bg_fore, 0, sizeof g_bg_fore);
        return;
    }

    for (cy = 0; cy < 25; ++cy)
    {
        for (cx = 0; cx < 40; ++cx)
        {
            vic_u16 cell = (vic_u16) (cy * 40 + cx);
            vic_u8 code = vic_fetch (v, bank, (vic_u16) (screen + cell));
            vic_u8 col = cell_color (v, cell);
            vic_u8 row;
            for (row = 0; row < 8; ++row)
            {
                vic_u8 b, px;
                vic_u32 base = (vic_u32) (cy * 8 + row) * 320 + cx * 8;
                if (bmm)
                    b = vic_fetch (v, bank,
                            (vic_u16) (bitmap + cell * 8 + row));
                else if (ecm)
                    b = vic_fetch (v, bank,
                            (vic_u16) (charset + (code & 0x3F) * 8 + row));
                else
                    b = vic_fetch (v, bank,
                            (vic_u16) (charset + code * 8 + row));

                if (bmm && !mcm)
                {
                    vic_u8 fg = (vic_u8) (code >> 4), bgc = (vic_u8) (code & 15);
                    for (px = 0; px < 8; ++px)
                    {
                        int on = (b >> (7 - px)) & 1;
                        g_bg_color[base + px] = on ? fg : bgc;
                        g_bg_fore[base + px] = (vic_u8) on;
                    }
                }
                else if (bmm && mcm)
                {
                    for (px = 0; px < 4; ++px)
                    {
                        int val = (b >> (6 - 2 * px)) & 3;
                        vic_u8 c = val == 0 ? bg0
                                 : val == 1 ? (vic_u8) (code >> 4)
                                 : val == 2 ? (vic_u8) (code & 15)
                                 : col;
                        g_bg_color[base + 2 * px] = c;
                        g_bg_color[base + 2 * px + 1] = c;
                        g_bg_fore[base + 2 * px] = (vic_u8) (val >= 2);
                        g_bg_fore[base + 2 * px + 1] = (vic_u8) (val >= 2);
                    }
                }
                else if (mcm && (col & 8))
                {
                    for (px = 0; px < 4; ++px)
                    {
                        int val = (b >> (6 - 2 * px)) & 3;
                        vic_u8 c = val == 0 ? bg0
                                 : val == 1 ? (vic_u8) (reg (v, VIC_BG1) & 15)
                                 : val == 2 ? (vic_u8) (reg (v, VIC_BG2) & 15)
                                 : (vic_u8) (col & 7);
                        g_bg_color[base + 2 * px] = c;
                        g_bg_color[base + 2 * px + 1] = c;
                        g_bg_fore[base + 2 * px] = (vic_u8) (val >= 2);
                        g_bg_fore[base + 2 * px + 1] = (vic_u8) (val >= 2);
                    }
                }
                else
                {
                    vic_u8 bgc = ecm
                        ? (vic_u8) (reg (v, (vic_u16) (VIC_BG0 + (code >> 6))) & 15)
                        : bg0;
                    for (px = 0; px < 8; ++px)
                    {
                        int on = (b >> (7 - px)) & 1;
                        g_bg_color[base + px] = on ? col : bgc;
                        g_bg_fore[base + px] = (vic_u8) on;
                    }
                }
            }
        }
    }
}

/* Draw sprite n into rgb (320x200 window); records sprite coverage. */
static void draw_sprite (const vicii_t *v, vic_u8 *rgb, vic_u8 n,
        vic_u8 *cover, vic_u8 *sbcol)
{
    vic_u16 bank = vic_bank_base (v);
    vic_u16 screen = (vic_u16) (((reg (v, VIC_MEMSETUP) >> 4) & 0x0F) * 1024);
    vic_u8 ptr = vic_fetch (v, bank, (vic_u16) (screen + 0x3F8 + n));
    vic_u16 data = (vic_u16) (ptr * 64);
    vic_u8 bit = (vic_u8) (1 << n);
    int xexp = (reg (v, VIC_SPRITE_XE) & bit) != 0;
    int yexp = (reg (v, VIC_SPRITE_YE) & bit) != 0;
    int mc = (reg (v, VIC_SPRITE_MC) & bit) != 0;
    int behind = (reg (v, VIC_SPRITE_DP) & bit) != 0;
    int sx = reg (v, (vic_u16) (VIC_M0X + 2 * n))
            | (((reg (v, VIC_SPX8) >> n) & 1) << 8);
    int sy = reg (v, (vic_u16) (VIC_M0X + 2 * n + 1));
    vic_u8 spc = (vic_u8) (reg (v, (vic_u16) (VIC_M0C + n)) & 15);
    int row, col;

    for (row = 0; row < (yexp ? 42 : 21); ++row)
    {
        int dy = sy + row - 50;
        int drow = yexp ? row / 2 : row;
        vic_u32 bits;
        if (dy < 0 || dy >= 200)
            continue;
        bits = ((vic_u32) vic_fetch (v, bank, (vic_u16) (data + drow * 3)) << 16)
             | ((vic_u32) vic_fetch (v, bank, (vic_u16) (data + drow * 3 + 1)) << 8)
             | (vic_u32) vic_fetch (v, bank, (vic_u16) (data + drow * 3 + 2));
        for (col = 0; col < (xexp ? 48 : 24); ++col)
        {
            int dx = sx + col - 24;
            int dcol = xexp ? col / 2 : col;
            vic_u8 c;
            vic_u32 i;
            if (dx < 0 || dx >= 320)
                continue;
            if (mc)
            {
                int val = (int) ((bits >> (22 - 2 * (dcol >> 1))) & 3);
                if (val == 0)
                    continue;
                c = val == 1 ? (vic_u8) (reg (v, VIC_MM0) & 15)
                  : val == 2 ? spc
                  : (vic_u8) (reg (v, VIC_MM1) & 15);
            }
            else
            {
                if (!((bits >> (23 - dcol)) & 1))
                    continue;
                c = spc;
            }
            i = (vic_u32) dy * 320 + (vic_u32) dx;
            if (cover[i])
                *sbcol |= 0;    /* sprite-sprite handled by caller */
            if (g_bg_fore[i])
                sbcol[1] |= bit;
            cover[i] |= bit;
            /* Lower-numbered sprites have priority: only draw if no
             * lower sprite already covers this pixel. */
            if (cover[i] & (bit - 1))
                continue;
            if (behind && g_bg_fore[i])
                continue;
            put_rgb (rgb, i, c);
        }
    }
}

static vic_u8 g_cover[320 * 200];

void vicii_render (vicii_t *v, vic_u8 *rgb)
{
    vic_u32 i;
    vic_u8 col[2];
    vic_u8 en = reg (v, VIC_SPRITE_EN);
    int n;

    col[0] = col[1] = 0;

    if (!(reg (v, VIC_CR1) & VIC_CR1_DEN))
    {
        for (i = 0; i < 320UL * 200UL; ++i)
            put_rgb (rgb, i, reg (v, VIC_BORDER));
        return;
    }

    render_background (v);
    for (i = 0; i < 320UL * 200UL; ++i)
        put_rgb (rgb, i, g_bg_color[i]);

    memset (g_cover, 0, sizeof g_cover);
    for (n = 0; n < 8; ++n)
        if (en & (1 << n))
            draw_sprite (v, rgb, (vic_u8) n, g_cover, col);

    /* sprite-sprite collisions: any pixel covered by 2+ sprites */
    for (i = 0; i < 320UL * 200UL; ++i)
    {
        vic_u8 c = g_cover[i];
        if (c & (c - 1))
            col[0] |= c;
    }
    v->io[VIC_COLLIDES] |= col[0];
    v->io[VIC_COLSBG] |= col[1];
}
