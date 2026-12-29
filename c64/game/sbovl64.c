/*
 *  sbovl64.c - the starbase's overlay of the COMM program (the file "sb"
 *  in COMM_SLOT, built by tools/mkcomm.py --sb): the outfit's and the
 *  shipyard's screens (outfit.c DoOutfit, DoInstallModule,
 *  ChangeFuelQuantity; shipyard.c DoShipyard, DoModifyShips) in COMM's
 *  text mode, on the rules of game/sb64.c.
 *
 *  Outfit: a menu (Fuel, Modules, Exit); the fuel bought and sold with
 *  up and down; the flagship's rows of slots (modules, drives, jets,
 *  landers) as two-letter cells, a cursor under the chosen one: fire
 *  sells the piece in it or, for an empty slot, offers the row's pieces
 *  (left and right: the modules) and fire buys.  Shipyard: the flagship
 *  and the 12 hangar places; fire on a ship: its crew hired (up) and
 *  dismissed (down), a ship left with none is sold; fire on an empty
 *  place: the allies' ships offered (left and right), fire buys one.
 *  RUN/STOP goes back a step.  The screen's small parts (sb_*):
 *  game/ovlui64.c, shared with the ship's menu's overlay "mn"
 *  (game/menuovl64.c).
 *
 *  C89 (cc65), built with game/commshim on the include path.  SB_HOST:
 *  the host's build for test_sbui.c (its screen, keys and frames).
 */

#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/sb64.h"
#include "game/res64.h"
#include "game/input64.h"
#include "game/music64.h"
#ifdef SB_HOST
#define SB_SFX(n) ((void) 0)
#else
#define SB_SFX(n) sfx_play (n)      /* (COMM's menu sounds) */
#endif

#define FLEET64_NAMES
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifdef SB_HOST
extern ph_u8 sb_host_vic[64], sb_host_screen[1000];
char *sb_ultoa (unsigned long v, char *s, int radix);
#define VIC sb_host_vic
#define SCR sb_host_screen
#define ultoa sb_ultoa
#else
extern volatile unsigned char frame_count;  /* irq_c64.s */
#endif

#define C_BLACK   0
#define C_WHITE   1
#define C_RED     2
#define C_CYAN    3
#define C_PURPLE  4
#define C_GREEN   5
#define C_YELLOW  7
#define C_ORANGE  8
#define C_LTRED  10
#define C_GREY   12
#define C_LTGREEN 13
#define C_LTBLUE 14
#define C_LTGREY 15

#ifndef SB_HOST
#define VIC ((volatile ph_u8 *) 0xD000)
#define SCR ((ph_u8 *) COMM_SCREEN)
#endif

static const char *const piece_name[EMPTY_SLOT] =
{
    "Planet Lander", "Fusion Thruster", "Turning Jets", "Crew Pod",
    "Storage Bay", "Fuel Tank", "Hi-Eff Fuel System", "Dynamo Unit",
    "Shiva Furnace", "Ion-Bolt Gun", "Fusion Blaster", "Hellbore Cannon",
    "Tracking System", "Point Defense", "Bomb Part", "Bomb Part",
    "Bomb Part", "Bomb Part", "Bomb Part", "Bomb Part"
};
static const char piece_abbr[EMPTY_SLOT * 2 + 1] =
    "LATHJTCPSBFTHFDYSFIBFBHCTSPDBMBMBMBMBMBM";
static const ph_u8 piece_color[EMPTY_SLOT] =
{
    C_LTGREEN, C_LTGREY, C_LTGREY, C_GREEN, C_ORANGE, C_RED, C_LTRED,
    C_YELLOW, C_ORANGE, C_LTRED, C_LTRED, C_LTRED, C_CYAN, C_LTBLUE,
    C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE, C_PURPLE
};
static const char *const row_name[SB_ROWS] =
{
    "Drives", "Jets", "Modules", "Landers"
};
static const ph_u8 row_y[SB_ROWS] = { 8, 10, 6, 12 };

#define INFO_Y 15
#define MSG_Y  16

static char buf[16];

/* --- the screen ---------------------------------------------------- */

void sb_frames (ph_u8 n);
void sb_num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 col);
void sb_message (const char *s);
void sb_help (const char *a, const char *b);
void sb_screen (const char *t);
ph_u8 sb_key (void);
extern ph_u8 sb_msg_y;

/* the 10 columns before x */
static void clear_span (ph_u8 x, ph_u8 y)
{
    ph_u8 i;

    for (i = 0; i < 10; ++i)
        comm_put ((ph_u8) (x - 10 + i), y, ' ', C_BLACK);
}

/* "a/b" right-aligned, its last character at x - 1 */
static void ratio (ph_u8 x, ph_u8 y, ph_u32 a, ph_u32 b, ph_u8 col)
{
    char *p;

    ultoa (a, buf, 10);
    p = buf + strlen (buf);
    *p++ = '/';
    ultoa (b, p, 10);
    clear_span (x, y);
    comm_print ((ph_u8) (x - strlen (buf)), y, buf, col);
}

static const char *const refusal[] =
{
    0, "Not enough RU", "No room", "The crew pod is manned",
    "The tank holds fuel", "The bay holds cargo", "Nothing there",
    "Part of the bomb"
};

static void refused (ph_u8 r)
{
    SB_SFX (SFX_NO);
    sb_message (refusal[r]);
}

/* --- outfit --------------------------------------------------------- */

static void outfit_stats (void)
{
    comm_print (1, 2, "RU", C_GREY);
    clear_span (14, 2);
    sb_num (4, 2, g_uqm.res_units, C_WHITE);
    comm_print (20, 2, "Fuel", C_GREY);
    ratio (39, 2, g_uqm.fuel / FUEL_TANK_SCALE,
            sis_fuel_cap () / FUEL_TANK_SCALE, C_WHITE);
    comm_print (1, 3, "Crew", C_GREY);
    ratio (16, 3, g_uqm.crew_enlisted, sis_crew_cap (), C_WHITE);
    comm_print (20, 3, "Cargo", C_GREY);
    ratio (39, 3, g_uqm.element_mass, sis_bay_cap (), C_WHITE);
}

static void cell (ph_u8 row, ph_u8 slot)
{
    ph_u8 p = sb_piece (row, slot), x = (ph_u8) (8 + 2 * slot),
            y = row_y[row];

    if (p < EMPTY_SLOT)
    {
        /* reversed: the screen code's bit 7 */
        comm_put (x, y, (ph_u8) piece_abbr[2 * p], piece_color[p]);
        comm_put ((ph_u8) (x + 1), y, (ph_u8) piece_abbr[2 * p + 1],
                piece_color[p]);
        SCR[(ph_u16) y * 40 + x] |= 0x80;
        SCR[(ph_u16) y * 40 + x + 1] |= 0x80;
    }
    else
    {
        comm_put (x, y, '.', C_GREY);
        comm_put ((ph_u8) (x + 1), y, '.', C_GREY);
    }
}

static void blueprint (void)
{
    ph_u8 r, s;

    for (r = 0; r < SB_ROWS; ++r)
    {
        comm_print (0, row_y[r], row_name[r], C_LTGREY);
        for (s = 0; s < sb_slots (r); ++s)
            cell (r, s);
    }
}

static void cursor (ph_u8 row, ph_u8 slot, ph_u8 on)
{
    ph_u8 x = (ph_u8) (8 + 2 * slot), y = (ph_u8) (row_y[row] + 1);

    comm_put (x, y, on ? '^' : ' ', C_WHITE);
    comm_put ((ph_u8) (x + 1), y, on ? '^' : ' ', C_WHITE);
}

static void info_piece (ph_u8 p, const char *what)
{
    comm_clear (INFO_Y, INFO_Y);
    if (p >= EMPTY_SLOT)
    {
        comm_print (1, INFO_Y, "Empty", C_GREY);
        return;
    }
    comm_print (1, INFO_Y, piece_name[p], piece_color[p]);
    if (p < NUM_PURCHASE_MODULES)
    {
        comm_print (22, INFO_Y, what, C_GREY);
        sb_num ((ph_u8) (23 + strlen (what)), INFO_Y, sb_cost (p), C_WHITE);
    }
}

static void outfit_screen (void)
{
    sb_screen ("Outfit Starship");
    outfit_stats ();
    comm_rule (4);
    blueprint ();
    comm_rule (14);
}

static void fuel_mode (void)
{
    ph_u8 j, r;

    sb_help ("Up: buy fuel   Down: sell fuel", "Fire: done");
    comm_clear (INFO_Y, INFO_Y);
    comm_print (1, INFO_Y, "Fuel costs", C_GREY);
    sb_num (12, INFO_Y, g_uqm.fuel_cost, C_WHITE);
    comm_print (16, INFO_Y, "RU a unit", C_GREY);
    for (;;)
    {
        j = sb_key ();
        if (j & (IN_FIRE | IN_BACK))
            break;
        r = SB_OK;
        if (j & IN_UP)
            r = sb_fuel (1);
        else if (j & IN_DOWN)
            r = sb_fuel (-1);
        if (r != SB_OK)
            refused (r);
        else
            sb_message (0);
        outfit_stats ();
    }
    comm_clear (INFO_Y, INFO_Y);
    sb_message (0);
}

/* the piece to buy for an empty slot: fire buys, back gives up */
static void pick (ph_u8 row, ph_u8 slot)
{
    ph_u8 p = sb_first (row), j, r;

    sb_help ("Left/Right: choose   Fire: buy", "RUN/STOP: back");
    for (;;)
    {
        info_piece (p, "costs");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_install (row, slot, p);
            if (r == SB_OK)
            {
                sb_message (0);
                break;
            }
            refused (r);
        }
        else if (row == SB_MODULE && (j & (IN_LEFT | IN_RIGHT)))
            p = sb_next (slot, p, (ph_s8) (j & IN_LEFT ? -1 : 1));
    }
}

static void modules_mode (void)
{
    ph_u8 bomb = sb_locked (SB_MODULE, 0), row = SB_MODULE, slot, j, r,
            first;

    slot = first = (ph_u8) (bomb ? NUM_BOMB_MODULES : 0);
    for (;;)
    {
        sb_help ("Arrows: choose a slot   Fire: sell/buy", "RUN/STOP: done");
        cursor (row, slot, 1);
        info_piece (sb_piece (row, slot), "sells for");
        j = sb_key ();
        cursor (row, slot, 0);
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (sb_piece (row, slot) < EMPTY_SLOT)
            {
                r = sb_remove (row, slot);
                if (r != SB_OK)
                    refused (r);
                else
                    sb_message (0);
            }
            else
            {
                cursor (row, slot, 1);
                pick (row, slot);
                cursor (row, slot, 0);
            }
            cell (row, slot);
            if (row == SB_LANDER)
                for (j = 0; j < MAX_LANDERS; ++j)
                    cell (SB_LANDER, j);
            outfit_stats ();
        }
        else if (j & (IN_UP | IN_DOWN))
        {
            /* the rows in UQM's order: drives, jets, modules, landers */
            do
                row = (ph_u8) ((row + (j & IN_UP ? SB_ROWS - 1 : 1))
                        % SB_ROWS);
            while (bomb && row == SB_LANDER);
            slot = first = (ph_u8) (bomb && row == SB_MODULE
                    ? NUM_BOMB_MODULES : 0);
        }
        else if (j & IN_LEFT)
            slot = (ph_u8) (slot == first ? sb_slots (row) - 1 : slot - 1);
        else if (j & IN_RIGHT)
            slot = (ph_u8) (slot + 1 == sb_slots (row) ? first : slot + 1);
    }
    comm_clear (INFO_Y, INFO_Y);
    sb_message (0);
}

static void outfit (void)
{
    static const char *const item[3] = { "Fuel", "Modules", "Exit" };
    static const ph_u8 item_x[3] = { 9, 17, 28 };
    ph_u8 m = 0, i, j;

    sb_fuel_round ();
    outfit_screen ();
    VIC[0x11] = 0x1B;
    for (;;)
    {
        for (i = 0; i < 3; ++i)
            comm_print (item_x[i], 18, item[i], i == m ? C_YELLOW : C_GREY);
        sb_help ("Arrows: choose   Fire: select", "RUN/STOP: leave");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (m == 2)
                break;
            if (m == 0)
                fuel_mode ();
            else
                modules_mode ();
        }
        else if (j & (IN_LEFT | IN_UP))
            m = (ph_u8) (m ? m - 1 : 2);
        else if (j & (IN_RIGHT | IN_DOWN))
            m = (ph_u8) (m == 2 ? 0 : m + 1);
    }
    comm_wait_release ();
}

/* their tunes (C64FULLUQMPORT.md section 7.16; the host's test,
 * SB_HOST, has no sound) */
#ifdef SB_HOST
#define SB_TUNE(t)
#else
extern const unsigned char sb_outfit_tune[];
#define SB_TUNE(t) mus_start (t)
#endif

/* --- the bitmap screens (the starbase's menu, the shipyard) ---------- */

/* UQM's pictures on the whole screen (COMM's multicolour bitmap at
 * $E000, its colours at $C000; the bitmap is COMM's portrait and phrase
 * memory, the colours its text screen, so a picture is loaded each time
 * it comes): the files sbpic, ydpic (tools/mksbpic.py: three streams,
 * colour RAM, colours, bitmap; the file ends at PIC_END, its trailer
 * their addresses and the background), PIC_ROWS rows; the rows below
 * them the screen's text.  The text: a 3 x 5 font, a letter a cell (its
 * pixels %11, the colour RAM's; the rest %01, the background bm_bg). */
#ifdef SB_HOST
extern ph_u8 sb_host_bm[8000], sb_host_col[1000], sb_host_buf[];
ph_u8 sb_host_load (const char *name, ph_u8 *dst);
void sb_host_print (ph_u8 x, ph_u8 y, const char *s);
extern char sb_host_text[1000];     /* (the letters drawn, for the test) */
#define PIC_BM sb_host_bm
#define PIC_COL sb_host_col
#else
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
void __fastcall__ comm_unpack (void *dst, const void *src);
void __fastcall__ comm_unpack_io (void *dst, const void *src);
extern const unsigned char comm_sb_tune[];  /* commmus_c64.s */
#define PIC_BM ((ph_u8 *) 0xE000)
#define PIC_COL ((ph_u8 *) 0xD800)
#define PIC_END 0xFF40u             /* (COMM_TLOAD_END) */
#endif
#define PIC_ROWS 22
#define C_DKGREY 11
extern ph_u8 sb_sel;                /* main_comm.c: the menu's item */
extern ph_u8 sb_scr;                /* main_comm.c: the screen shown, for
                                     * the checks (tools/vicecamp.py) */
#define SCR_BASE  1
#define SCR_OUTFIT 2
#define SCR_YARD  3

static ph_u8 bm_bg;                 /* the text's background colour */

/* the letters, by their code's low 6 bits (ASCII's; cc65's PETSCII
 * strings give the same for either case), as their cell's bytes 1..5: 3 x 5 multicolour pixels, a
 * letter's %11, the others and the gap after them %01 ("-": none) */
static const ph_u8 font[64][5] =
{
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x75,0xDD,0xFD,0xDD,0xDD}, /* 'A' */
    {0xF5,0xDD,0xF5,0xDD,0xF5}, /* 'B' */
    {0x7D,0xD5,0xD5,0xD5,0x7D}, /* 'C' */
    {0xF5,0xDD,0xDD,0xDD,0xF5}, /* 'D' */
    {0xFD,0xD5,0xF5,0xD5,0xFD}, /* 'E' */
    {0xFD,0xD5,0xF5,0xD5,0xD5}, /* 'F' */
    {0x7D,0xD5,0xDD,0xDD,0x7D}, /* 'G' */
    {0xDD,0xDD,0xFD,0xDD,0xDD}, /* 'H' */
    {0xFD,0x75,0x75,0x75,0xFD}, /* 'I' */
    {0x5D,0x5D,0x5D,0xDD,0x75}, /* 'J' */
    {0xDD,0xDD,0xF5,0xDD,0xDD}, /* 'K' */
    {0xD5,0xD5,0xD5,0xD5,0xFD}, /* 'L' */
    {0xDD,0xFD,0xFD,0xDD,0xDD}, /* 'M' */
    {0xF5,0xDD,0xDD,0xDD,0xDD}, /* 'N' */
    {0x75,0xDD,0xDD,0xDD,0x75}, /* 'O' */
    {0xF5,0xDD,0xF5,0xD5,0xD5}, /* 'P' */
    {0x75,0xDD,0xDD,0xF5,0x7D}, /* 'Q' */
    {0xF5,0xDD,0xF5,0xDD,0xDD}, /* 'R' */
    {0x7D,0xD5,0x75,0x5D,0xF5}, /* 'S' */
    {0xFD,0x75,0x75,0x75,0x75}, /* 'T' */
    {0xDD,0xDD,0xDD,0xDD,0xFD}, /* 'U' */
    {0xDD,0xDD,0xDD,0xDD,0x75}, /* 'V' */
    {0xDD,0xDD,0xFD,0xFD,0xDD}, /* 'W' */
    {0xDD,0xDD,0x75,0xDD,0xDD}, /* 'X' */
    {0xDD,0xDD,0x75,0x75,0x75}, /* 'Y' */
    {0xFD,0x5D,0x75,0xD5,0xFD}, /* 'Z' */
    {0x7D,0x75,0x75,0x75,0x7D}, /* '[' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0xF5,0x75,0x75,0x75,0xF5}, /* ']' */
    {0x75,0xDD,0x55,0x55,0x55}, /* '^' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x55,0x55,0x55,0x55}, /* ' ' */
    {0x75,0x75,0x75,0x55,0x75}, /* '!' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x75,0x75,0x55,0x55,0x55}, /* ''' */
    {0x5D,0x75,0x75,0x75,0x5D}, /* '(' */
    {0xD5,0x75,0x75,0x75,0xD5}, /* ')' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x55,0x75,0xFD,0x75,0x55}, /* '+' */
    {0x55,0x55,0x55,0x75,0xD5}, /* ',' */
    {0x55,0x55,0xFD,0x55,0x55}, /* '-' */
    {0x55,0x55,0x55,0x55,0x75}, /* '.' */
    {0x5D,0x5D,0x75,0xD5,0xD5}, /* '/' */
    {0xFD,0xDD,0xDD,0xDD,0xFD}, /* '0' */
    {0x75,0xF5,0x75,0x75,0xFD}, /* '1' */
    {0xF5,0x5D,0x75,0xD5,0xFD}, /* '2' */
    {0xF5,0x5D,0x75,0x5D,0xF5}, /* '3' */
    {0xDD,0xDD,0xFD,0x5D,0x5D}, /* '4' */
    {0xFD,0xD5,0xF5,0x5D,0xF5}, /* '5' */
    {0x7D,0xD5,0xFD,0xDD,0xFD}, /* '6' */
    {0xFD,0x5D,0x75,0x75,0x75}, /* '7' */
    {0xFD,0xDD,0xFD,0xDD,0xFD}, /* '8' */
    {0xFD,0xDD,0xFD,0x5D,0xF5}, /* '9' */
    {0x55,0x75,0x55,0x75,0x55}, /* ':' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0x5D,0x75,0xD5,0x75,0x5D}, /* '<' */
    {0x55,0x55,0x55,0x55,0x55}, /* - */
    {0xD5,0x75,0x5D,0x75,0xD5}, /* '>' */
    {0xF5,0x5D,0x75,0x55,0x75}  /* '?' */
};

/* the text s from the cell x, y (to the row's end): colour fg on bm_bg */
static void bm_print (ph_u8 x, ph_u8 y, const char *s, ph_u8 fg)
{
    static ph_u8 *b, *sc, *co, c, bg;
    static const ph_u8 *g;
    static ph_u16 o;

#ifdef SB_HOST
    sb_host_print (x, y, s);
#endif
    o = (ph_u16) y * 40 + x;
    b = PIC_BM + (o << 3);
    sc = SCR + o;
    co = PIC_COL + o;
    bg = (ph_u8) (bm_bg << 4);
    while ((c = (ph_u8) *s++) != 0 && x++ < 40)
    {
#ifdef SB_HOST
        sb_host_text[o++] = (char) c;
#endif
#ifdef SB_HOST
        if (c >= 'a')               /* (ASCII's lower case as upper) */
            c = (ph_u8) (c - 0x20);
#endif
        g = font[c & 63];           /* (cc65's PETSCII: either case) */
        b[0] = b[6] = b[7] = 0x55;
        b[1] = g[0];
        b[2] = g[1];
        b[3] = g[2];
        b[4] = g[3];
        b[5] = g[4];
        b += 8;
        *sc++ = bg;
        *co++ = fg;
    }
}

static void bm_cell (ph_u8 x, ph_u8 y, char c, ph_u8 fg)
{
    static char one[2];

    one[0] = c;
    bm_print (x, y, one, fg);
}

static void bm_center (ph_u8 y, const char *s, ph_u8 fg)
{
    bm_print ((ph_u8) ((40 - strlen (s)) / 2), y, s, fg);
}

static void bm_num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 fg)
{
    ultoa (v, buf, 10);
    bm_print (x, y, buf, fg);
}

/* the cells x .. x + n - 1 of row y blank (bm_bg) */
static void bm_blank (ph_u8 x, ph_u8 y, ph_u8 n)
{
    static ph_u16 o;

    o = (ph_u16) y * 40 + x;
    memset (PIC_BM + (o << 3), 0x55, n << 3);
    memset (SCR + o, bm_bg << 4, n);
#ifdef SB_HOST
    memset (sb_host_text + o, 0, n);
#endif
}

/* the picture name (its PIC_ROWS rows), the rows after them black; the
 * screen off (the caller turns it on: bm_on) */
static void pic_load (const char *name)
{
#ifndef SB_HOST
    static const ph_u16 *w;
#endif
    static ph_u8 y;

    VIC[0x11] = 0x0B;
#ifdef SB_HOST
    (void) sb_host_load (name, sb_host_buf);
#else
    while (disk_load (name, 0) != 0)
        ;                           /* (the loader asks again) */
    w = (const ph_u16 *) (PIC_END - 7);
    comm_unpack (PIC_COL, (const void *) w[0]);
    comm_unpack (SCR, (const void *) w[1]);
    comm_unpack (PIC_BM, (const void *) w[2]);
    VIC[0x21] = *(const ph_u8 *) (PIC_END - 1);
#endif
    bm_bg = C_BLACK;
    for (y = PIC_ROWS; y < 25; ++y)
        bm_blank (0, y, 40);
}

static void bm_on (ph_u8 scr)
{
    sb_scr = scr;
    VIC[0x16] = 0x18;               /* multicolour bitmap: $E000, the */
    VIC[0x18] = 0x08;               /* colours at $C000 */
    VIC[0x11] = 0x3B;
}

/* COMM's text screen again (its registers as irq_c64.s's split sets
 * them), blank */
static void base_off (void)
{
    sb_scr = 0;
    VIC[0x11] = 0x0B;
    VIC[0x16] = 0x08;
    VIC[0x18] = 0x02;
    VIC[0x21] = 0;
}

/* row 23: a refusal (the next key's screen puts the line back), row 24:
 * the keys */
#define BM_INFO 23

static void bm_say (const char *s)
{
    bm_bg = C_BLACK;
    bm_blank (0, BM_INFO, 40);
    bm_center (BM_INFO, s, C_LTRED);
}

static void bm_help (const char *s)
{
    bm_bg = C_BLACK;
    bm_blank (0, 24, 40);
    bm_center (24, s, C_GREY);
}

static void bm_refused (ph_u8 r)
{
    SB_SFX (SFX_NO);
    bm_say (refusal[r]);
}

/* --- the shipyard (shipyard.c DoShipyard, DoModifyShips) ------------- */

/* UQM's hangar (ui/shipyard-000.png, the file ydpic) and its 12 bays,
 * each a ship's icon or an empty bay (the file ydicon, tools/mkydicon.py:
 * 24 icons, the fleet's races and an empty bay, each packed in its slot
 * of ICON_SLOT bytes under the I/O at $D000, COMM's text banks' buffer:
 * an icon unpacked when it is drawn); a bay's crew under it.  The
 * flagship below the picture.  The arrows: along a row of bays, up and
 * down from the top row to the bottom one, the flagship, the top. */
#define ICON_SLOT 168
#define TUNE_RAM 0xC800u            /* (COMM_CHARS: 1 KB, the tune's) */
#define ICON_EMPTY 23
#define YARD_SIS_Y 22
static const ph_u8 yard_col[6] = { 1, 7, 13, 22, 29, 35 };
static const ph_u8 yard_row[2] = { 3, 15 };
static const ph_u8 yard_label[2] = { 8, 13 };
static ph_u8 icon_buf[160];

/* bay which's icon: icon k */
static void yard_icon (ph_u8 which, ph_u8 k)
{
    static ph_u8 r;
    static ph_u16 o;

#ifndef SB_HOST
    comm_unpack_io (icon_buf, (const void *) (0xD000u
            + (ph_u16) k * ICON_SLOT));
#else
    memset (icon_buf, k, sizeof icon_buf);
#endif
    o = (ph_u16) yard_row[which / 6] * 40 + yard_col[which % 6];
    for (r = 0; r < 4; ++r, o += 40)
    {
        memcpy (PIC_BM + o * 8, icon_buf + r * 32, 32);
        memcpy (SCR + o, icon_buf + 128 + r * 4, 4);
        memcpy (PIC_COL + o, icon_buf + 144 + r * 4, 4);
    }
}

static ph_u8 yard_race (ph_u8 which)
{
    return (ph_u8) (which < g_uqm.n_escorts && ESC_RACE (which)
            < ICON_EMPTY ? ESC_RACE (which) : ICON_EMPTY);
}

/* the label under bay which (its crew; [ ] round the chosen one) */
static void yard_bay (ph_u8 which, ph_u8 sel)
{
    static ph_u8 x, y, col;

    x = yard_col[which % 6];
    y = yard_label[which / 6];
    col = sel ? C_YELLOW : C_LTGREY;
    bm_bg = C_DKGREY;
    bm_blank (x, y, 4);
    if (sel)
    {
        bm_cell (x, y, '[', col);
        bm_cell ((ph_u8) (x + 3), y, ']', col);
    }
    if (which < g_uqm.n_escorts)
        bm_num ((ph_u8) (x + (ESC_CREW (which) < 10 ? 2 : 1)), y,
                ESC_CREW (which), col);
}

/* the flagship's line, and the RU and the crew's price on top */
static void yard_stats (ph_u8 sel)
{
    static char *p;

    bm_bg = C_BLACK;
    bm_blank (0, YARD_SIS_Y, 40);
    if (sel)
        bm_cell (0, YARD_SIS_Y, '>', C_WHITE);
    bm_print (2, YARD_SIS_Y, "FLAGSHIP", sel ? C_YELLOW : C_LTGREY);
    bm_print (13, YARD_SIS_Y, "CREW", C_GREY);
    ultoa (g_uqm.crew_enlisted, buf, 10);
    p = buf + strlen (buf);
    *p++ = '/';
    ultoa (sis_crew_cap (), p, 10);
    bm_print (18, YARD_SIS_Y, buf, C_WHITE);
    bm_print (27, YARD_SIS_Y, "HIRE", C_GREY);
    bm_num (32, YARD_SIS_Y, g_uqm.crew_cost, C_WHITE);
    bm_print (35, YARD_SIS_Y, "RU", C_GREY);
    bm_bg = C_DKGREY;
    bm_blank (26, 0, 14);
    bm_print (26, 0, "RU", C_GREY);
    bm_num (29, 0, g_uqm.res_units, C_WHITE);
}

/* row 23: what is chosen */
static void yard_info (ph_u8 sel)
{
    static ph_u8 race;

    bm_bg = C_BLACK;
    bm_blank (0, BM_INFO, 40);
    if (sel == SB_SIS)
        bm_print (1, BM_INFO, "YOUR FLAGSHIP", C_LTGREY);
    else if (sel >= g_uqm.n_escorts)
        bm_print (1, BM_INFO, "AN EMPTY BAY", C_GREY);
    else
    {
        race = ESC_RACE (sel);
        bm_print (1, BM_INFO, fleet_name[race], fleet_color[race]);
        bm_print (16, BM_INFO, "CREW", C_GREY);
        bm_num (21, BM_INFO, ESC_CREW (sel), C_WHITE);
        bm_cell ((ph_u8) (ESC_CREW (sel) < 10 ? 22 : 23), BM_INFO, '/',
                C_WHITE);
        bm_num ((ph_u8) (ESC_CREW (sel) < 10 ? 23 : 24), BM_INFO,
                sb_ship_crew (race), C_WHITE);
    }
}

/* all the bays (their ships move up as one is sold) */
static void yard_bays (ph_u8 sel)
{
    static ph_u8 i;

    for (i = 0; i < SB_HANGAR; ++i)
    {
        yard_icon (i, yard_race (i));
        yard_bay (i, i == sel);
    }
}

static void crew_mode (ph_u8 which)
{
    ph_u8 j, r;

    bm_help ("UP: HIRE   DOWN: DISMISS   FIRE: DONE");
    for (;;)
    {
        j = sb_key ();
        if (j & (IN_FIRE | IN_BACK))
            break;
        yard_info (which);
        r = SB_OK;
        if (j & IN_UP)
            r = sb_crew (which, 1);
        else if (j & IN_DOWN)
            r = sb_crew (which, -1);
        if (r != SB_OK)
            bm_refused (r);
        else
            yard_info (which);
        if (which != SB_SIS)
            yard_bay (which, 1);
        yard_stats (which == SB_SIS);
    }
    if (which != SB_SIS)
    {
        j = g_uqm.n_escorts;
        sb_crew_done (which);
        if (g_uqm.n_escorts != j)
            yard_bays (which);      /* (none left: sold, the others up) */
    }
}

/* a ship for the first empty bay (where it goes): its race chosen with
 * the arrows, shown there; fire buys, RUN/STOP gives up */
static void buy_mode (ph_u8 at)
{
    ph_u8 n = sb_n_allied (), k = 0, j, r, race;

    if (!n)
    {
        bm_say ("NO ALLIES TO BUILD SHIPS");
        return;
    }
    bm_help ("ARROWS: CHOOSE   FIRE: BUY   STOP: BACK");
    for (;;)
    {
        race = sb_allied (k);
        yard_icon (at, race < ICON_EMPTY ? race : ICON_EMPTY);
        bm_bg = C_BLACK;
        bm_blank (0, BM_INFO, 40);
        bm_print (1, BM_INFO, fleet_name[race], fleet_color[race]);
        bm_print (16, BM_INFO, "COSTS", C_GREY);
        bm_num (22, BM_INFO, sb_ship_price (race), C_WHITE);
        bm_print (28, BM_INFO, "RU", C_GREY);
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            r = sb_buy (race);
            if (r == SB_OK)
                break;
            bm_refused (r);
            sb_frames (40);
        }
        else if (j & (IN_LEFT | IN_UP))
            k = (ph_u8) (k ? k - 1 : n - 1);
        else if (j & (IN_RIGHT | IN_DOWN))
            k = (ph_u8) (k + 1 == n ? 0 : k + 1);
    }
    yard_icon (at, yard_race (at));
}

static void yard_screen (ph_u8 sel)
{
#ifndef SB_HOST
    static const ph_u16 *w;

    /* the icons first (they load where the picture goes after them) */
    VIC[0x11] = 0x0B;
    while (disk_load ("ydicon", 0) != 0)
        ;
    w = (const ph_u16 *) (PIC_END - 2);
    comm_unpack_io ((void *) 0xD000, (const void *) *w);
#endif
    pic_load ("ydpic");
#ifndef SB_HOST
    /* its tune (shipyard.c; tools/mkmusic.py, trimmed to fit) in COMM's
     * font's RAM, which no text needs while the bitmap shows (base_off
     * puts the font back) */
    while (disk_load ("ydtune", 0) != 0)
        ;
    SB_TUNE ((const unsigned char *) TUNE_RAM);
#endif
    bm_bg = C_DKGREY;
    bm_print (1, 0, "SHIPYARD", C_YELLOW);
    yard_stats (sel == SB_SIS);
    yard_bays (sel);
    yard_info (sel);
    bm_on (SCR_YARD);
}

/* the shipyard's screen gone: its tune stopped, COMM's font back where
 * the tune was (TUNE_RAM) */
static void yard_off (void)
{
    base_off ();
#ifndef SB_HOST
    mus_stop ();
    /* the character ROM's lower case set (main_comm.c screen_init), seen
     * with $01 at $31: not $33, whose BASIC ROM would hide this overlay's
     * code above $A000 */
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x31;
    memcpy ((void *) TUNE_RAM, (const void *) 0xD800, 0x400);
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
#endif
}

static void shipyard (void)
{
    static ph_u8 sel, col, j;

    sel = SB_SIS;
    col = 0;
    yard_screen (sel);
    for (;;)
    {
        bm_help ("ARROWS:CHOOSE  FIRE:CREW/BUY  STOP:LEAVE");
        j = sb_key ();
        if (j & IN_BACK)
            break;
        if (j & IN_FIRE)
        {
            if (sel == SB_SIS || sel < g_uqm.n_escorts)
                crew_mode (sel);
            else
            {
                /* (a new ship goes after the others) */
                yard_bay (sel, 0);
                sel = g_uqm.n_escorts;
                yard_bay (sel, 1);
                buy_mode (sel);
                yard_bay (sel, 1);
            }
            yard_stats (sel == SB_SIS);
            yard_info (sel);
            continue;
        }
        if (sel == SB_SIS)
            yard_stats (0);
        else
            yard_bay (sel, 0);
        if (sel != SB_SIS)
            col = (ph_u8) (sel % 6);
        if (j & (IN_LEFT | IN_RIGHT))
        {
            if (sel != SB_SIS)
                sel = (ph_u8) (sel - col + (col + (j & IN_LEFT ? 5 : 1))
                        % 6);
        }
        else if (j & IN_UP)
            sel = (ph_u8) (sel == SB_SIS ? 6 + col : sel < 6 ? SB_SIS
                    : col);
        else if (j & IN_DOWN)
            sel = (ph_u8) (sel == SB_SIS ? col : sel < 6 ? 6 + col
                    : SB_SIS);
        if (sel == SB_SIS)
            yard_stats (1);
        else
            yard_bay (sel, 1);
        yard_info (sel);
    }
    yard_off ();
    comm_wait_release ();
}

/* --- the starbase's menu (starbase.c DoStarBase) ---------------------- */

/* UQM's picture (ui/starbase-000.png: the file sbpic), the menu as grey
 * buttons on its left; the RU in a box below */
#define BOX_W 20                    /* the buttons: columns 0..19 */
#define BOX_ROW 12                  /* the first's top row; 2 rows each */
#define RU_ROW 23

static const char *const base_item[5] =
{
    "STARBASE COMMANDER", "OUTFIT STARSHIP", "SHIPYARD",
    "SAVE OR LOAD GAME", "DEPART STARBASE"
};

/* a button: rows y, y + 1, columns 0 .. w - 1, the text s from column 1
 * in colour c (on the button's grey: a light line above, black below) */
static void box (ph_u8 y, ph_u8 w, const char *s, ph_u8 c)
{
    static ph_u8 x, l, *b;
    static const ph_u8 *g;
    static ph_u16 o;

    for (x = 0; x < w; ++x)
    {
        g = font[(x && *s ? *s++ : ' ') & 63];   /* (upper case) */
        b = PIC_BM + (ph_u16) y * 320 + x * 8;
        for (l = 0; l < 16; ++l)
            b[(l >> 3) * 320 + (l & 7)] = (ph_u8) (l == 0 || l >= 14 ? 0
                    : l == 1 ? 0xAA : l >= 6 && l <= 10 ? g[l - 6]
                    : 0x55);
        o = (ph_u16) y * 40 + x;
        SCR[o] = SCR[o + 40] = (C_GREY << 4) | C_LTGREY;
        PIC_COL[o] = PIC_COL[o + 40] = c;
    }
}

/* an item's text colour: the chosen one's white */
static void item_colour (ph_u8 i, ph_u8 c)
{
    memset (PIC_COL + (BOX_ROW + 2 * i) * 40, c, BOX_W);
    memset (PIC_COL + (BOX_ROW + 2 * i + 1) * 40, c, BOX_W);
}

static void base_screen (void)
{
    static ph_u8 i;
    static char ru[12];

    pic_load ("sbpic");
    memset (PIC_BM + (BOX_ROW + 10) * 320, 0, BOX_W * 8);  /* (the rest of
                                     * the picture's own buttons) */
    for (i = 0; i < 5; ++i)
        box ((ph_u8) (BOX_ROW + 2 * i), BOX_W, base_item[i],
                i == sb_sel ? C_WHITE : C_BLACK);
    ru[0] = 'R';
    ru[1] = 'U';
    ru[2] = ' ';
    ultoa (g_uqm.res_units, ru + 3, 10);
    box (RU_ROW, 12, ru, C_LTGREY);
    bm_on (SCR_BASE);
}

/* the menu: Outfit and Shipyard run here, then the menu again; the
 * others back to COMM's main (starbase_menu) */
static ph_u8 base_menu (void)
{
    static ph_u8 j;

    for (;;)
    {
        SB_TUNE (comm_sb_tune);         /* starbase.c */
        base_screen ();
        for (;;)
        {
            j = sb_key ();
            if (j & IN_FIRE)
                break;
            if (j & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT))
            {
                item_colour (sb_sel, C_BLACK);
                sb_sel = (ph_u8) ((sb_sel + (j & (IN_UP | IN_LEFT) ? 4 : 1))
                        % 5);
                item_colour (sb_sel, C_WHITE);
            }
        }
        base_off ();
        comm_wait_release ();
        if (sb_sel == 1)
        {
            SB_TUNE (sb_outfit_tune);
            outfit ();
        }
        else if (sb_sel == 2)
            shipyard ();
        else
            return (ph_u8) (sb_sel == 0 ? SBR_TALK : sb_sel == 3 ? SBR_GAME
                    : SBR_BACK);
    }
}

/* --- the entry ------------------------------------------------------ */

ph_u8 sb_run (ph_u8 what)
{
    ph_u16 crc;

    sb_msg_y = MSG_Y;
    comm_wait_release ();
    if (what == SB_RUN_BASE)
        return base_menu ();
    if (what == SB_RUN_OUTFIT)
    {
        SB_TUNE (sb_outfit_tune);       /* outfit.c (game/sbmus_c64.s) */
        outfit ();
    }
    else if (what == SB_RUN_SHIPYARD)
        shipyard ();                /* (its tune: yard_screen) */
    else
    {
        /* the check: the menu's picture, the rule, its CRC for
         * tools/vicecamp.py, the two screens, a moment each */
        base_screen ();
        sb_frames (100);
        base_off ();
        sb_auto (SB_AUTO_OPS);
        crc = sb_crc ();
        g_res.u.camp.name[0] = 0x53;    /* "SB" in ASCII */
        g_res.u.camp.name[1] = 0x42;
        g_res.u.camp.name[2] = (ph_u8) crc;
        g_res.u.camp.name[3] = (ph_u8) (crc >> 8);
        outfit_screen ();
        VIC[0x11] = 0x1B;
        sb_frames (100);
        yard_screen (SB_SIS);
        sb_frames (100);
        yard_off ();
    }
    return SBR_BACK;
}
