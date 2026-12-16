/*
 *  render64.c - MELEE64 video output (see render64.h).
 *
 *  All memory accesses go through disp_poke/disp_peek (display.h): plain
 *  loads/stores on the C64, the fake VIC-II on the host.
 *
 *  Strict C89.
 */

/* cc65: locals in static memory instead of the C stack (much faster
 * access; nothing in this file is recursive or re-entered) */
#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "render64.h"
#include "display.h"
#include "data/font64.h"
#include "data/gfx64.h"
#include "race64.h"
#include "game64.h"
#include "input64.h"
#include "music64.h"
#ifdef __CC65__
/* math_c64.s puts 1 KB of tables, g_battle (in 1536 bytes) and the
 * fighters' 1 KB velocity table here */
ph_u8 gfx_scratch[1024 + 1536 + 1024];
#endif
#ifdef __CC65__
typedef char r64_chk_b[1536 - (int) sizeof (b64_battle)];
#endif

#if GFX_ASTEROID_FRAMES != B64_ASTEROID_FRAMES
#error "data/gfx64.h asteroid frame count differs from battle64.h"
#endif

#include <string.h>
#include <stddef.h>

#define PF_COLS   32
#define PF_ROWS   25
#define PF_CELLS  (PF_COLS * PF_ROWS)
#define HUD_COL   32

#define DYN_FIRST 96
#define DYN_PER_BUFFER 80

/* sprite blocks (render64.h): slot k's ship at 64 + 16k (race64.c) */
#define SPR_BOOM_BLOCK 96           /* $D800 */
#define SPR_AST_BLOCK  (SPR_BOOM_BLOCK + 9)                    /* $DA40 */
#define SPR_AST_ADDR   (0xC000 + SPR_AST_BLOCK * 64)
#define SPR_AST_FIRST  2            /* hardware sprites 2..6: asteroids   */
#define SPR_AST_MAX    5            /* UQM NUM_ASTEROIDS                   */

#if SPR_AST_ADDR + GFX_ASTEROID_FRAMES * 64 > 0xE000
#error "asteroid sprites overlap the code slots (race64.h)"
#endif

/* each side's sprite block of facing 0 (render_c64.s rk_draw_ships) */
ph_u8 r64_spr_base[2];

/* Soft-sprite state.  Not static: the C64 build's 6502 kernel
 * (render_c64.s) works on the same variables. */
/* C64: the big tables live in RAM outside the program area: under the
 * KERNAL (HIBSS) and in the free low RAM (LOWBSS), see melee64.cfg */
#ifdef __CC65__
#pragma bss-name (push, "HIBSS")
#endif
/* background (stars / planet) per playfield cell (cell = row * 32 + col) */
ph_u8 g_bgchar[PF_CELLS];
/* dynamic char assigned to a cell during the current draw (0 = none) */
ph_u8 g_cellcode[PF_CELLS];
/* cells touched per buffer (restored before that buffer is redrawn):
 * buffer b uses entries b*80 .. b*80+g_ndirty[b]-1; cell index and
 * screen offset of each */
ph_u8 g_dsl[2 * DYN_PER_BUFFER], g_dsh[2 * DYN_PER_BUFFER];  /* screen */
#ifdef __CC65__
#pragma bss-name (pop)
#pragma bss-name (push, "LOWBSS")
#endif
ph_u8 g_bgcol[PF_CELLS];
ph_u8 g_dcl[2 * DYN_PER_BUFFER], g_dch[2 * DYN_PER_BUFFER];  /* cell   */
#ifdef __CC65__
#pragma bss-name (pop)
#endif
ph_u8 g_ndirty[2];

ph_u8  g_hidden;                    /* buffer being drawn: 0 = A, 1 = B */
ph_u16 g_screen;                    /* its address                       */
ph_u8  g_next_code, g_code_end;

/* kernel arguments (defined by render_c64.s on the C64) */
#ifdef __CC65__
extern ph_u8 rk_x, rk_y, rk_n, rk_col;
extern const ph_u8 *rk_mask;
#else
ph_u8 rk_x, rk_y, rk_n, rk_col;
const ph_u8 *rk_mask;
#endif
void rk_plot (void);
void rk_draw_elements (void);
/* for render_c64.s */
const ph_u8 *rk_astmasks = gfx_asteroid_masks;
void rk_restore (void);
void rk_forget (void);
void rk_line (const b64_line *l);
void rk_draw_ships (void);
void rk_hud (ph_u8 side);

static ph_u16 g_row40[PF_ROWS];

/* sprite shadow registers, applied at flip time */
/* (not static: render_c64.s r64_battle_flip reads them) */
ph_u8 g_spr_x[8], g_spr_y[8], g_spr_col[8], g_spr_en, g_spr_msb;

/* HUD cache per buffer: crew, energy, ships, status, type */
ph_u8 g_hud[2][2][5];            /* per buffer, side: crew, energy,
                                 * ships, status, type + 1 shown */
/* bar reciprocals per side: crew, energy (set when the ship type shows) */
ph_u16 g_recip[2][2];

static const char *const g_short_names[B64_NUM_SHIPS] =
{
    "EARTHLNG", "SPATHI", "ARILOU", "YEHAT",
    "SHOFIXTI", "ILWRATH", "MYCON", "UR-QUAN",
    "ANDROSYN", "CHENJESU", "CHMMR", "DRUUGE", "KOHR-AH", "MELNORME",
    "MMRNMHRM", "ORZ", "PKUNK", "SLYLANDR", "SUPOX", "SYREEN",
    "THRADASH", "UMGAH", "UTWIG", "VUX", "ZOQFOTPK"
};

const char *r64_short_name (ph_u8 type)
{
    return g_short_names[type];
}

/* ---------------------------------------------------------------------- */
/*  text                                                                    */
/* ---------------------------------------------------------------------- */

#ifndef __CC65__                        /* C64: render_c64.s */
/* ASCII (host) or cc65's PETSCII string literals (C64: 'A' = $C1) to
 * screen codes of our charset */
static ph_u8 screen_code (char c)
{
    ph_u8 u = (ph_u8) c;
    if (u >= 0xC1 && u <= 0xDA) return (ph_u8) (u - 0xC0);
    if (u >= 64 && u < 96) return (ph_u8) (u - 64);
    if (u >= 97 && u < 123) return (ph_u8) (u - 96);
    if (u >= 32 && u < 64) return u;
    return 32;
}
#endif

#ifdef __CC65__                         /* C64: render_c64.s */
void r64_put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
        ph_u8 color);
void r64_fill_screen (ph_u16 screen, ph_u8 code, ph_u8 color);
#define put_text    r64_put_text
#define fill_screen r64_fill_screen
#else
static void put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
        ph_u8 color)
{
    ph_u16 off = (ph_u16) (cy * 40 + cx);
    while (*s && cx < 40)
    {
        disp_poke ((ph_u16) (screen + off), screen_code (*s));
        disp_poke ((ph_u16) (0xD800 + off), color);
        ++s;
        ++off;
        ++cx;
    }
}
#endif

#ifndef __CC65__                        /* C64: render_c64.s */
void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color)
{
    put_text (R64_SCREEN_A, cx, cy, s, color);
}
#endif

void r64_print_centered (ph_u8 cy, const char *s, ph_u8 color)
{
    ph_u8 n = (ph_u8) strlen (s);
    r64_print ((ph_u8) ((40 - n) >> 1), cy, s, color);
}

#ifndef __CC65__                        /* C64: render_c64.s */
/* decimal without division (cc65's 16-bit divide is slow) */
static const ph_u16 g_pow10[5] = { 10000, 1000, 100, 10, 1 };

static void num_to_str (char *buf, ph_u16 n, ph_u8 width)
{
    char tmp[5];
    ph_u8 i = 0, j = 0, k;
    for (k = 0; k < 5; ++k)
    {
        ph_u16 p = g_pow10[k];
        char dgt = '0';
        while (n >= p)
        {
            n = (ph_u16) (n - p);
            ++dgt;
        }
        if (dgt != '0' || i || k == 4)
            tmp[i++] = dgt;             /* most significant first */
    }
    while ((ph_u8) (i + j) < width)
        buf[j++] = ' ';
    for (k = 0; k < i; ++k)
        buf[j++] = tmp[k];
    buf[j] = 0;
}

void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 width, ph_u8 color)
{
    char buf[8];
    num_to_str (buf, n, width);
    r64_print (cx, cy, buf, color);
}
#endif

#ifndef __CC65__
static void fill_screen (ph_u16 screen, ph_u8 code, ph_u8 color)
{
    ph_u16 i;
    for (i = 0; i < 1000; ++i)
    {
        disp_poke ((ph_u16) (screen + i), code);
        disp_poke ((ph_u16) (0xD800 + i), color);
    }
}
#endif

void r64_clear (void)
{
    fill_screen (R64_SCREEN_A, 32, C_WHITE);
}

/* ---------------------------------------------------------------------- */
/*  setup                                                                   */
/* ---------------------------------------------------------------------- */

void r64_init (void)
{
    ph_u16 i;
    ph_u8 r;

    for (r = 0; r < PF_ROWS; ++r)
    {
        g_row40[r] = (ph_u16) (r * 40);
    }

    disp_poke (0xD011, 0x0B);                 /* blank while setting up */
    /* CIA #2 port A: bits 0-1 select the VIC bank, %00 = bank 3 */
    disp_poke (0xDD02, (ph_u8) (disp_peek (0xDD02) | 0x03));
    disp_poke (0xDD00, (ph_u8) (disp_peek (0xDD00) & 0xFC));
    disp_poke (0xD020, C_BLACK);
    disp_poke (0xD021, C_BLACK);
    disp_poke (0xD016, 0xC8);                 /* hires, 40 columns */
    disp_poke (0xD015, 0);                    /* sprites off */
    disp_poke (0xD017, 0);
    disp_poke (0xD01B, 0);
    disp_poke (0xD01C, 0);
    disp_poke (0xD01D, 0);

    for (i = 0; i < FONT64_NUM * 8; ++i)
        disp_poke ((ph_u16) (R64_CHARSET + i), font64[i]);
    for (; i < 2048; ++i)
        disp_poke ((ph_u16) (R64_CHARSET + i), 0);

    /* explosion frames, resident in bank-3 RAM under the I/O area; the
     * two ships in play come from disk (race64.c, r64_load_ship) */
    r64_unpack (gfx_boom_z, (ph_u16) (SPR_BOOM_BLOCK * 64 + 0xC000),
            GFX_SPRITES_SIZE);
    race_loader = r64_load_ship;

    /* asteroid sprites: the 8x8 masks in the top-left corner of a 24x21
     * sprite (RAM under the I/O area) */
    {
        ph_u8 f, r;
        disp_ram_begin ();
        for (f = 0; f < GFX_ASTEROID_FRAMES; ++f)
            for (r = 0; r < 63; ++r)
                disp_poke ((ph_u16) (SPR_AST_ADDR + f * 64 + r),
                        (ph_u8) (r % 3 == 0 && r / 3 < 8
                            ? gfx_asteroid_masks[f * 8 + r / 3] : 0));
        disp_ram_end ();
    }

    r64_text_mode ();
}

/* ---------------------------------------------------------------------- */
/*  loading a ship (race64.c race_loader)                                   */
/* ---------------------------------------------------------------------- */

/* the disk: every C64 build (each ship's code and sprites are there) */
#ifdef __CC65__
#define R64_DISK
#endif

#ifdef R64_DISK
static void load_screen (const char *line, ph_u8 color)
{
    r64_text_mode ();
    r64_print_centered (11, line, color);
}

ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);   /* disk_c64.s */
/* the slots' digitized sounds (digi_c64.s, tools/mkdigi.py) */
#define DIGI_BUF 1536
extern ph_u8 g_digi[2 * DIGI_BUF];

/* the ship's picture on the loading screen (tools/mkpic.py, data/pics/
 * pNN, loaded into the code slot): multicolour characters 96-255 (the
 * battle renders into them anew after a load: battle_screen), centred
 * in rows PIC_TOP.. PIC_TOP + 12 (pic_c64.s); text there must be in
 * colours 0-7 (hires) */
#define PIC_TOP 2
#define PIC_TEXT R64_LOAD_TEXT_ROW
void __fastcall__ show_picture (const ph_u8 *p);   /* pic_c64.s */
/* its description from row PIC_DESC (pic_c64.s) */
#define PIC_DESC (PIC_TEXT + 4)
/* a colour for text beside the picture: 0-7 (8-15 are multicolour) */
static const ph_u8 hires_col[16] = {
    C_BLACK, C_WHITE, C_RED, C_CYAN, C_PURPLE, C_GREEN, C_BLUE, C_YELLOW,
    C_YELLOW, C_RED, C_RED, C_WHITE, C_WHITE, C_GREEN, C_CYAN, C_WHITE
};

/* load a file, asking for the disk until it works */
static void load_file (const char *name, ph_u16 addr)
{
    while (disk_load (name, addr) != 0)
    {
        load_screen ("DISK ERROR: INSERT THE MELEE64 DISK", C_LTRED);
        r64_print_centered (13, "AND PRESS FIRE", C_GREY);
        while (!((in_joy (1) | in_joy (2)) & IN_FIRE))
            ;
        while ((in_joy (1) | in_joy (2)) & IN_FIRE)
            ;
        load_screen ("LOADING", C_GREY);
    }
#ifdef MELEE64_PERF
    perf_clock ();                  /* (the KERNAL used CIA #1) */
#endif
}
#endif
#ifndef __CC65__
#include <stdio.h>
#endif

/* the ship's sprites, s<type>.spr, packed (tools/mkgfx.py), into
 * $D000 + slot * $400, and its race code: C64 R<type>A / R<type>B
 * into the slot, host: the second form's frames there */
void r64_load_ship (ph_u8 slot, ph_u8 type)
{
    ph_u16 base = slot ? RACE_SLOT1 : RACE_SLOT0;
    char name[6];
    name[0] = 's';         /* PETSCII $53: "S" on the C64 */
    name[1] = (char) ('0' + type / 10);
    name[2] = (char) ('0' + type % 10);
    name[3] = 0;
#ifdef __CC65__
#ifdef R64_DISK
    /* the loading screen, then the battle screen again (race_loaded) */
    plat_flip_wait ();              /* no battle frame waiting to show */
    mus_wait ();                    /* the ditty ends first: the loader
                                     * stops the IRQ, the slot is reused */
    mus_pause (1);
    r64_text_mode ();
    r64_print_centered (PIC_TEXT, "LOADING", C_WHITE);
    r64_print_centered (PIC_TEXT + 2, g_short_names[type],
            hires_col[gfx_ship_colour[type]]);
    race_loaded = 1;
    /* its picture, shown while the rest loads; the packed sprites go
     * through the slot too, before its code */
#if !defined(MELEE64_RCHK) && !defined(MELEE64_NOPIC)
                                    /* (no room in the render check and
                                     * tools/raceprof.sh) */
    name[0] = 'p';
    load_file (name, base);
    show_picture ((const ph_u8 *) base);
    name[0] = 's';
#endif
    load_file (name, base);
    r64_unpack ((const ph_u8 *) base, (ph_u16) (0xD000 + slot * 0x400), 1024);
    {
        ph_u8 *dg = slot ? g_digi + DIGI_BUF : g_digi;
        name[0] = 'r';
        name[3] = (char) (slot ? 'b' : 'a');
        name[4] = 0;
        load_file (name, 0);
        name[0] = 'd';              /* its sounds (digi_c64.s) */
        name[3] = 0;
        load_file (name, (ph_u16) dg);
        if (*dg & 0x80)
        {                           /* and more, after its code */
            name[0] = 'e';
            load_file (name, base + RACE_TAIL_OFFSET);
        }
    }
    mus_pause (0);
#endif
#else
    {
        static ph_u8 buf[1200];
        char path[32];
        FILE *f;
        size_t n;
        sprintf (path, "data/ships/s%02u.spr", (unsigned) type);
        f = fopen (path, "rb");
        if (f == NULL)
            return;
        n = fread (buf, 1, sizeof buf, f);
        fclose (f);
        if (n > 2)
            r64_unpack (buf + 2, (ph_u16) (0xD000 + slot * 0x400), 1024);
        if (race_ops_of (type)->alt != NULL)
        {
            const ph_u8 *a = race_ops_of (type)->alt;
            ph_u16 i;
            for (i = 0; i < 1024; ++i)
                disp_poke ((ph_u16) (base + RACE_ALT_OFFSET + i), a[i]);
        }
        /* the battle screen is drawn again as after the C64's loading
         * screen: that also resets the soft sprites' cells and the
         * status panel, so the host draws byte for byte like the C64
         * (make vice-rchk) */
        race_loaded = 1;
    }
#endif
    (void) base;
    (void) name;
}

/* zero-RLE unpack (tools/mkgfx.py rle0) of n bytes to VIC bank 3 RAM */
void r64_unpack (const ph_u8 *z, ph_u16 dst, ph_u16 n)
{
    ph_u16 end = (ph_u16) (dst + n);
    disp_ram_begin ();
    while (dst != end)
    {
        ph_u8 v = *z++;
        if (v)
            disp_poke (dst++, v);
        else
        {
            ph_u8 k = *z++;
            do
                disp_poke (dst++, 0);
            while (--k);
        }
    }
    disp_ram_end ();
}

void r64_text_mode (void)
{
    disp_poke (0xD015, 0);
    disp_poke (0xD016, 0xC8);                 /* hires (a picture: mc) */
    disp_poke (0xD018, 0x02);                 /* screen A, charset $C800 */
    r64_clear ();
    disp_poke (0xD011, 0x1B);
}

/* ---------------------------------------------------------------------- */
/*  battle: soft sprites                                                    */
/* ---------------------------------------------------------------------- */

#ifndef __CC65__
/* C reference of the kernel (host build); keep in step with render_c64.s */

static void or_cell (ph_u8 cx, ph_u8 cy, ph_u8 line, ph_u8 bits)
{
    ph_u16 cell = (ph_u16) (cy * PF_COLS + cx);
    ph_u8 code = g_cellcode[cell];
    ph_u16 g;
    if (code == 0)
    {
        ph_u16 src, off;
        ph_u8 k, base = (ph_u8) (g_hidden ? DYN_PER_BUFFER : 0);
        if (g_next_code >= g_code_end
                || g_ndirty[g_hidden] >= DYN_PER_BUFFER)
            return;                         /* out of dynamic chars */
        {
            ph_u8 d = (ph_u8) (base + g_ndirty[g_hidden]);
            ph_u16 so = (ph_u16) (g_row40[cy] + cx);
            g_dcl[d] = (ph_u8) cell;
            g_dch[d] = (ph_u8) (cell >> 8);
            g_dsl[d] = (ph_u8) so;
            g_dsh[d] = (ph_u8) (so >> 8);
        }
        ++g_ndirty[g_hidden];
        code = g_next_code++;
        g_cellcode[cell] = code;
        src = (ph_u16) (R64_CHARSET + (ph_u16) g_bgchar[cell] * 8);
        g = (ph_u16) (R64_CHARSET + (ph_u16) code * 8);
        for (k = 0; k < 8; ++k)
            disp_poke ((ph_u16) (g + k), disp_peek ((ph_u16) (src + k)));
        off = g_row40[cy] + cx;
        disp_poke ((ph_u16) (g_screen + off), code);
        disp_poke ((ph_u16) (0xD800 + off), rk_col);
    }
    g = (ph_u16) (R64_CHARSET + (ph_u16) code * 8 + line);
    disp_poke (g, (ph_u8) (disp_peek (g) | bits));
}

void rk_plot (void)
{
    /* per character row (segment): the left cell's rows, then the right
     * cell's (the order the dynamic chars are taken in) */
    ph_u8 shift = (ph_u8) (rk_x & 7);
    ph_u8 cx = (ph_u8) (rk_x >> 3);
    ph_u8 cx2 = (ph_u8) ((cx + 1) & (PF_COLS - 1));
    ph_u8 r = 0, y = rk_y, k, cnt, cy, line;
    while (r < rk_n)
    {
        if (y >= B64_ARENA_H)       /* 200 = 25 * 8: only here */
            y = (ph_u8) (y - B64_ARENA_H);
        cy = (ph_u8) (y >> 3);
        line = (ph_u8) (y & 7);
        cnt = (ph_u8) (8 - line);
        if (cnt > rk_n - r)
            cnt = (ph_u8) (rk_n - r);
        for (k = 0; k < cnt; ++k)
        {
            ph_u8 left = (ph_u8) (rk_mask[r + k] >> shift);
            if (left)
                or_cell (cx, cy, (ph_u8) (line + k), left);
        }
        if (shift)
            for (k = 0; k < cnt; ++k)
            {
                ph_u8 right = (ph_u8) (rk_mask[r + k] << (8 - shift));
                if (right)
                    or_cell (cx2, cy, (ph_u8) (line + k), right);
            }
        r = (ph_u8) (r + cnt);
        y = (ph_u8) (y + cnt);
    }
}

void rk_restore (void)
{
    ph_u8 i, base = (ph_u8) (g_hidden ? DYN_PER_BUFFER : 0);
    for (i = 0; i < g_ndirty[g_hidden]; ++i)
    {
        ph_u16 cell = (ph_u16) (g_dcl[base + i] | (g_dch[base + i] << 8));
        ph_u16 off = (ph_u16) (g_dsl[base + i] | (g_dsh[base + i] << 8));
        disp_poke ((ph_u16) (g_screen + off), g_bgchar[cell]);
        disp_poke ((ph_u16) (0xD800 + off), g_bgcol[cell]);
    }
    g_ndirty[g_hidden] = 0;
}

void rk_forget (void)
{
    ph_u8 i, base = (ph_u8) (g_hidden ? DYN_PER_BUFFER : 0);
    for (i = 0; i < g_ndirty[g_hidden]; ++i)
        g_cellcode[g_dcl[base + i] | (g_dch[base + i] << 8)] = 0;
}
#endif

#ifndef __CC65__                    /* C64: render_c64.s */
static void plot_mask (ph_u8 px, ph_u8 py, const ph_u8 *mask, ph_u8 n,
        ph_u8 color)
{
    rk_x = px;
    rk_y = py;
    rk_mask = mask;
    rk_n = n;
    rk_col = color;
    rk_plot ();
}

static const ph_u8 g_pixel[1] = { 0x80 };
static const ph_u8 m_dot[2]     = { 0xC0, 0xC0 };
static const ph_u8 m_big[3]     = { 0x40, 0xE0, 0x40 };
static const ph_u8 m_plasma[4]  = { 0x60, 0xF0, 0xF0, 0x60 };
static const ph_u8 m_fighter[3] = { 0xA0, 0x40, 0xA0 };
static const ph_u8 m_blast[4]   = { 0x90, 0x60, 0x60, 0x90 };

static ph_u8 wrap_y (ph_i16 y)
{
    if (y < 0) y = (ph_i16) (y + B64_ARENA_H);
    if (y >= B64_ARENA_H) y = (ph_i16) (y - B64_ARENA_H);
    return (ph_u8) y;
}
#endif

#ifndef __CC65__
static void draw_element (const b64_element *e)
{
    const ph_u8 *m;
    ph_u8 n, off;
    switch (e->shape)
    {
    case SH_SMALL:   m = g_pixel;   n = 1; off = 0; break;
    case SH_DOT:     m = m_dot;     n = 2; off = 1; break;
    case SH_BIG:     m = m_big;     n = 3; off = 1; break;
    case SH_PLASMA:  m = m_plasma;  n = 4; off = 2; break;
    case SH_FIGHTER: m = m_fighter; n = 3; off = 1; break;
    case SH_BLAST:   m = m_blast;   n = 4; off = 2; break;
    case SH_ASTEROID:
        /* aux counts 0 .. 2 * GFX_ASTEROID_FRAMES - 1 (battle64.c) */
        m = &gfx_asteroid_masks[(ph_u16) (e->aux & 0xFE) << 2];
        n = 8; off = 3;
        break;
    default:
        return;
    }
    plot_mask ((ph_u8) (e->px - off), wrap_y ((ph_i16) e->py - off), m, n,
            e->color);
}
#endif

#ifndef __CC65__
/* C reference of render_c64.s rk_draw_elements (host build) */
void rk_draw_elements (void)
{
    const b64_element *e, *end = g_battle.el + B64_MAX_ELEMENTS;
    ph_u8 slot = SPR_AST_FIRST;
    for (e = g_battle.el; e != end; ++e)
    {
        if (e->type > EL_ASTEROID)
            draw_element (e);
        else if (e->type == EL_ASTEROID && slot < SPR_AST_FIRST + SPR_AST_MAX)
        {
            /* hardware sprite: the 8x8 mask at the sprite's top-left,
             * centre - 3 px.  Unlike the soft sprites it doesn't wrap
             * around the arena edges. */
            ph_u16 x = (ph_u16) (e->px + 21);
            disp_poke ((ph_u16) (g_screen + 0x3F8 + slot),
                    (ph_u8) (SPR_AST_BLOCK + (e->aux >> 1)));
            g_spr_x[slot] = (ph_u8) x;
            if (x & 0x100)
                g_spr_msb |= (ph_u8) (1 << slot);
            g_spr_y[slot] = (ph_u8) (e->py + 47);
            g_spr_col[slot] = e->color;
            g_spr_en |= (ph_u8) (1 << slot);
            ++slot;
        }
    }
}
#endif

#ifndef __CC65__                    /* C64: rk_line in render_c64.s */
void rk_line (const b64_line *l)
{
    ph_i16 dx = (ph_s8) (ph_u8) (l->x1 - l->x0);   /* 256-wrap */
    ph_i16 dy = (ph_i16) l->y1 - (ph_i16) l->y0;
    ph_i16 sx, sy, err, n;
    ph_u8 x = l->x0;
    ph_i16 y = l->y0;
    if (dy > 100) dy = (ph_i16) (dy - 200);
    else if (dy < -100) dy = (ph_i16) (dy + 200);
    sx = dx < 0 ? -1 : 1;
    sy = dy < 0 ? -1 : 1;
    if (dx < 0) dx = (ph_i16) -dx;
    if (dy < 0) dy = (ph_i16) -dy;
    if (dx >= dy)
    {
        err = (ph_i16) (dx >> 1);
        for (n = 0; n <= dx; ++n)
        {
            plot_mask (x, wrap_y (y), g_pixel, 1, l->color);
            x = (ph_u8) (x + sx);
            err = (ph_i16) (err - dy);
            if (err < 0) { y = (ph_i16) (y + sy); err = (ph_i16) (err + dx); }
        }
    }
    else
    {
        err = (ph_i16) (dy >> 1);
        for (n = 0; n <= dy; ++n)
        {
            plot_mask (x, wrap_y (y), g_pixel, 1, l->color);
            y = (ph_i16) (y + sy);
            err = (ph_i16) (err - dx);
            if (err < 0) { x = (ph_u8) (x + sx); err = (ph_i16) (err + dy); }
        }
    }
}
#endif

/* ---------------------------------------------------------------------- */
/*  battle: HUD                                                             */
/* ---------------------------------------------------------------------- */

/* bar of 64 px: fill = v * 64 / max, as v * (8192 / max) >> 7 with the
 * reciprocal computed once per ship (no division per update) */
static ph_u16 bar_recip (ph_u8 max)
{
    return max ? (ph_u16) (8192u / max) : 0;
}

/* one HUD field: the number v (0..99) right-aligned at row, column
 * HUD_COL + 6, and if recip != 0 a bar of 64 px * v / max in row + 1
 * (recip = 8192 / max).  Colours are set once (hud_static): colour RAM is
 * shared by both screen buffers.  C64: render_c64.s */
void hud_field (void);
#ifdef __CC65__
extern ph_u8 hf_row, hf_v;
extern ph_u16 hf_recip;
#else
ph_u8 hf_row, hf_v;
ph_u16 hf_recip;

void hud_field (void)
{
    ph_u16 a = (ph_u16) (g_screen + g_row40[hf_row] + HUD_COL);
    ph_u8 v = hf_v, tens = 0, i, fill;
    while (v >= 10)
    {
        v = (ph_u8) (v - 10);
        ++tens;
    }
    disp_poke ((ph_u16) (a + 6), (ph_u8) (tens ? '0' + tens : ' '));
    disp_poke ((ph_u16) (a + 7), (ph_u8) ('0' + v));
    if (hf_recip == 0)
        return;
    fill = (ph_u8) (((ph_u16) (hf_v * hf_recip) + 127u) >> 7);
    a = (ph_u16) (a + 40);
    for (i = 0; i < 8; ++i)
    {
        if (fill >= 8)
        {
            disp_poke ((ph_u16) (a + i), CH_BAR0 + 8);
            fill = (ph_u8) (fill - 8);
        }
        else
        {
            disp_poke ((ph_u16) (a + i), (ph_u8) (CH_BAR0 + fill));
            fill = 0;
        }
    }
}
#endif

/* status panel of one side: the rare parts in C (a new ship: name and bar
 * scales; the status word), the per-step checks and fields in
 * rk_hud (C64: render_c64.s) */
void hud_newship (ph_u8 side)
{
    const b64_ship *s = B64_SHIP (&g_battle, side);
    ph_u8 *c = g_hud[g_hidden][side];
    ph_u8 r0 = (ph_u8) (side ? 13 : 1);
    c[4] = (ph_u8) (s->type + 1);
    put_text (g_screen, HUD_COL, r0, "        ", C_WHITE);
    put_text (g_screen, HUD_COL, r0, g_short_names[s->type],
            gfx_ship_colour[s->type]);
    c[0] = c[1] = c[2] = c[3] = 0xFF;
    g_recip[side][0] = bar_recip (s->d->max_crew);
    g_recip[side][1] = bar_recip (s->d->max_energy);
}

void hud_status (ph_u8 side)            /* g_hud[..][side][3] is set */
{
    static const char *const words[] =
    { "        ", "SHIELD  ", "CLOAKED ", "HYPER   ",
      "GLORY 1 ", "GLORY 2 ", "GLORY!! " };
    ph_u8 status = g_hud[g_hidden][side][3];
    put_text (g_screen, HUD_COL, (ph_u8) ((side ? 13 : 1) + 8),
            words[status < 7 ? status : 0], C_YELLOW);
}

#ifdef __CC65__
typedef char r64_chk_ship_crew[1 / !(offsetof (b64_ship, crew) - 5)];
typedef char r64_chk_ship_glory[1 / !(offsetof (b64_ship, glory) - 17)];
typedef char r64_chk_ship_cloak[1 / !(offsetof (b64_ship, cloaked) - 16)];
typedef char r64_chk_ship_fc[1 / !(offsetof (b64_ship, fleet_count) - 28)];
typedef char r64_chk_ship_fn[1 / !(offsetof (b64_ship, fleet_next) - 29)];
#else
void rk_hud (ph_u8 side)
{
    const b64_battle *b = &g_battle;
    ph_u8 *c = g_hud[g_hidden][side];
    const b64_ship *s = B64_SHIP (b, side);
    ph_u8 r0 = (ph_u8) (side ? 13 : 1);
    ph_u8 status, ships;
    if (s->d == NULL)
        return;
    if (c[4] != s->type + 1)
        hud_newship (side);
    if (c[0] != s->crew)
    {
        c[0] = hf_v = s->crew;
        hf_row = (ph_u8) (r0 + 2);
        hf_recip = g_recip[side][0];
        hud_field ();
    }
    if (c[1] != s->energy)
    {
        c[1] = hf_v = s->energy;
        hf_row = (ph_u8) (r0 + 4);
        hf_recip = g_recip[side][1];
        hud_field ();
    }
    /* the fleet count only changes when a ship is lost or enters */
    if ((b->frame & 7) == 0 || c[2] == 0xFF)
    {
        ships = (ph_u8) b64_ships_remaining (b, side);
        if (c[2] != ships)
        {
            c[2] = hf_v = ships;
            hf_row = (ph_u8) (r0 + 6);
            hf_recip = 0;
            hud_field ();
        }
    }
    status = s->shield ? 1 : s->cloaked ? 2 : s->hyper ? 3
            : s->glory ? (ph_u8) (3 + s->glory) : 0;
    if (c[3] != status)
    {
        c[3] = status;
        hud_status (side);
    }
}
#endif

static void hud_static (ph_u16 screen)
{
    ph_u8 side;
    for (side = 0; side < 2; ++side)
    {
        ph_u8 r0 = (ph_u8) (side ? 13 : 1);
        put_text (screen, HUD_COL, (ph_u8) (r0 - 1), side ? "-- P2 --" : "-- P1 --",
                C_GREY);
        put_text (screen, HUD_COL, (ph_u8) (r0 + 2), "CREW", C_GREY);
        put_text (screen, HUD_COL, (ph_u8) (r0 + 4), "BATT", C_GREY);
        put_text (screen, HUD_COL, (ph_u8) (r0 + 6), "SHIPS", C_GREY);
        {
            /* field colours (colour RAM, shared by both buffers) */
            static const ph_u8 rows[5] = { 2, 3, 4, 5, 6 };
            static const ph_u8 cols[5] = { C_LTGREEN, C_GREEN, C_LTRED,
                                           C_RED, C_WHITE };
            ph_u8 k, i;
            for (k = 0; k < 5; ++k)
                for (i = (ph_u8) ((k & 1) ? 0 : 6); i < 8; ++i)
                    disp_poke ((ph_u16) (0xD800 + g_row40[r0 + rows[k]]
                            + HUD_COL + i), cols[k]);
        }
    }
}

/* ---------------------------------------------------------------------- */
/*  battle: frame                                                           */
/* ---------------------------------------------------------------------- */

/* the battle's background seed: the screen is drawn again after a ship
 * was loaded (race_loaded), with the same stars */
static ph_u16 g_bg_seed;
static void battle_screen (const b64_battle *b);

void r64_battle_begin (const b64_battle *b)
{
    g_bg_seed = (ph_u16) (b->seed | 1);
    battle_screen (b);
}

static void battle_screen (const b64_battle *b)
{
    ph_u16 seed = g_bg_seed, i;
    ph_u8 k;

    race_loaded = 0;
    disp_poke (0xD011, 0x0B);                 /* blank during setup */
    disp_poke (0xD015, 0);
    disp_poke (0xD016, 0xC8);
    /* the characters after the font: a loading screen's picture used
     * them (show_picture); the same in every build (make vice-rchk) */
#ifdef __CC65__
    memset ((void *) (R64_CHARSET + FONT64_NUM * 8), 0, 2048 - FONT64_NUM * 8);
#else
    for (i = R64_CHARSET + FONT64_NUM * 8; i < R64_CHARSET + 2048; ++i)
        disp_poke (i, 0);
#endif

    /* starfield (deterministic per battle), planet in the middle */
    memset (g_bgchar, 32, sizeof g_bgchar);
    memset (g_bgcol, C_BLACK, sizeof g_bgcol);
    memset (g_cellcode, 0, sizeof g_cellcode);
    for (k = 0; k < 70; ++k)
    {
        ph_u16 cell;
        seed ^= (ph_u16) (seed << 7);
        seed ^= (ph_u16) (seed >> 9);
        seed ^= (ph_u16) (seed << 8);
        cell = (ph_u16) (seed % PF_CELLS);
        g_bgchar[cell] = (ph_u8) (CH_STAR0 + (seed >> 12) % 4);
        g_bgcol[cell] = (ph_u8) ((seed & 0x0300) == 0 ? C_WHITE
                : (seed & 0x0300) == 0x100 ? C_GREY
                : (seed & 0x0300) == 0x200 ? C_DGREY : C_LTBLUE);
    }
    {
        const b64_element *p = B64_EL (b, b->planet);
        ph_u8 cx = (ph_u8) ((p->px >> 3) - 1), cy = (ph_u8) ((p->py >> 3) - 1);
        ph_u16 c0 = (ph_u16) (cy * PF_COLS + cx);
        g_bgchar[c0] = CH_PLANET;
        g_bgchar[c0 + 1] = CH_PLANET + 1;
        g_bgchar[c0 + PF_COLS] = CH_PLANET + 2;
        g_bgchar[c0 + PF_COLS + 1] = CH_PLANET + 3;
        g_bgcol[c0] = g_bgcol[c0 + 1] = C_LTRED;
        g_bgcol[c0 + PF_COLS] = g_bgcol[c0 + PF_COLS + 1] = C_LTRED;
    }

    fill_screen (R64_SCREEN_A, 32, C_BLACK);
    fill_screen (R64_SCREEN_B, 32, C_BLACK);
    for (k = 0; k < 8; ++k)                 /* no stale sprite pointers */
    {
        disp_poke ((ph_u16) (R64_SCREEN_A + 0x3F8 + k), 0);
        disp_poke ((ph_u16) (R64_SCREEN_B + 0x3F8 + k), 0);
    }
    for (i = 0; i < PF_CELLS; ++i)
    {
        ph_u16 off = (ph_u16) (g_row40[i >> 5] + (i & 31));
        disp_poke ((ph_u16) (R64_SCREEN_A + off), g_bgchar[i]);
        disp_poke ((ph_u16) (R64_SCREEN_B + off), g_bgchar[i]);
        disp_poke ((ph_u16) (0xD800 + off), g_bgcol[i]);
    }
    hud_static (R64_SCREEN_A);
    hud_static (R64_SCREEN_B);

    memset (g_hud, 0xFF, sizeof g_hud);
    g_ndirty[0] = g_ndirty[1] = 0;
    g_spr_en = 0;

    disp_poke (0xD01C, 0);                    /* hires sprites */
    disp_poke (0xD017, 0);
    disp_poke (0xD01D, 0);
    disp_poke (0xD01B, 0);                    /* sprites in front */
    g_hidden = 1;                             /* show A, draw into B */
    disp_poke (0xD018, 0x02);
    disp_poke (0xD011, 0x1B);
}

/* the ships as hardware sprites 0 and 1.  C64: render_c64.s */
#ifdef __CC65__
const ph_u8 *const rk_ship_colour = gfx_ship_colour;
typedef char r64_chk_ship0[1 / !(offsetof (b64_battle, ship) - 1344)];
typedef char r64_chk_ship_sz[1 / !(sizeof (b64_ship) - 30)];
typedef char r64_chk_ship_boom[1 / !(offsetof (b64_ship, boom) - 19)];
typedef char r64_chk_ship_shield[1 / !(offsetof (b64_ship, shield) - 15)];
typedef char r64_chk_ship_hyper[1 / !(offsetof (b64_ship, hyper) - 18)];
typedef char r64_chk_ship_facing[1 / !(offsetof (b64_ship, facing) - 7)];
typedef char r64_chk_frame[1 / !(offsetof (b64_battle, frame) - 1438)];
#else
void rk_draw_ships (void)
{
    const b64_battle *b = &g_battle;
    ph_u8 k;
    for (k = 0; k < 2; ++k)
    {
        const b64_ship *s = B64_SHIP (b, k);
        const b64_element *e;
        ph_u16 x;
        ph_u8 ptr, col;
        if (!s->active || s->hyper)
            continue;
        e = B64_EL (b, s->elem);
        if (s->boom)
        {
            ptr = (ph_u8) (SPR_BOOM_BLOCK + (18 - s->boom) / 2);
            col = (ph_u8) ((s->boom & 2) ? C_YELLOW : C_ORANGE);
        }
        else
        {
            ptr = (ph_u8) (r64_spr_base[k] + s->facing);
            col = gfx_ship_colour[s->type];
            if (k == 1 && B64_SHIP (b, 0)->active && B64_SHIP (b, 0)->type == s->type)
                col = C_LTBLUE;             /* tell mirror matches apart */
            if (s->shield)
                col = (ph_u8) ((b->frame & 1) ? C_WHITE : C_YELLOW);
            else if (s->cloaked)
                col = C_BLACK;              /* a black shape: hides stars */
        }
        disp_poke ((ph_u16) (g_screen + 0x3F8 + k), ptr);
        x = (ph_u16) (e->px + 12);
        g_spr_x[k] = (ph_u8) x;
        if (x & 0x100)
            g_spr_msb |= (ph_u8) (1 << k);
        g_spr_y[k] = (ph_u8) (e->py + 40);
        g_spr_col[k] = col;
        g_spr_en |= (ph_u8) (1 << k);
    }

}
#endif

#ifdef __CC65__                         /* render_c64.s */
typedef char r64_chk_line[1 / !(offsetof (b64_battle, line) - 0x57C)];
typedef char r64_chk_nline[1 / !(offsetof (b64_battle, num_lines) - 0x59A)];
typedef char r64_chk_px[1 / !(offsetof (b64_element, px) - 13)];
typedef char r64_chk_lsz[1 / !(sizeof (b64_line) - 5)];
#else
ph_i16 race_ldx, race_ldy;

void race_plot (ph_u8 x, ph_i16 y, const ph_u8 *mask, ph_u8 n,
        ph_u8 color)
{
    y = (ph_i16) (y - (n >> 1));
    if (y < 0)
        y = (ph_i16) (y + B64_ARENA_H);
    else if (y >= B64_ARENA_H)
        y = (ph_i16) (y - B64_ARENA_H);
    plot_mask ((ph_u8) (x - (n >> 1)), (ph_u8) y, mask, n, color);
}

const b64_line *race_line_from (const b64_element *e, ph_u8 color)
{
    const b64_line *l = g_battle.line;
    ph_u8 i;
    ph_i16 d;
    for (i = 0; i < g_battle.num_lines; ++i, ++l)
        if (l->color == color && l->x0 == e->px && l->y0 == e->py)
        {
            race_ldx = (signed char) (ph_u8) (l->x1 - l->x0);
            d = (ph_i16) (l->y1 - l->y0);
            if (d > B64_ARENA_H / 2)
                d = (ph_i16) (d - B64_ARENA_H);
            else if (d < -(B64_ARENA_H / 2))
                d = (ph_i16) (d + B64_ARENA_H);
            race_ldy = d;
            return l;
        }
    return NULL;
}
#endif

/* the races' draw hooks (race64.h), after the lines */
void race_draw (void)
{
    ph_u8 side;
    for (side = 0; side < 2; ++side)
    {
        const b64_race_ops *o = g_race_ops[side];
        if (o != NULL && o->draw != NULL)
            o->draw (side);
    }
}

void r64_battle_draw (const b64_battle *b)
{
    ph_u8 i;

    if (race_loaded)                /* a ship was loaded: all again */
        battle_screen (b);
    r64_spr_base[0] = race_sprite_block (0);
    r64_spr_base[1] = race_sprite_block (1);

    g_screen = g_hidden ? R64_SCREEN_B : R64_SCREEN_A;
    g_next_code = (ph_u8) (DYN_FIRST + (g_hidden ? DYN_PER_BUFFER : 0));
    g_code_end = (ph_u8) (g_next_code + (DYN_PER_BUFFER - 1));

    /* 1. restore the cells this buffer used two frames ago */
    rk_restore ();

    /* 2. soft sprites, and the asteroids as hardware sprites 2..6
     * (the ships, 0 and 1, are added below) */
    g_spr_en = 0;
    g_spr_msb = 0;
    {
        (void) b;                   /* rk_draw_elements draws g_battle */
        rk_draw_elements ();
    }
    for (i = 0; i < b->num_lines; ++i)
        rk_line (&b->line[i]);
    race_draw ();                   /* the races' extra drawing */

    /* forget this frame's cell->code mapping (keep the dirty list) */
    rk_forget ();

    /* 3. ships: hardware sprites 0 and 1 */
    rk_draw_ships ();

    /* 4. status panel: one side per step (side 0 on two steps, one per
     * screen buffer, then side 1), so it lags by 3 steps at most (120 ms)
     * and the cost is the same every step */
    rk_hud ((ph_u8) ((b->frame >> 1) & 1));
}

#ifndef __CC65__                    /* C64: render_c64.s */
void r64_battle_flip (void)
{
    ph_u8 k;
    disp_poke (0xD018, g_hidden ? 0x12 : 0x02);
    for (k = 0; k < SPR_AST_FIRST + SPR_AST_MAX; ++k)
    {
        disp_poke ((ph_u16) (0xD000 + 2 * k), g_spr_x[k]);
        disp_poke ((ph_u16) (0xD001 + 2 * k), g_spr_y[k]);
        disp_poke ((ph_u16) (0xD027 + k), g_spr_col[k]);
    }
    disp_poke (0xD010, g_spr_msb);
    disp_poke (0xD015, g_spr_en);
    g_hidden ^= 1;
}
#endif

void r64_battle_end (void)
{
    disp_poke (0xD015, 0);
    r64_text_mode ();
}
