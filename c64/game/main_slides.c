/*
 *  main_slides.c - the SLIDES program: UQM's slide presentations
 *  (intro.c ShowPresentation): the intro, as a new game starts
 *  (fmv.c Introduction), and the ending's slides after the last battle
 *  (Victory), C64FULLUQMPORT.md Phase 9.
 *
 *  g_res.u.slides: which (RSL_INTRO, RSL_FINAL), back (the program
 *  after it), flags (RSLF_AUTO: a test's, no waits).  The presentations
 *  are on the story disk (make uqm64s.d81; tools/mkslides.py): the
 *  script "si" or "sf", the pictures "sl<nn>".  When the script is not
 *  on the disk in the drive: a prompt for the story disk (fire), or on
 *  without it (RUN/STOP); after the show, a prompt for the game's disk
 *  until its marker file ("uqm64") is there again.
 *
 *  The script's opcodes (tools/mkslides.py) run as UQM's: DRAW a
 *  picture, WAIT (fire skips it), SYNC (to a time after RESYNC), the
 *  fades (the C64 blanks the screen at a fade's end), the subtitles
 *  (TFI, TFO: white on black at the bottom), CLS, MUSIC (its tune
 *  plays on through the show; the loader stops the IRQ, so it pauses
 *  while a picture loads, as the script's clock does).  RUN/STOP ends it
 *  (UQM's cancel).  The screen: game/slides_c64.s.
 *
 *  ANIM n: UQM's victory sequences before the ending's slides (the
 *  flagship into the Sa-Matra, the escape pod; the countdown, the
 *  blast): the file "sa<n>" (tools/mkvictory.py, its format there)
 *  loaded and played: the picture's cells changed, the sprites (their
 *  blocks in the RAM under the I/O, $D000-: two sets of 8 taken in
 *  turn, the one not shown written; the timer's two after them), the
 *  countdown's digits drawn.  Fire ends it.
 *
 *  Strict C89 (cc65 only).
 */

#include <string.h>

#include "game/res64.h"
#include "game/input64.h"
#include "game/music64.h"
#include "data/slides64.h"

extern const unsigned char *const sl_tunes[];   /* slmus_c64.s */

extern unsigned int sl_frames;              /* slides_c64.s */
extern unsigned char sl_split, sl_den;
void sl_irq_install (void);
unsigned char kb_scan (void);               /* kbd_c64.s */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);

/* a load from a disk that may have just been put in: the drive's
 * directory cache emptied first (res_state.fast bit 7, game/drive.s) */
static ph_u8
load_new (const char *name, ph_u16 addr)
{
    ph_u8 r;

    if (g_res.fast)
        g_res.fast |= 0x80;
    mus_pause (1);
    r = disk_load (name, addr);
    mus_pause (0);
    return r;
}

#pragma static-locals (on)

#define VIC      ((volatile ph_u8 *) 0xD000)
#define CIA2_PRA (*(volatile ph_u8 *) 0xDD00)
#define SCR      ((ph_u8 *) 0xC400)     /* the text                    */
#define PIC_SCR  ((ph_u8 *) 0xC000)     /* the picture's colours       */
#define FONT     0xC800
#define BITMAP   ((ph_u8 *) 0xE000)
#define COL      ((ph_u8 *) 0xD800)

#define IN_BACK  0x20
#define K_RETURN 1
#define K_SPACE  60

#define TEXT_ROW (SL_ROWS + 1)          /* the subtitles' first row    */
#define PIC_BMP  (SL_ROWS * 320)
#define PIC_CELLS (SL_ROWS * 40)
#define PIC_LEN  (PIC_BMP + 2 * PIC_CELLS)

#define C_BLACK  0
#define C_WHITE  1
#define C_GREY   12

static ph_u8 script[SL_SCRIPT_MAX];
/* a picture's packed bytes and its unpacked, or an animation's file
 * and a part of its cells unpacked */
static ph_u8 big[SL_BIG];
#define packed big
#define pic    (big + SL_PACKED_MAX)
#define anim_f big
#define anim_raw (big + SL_ANIM_MAX)
static ph_u8 cur;                       /* the picture drawn, 0xFF none */
static ph_u8 stop, prev_keys, auto_play;
static ph_u16 t_sync;
static char name[5];

/* --- the screen ------------------------------------------------------- */

/* PETSCII (cc65's charmap; the scripts' text too) to the lower case
 * set's screen codes (as main_comm.c) */
static ph_u8 scr_code (ph_u8 c)
{
    if (c >= 0x40 && c < 0x60)
        return (ph_u8) (c - 0x40);
    if (c >= 0xC0 && c < 0xE0)
        return (ph_u8) (c - 0x80);
    if (c >= 0x60 && c < 0x80)
        return (ph_u8) (c - 0x20);
    return c;
}

static void print (ph_u8 x, ph_u8 y, const char *s)
{
    ph_u8 *p = SCR + (ph_u16) y * 40 + x;

    while (*s)
        *p++ = scr_code ((ph_u8) *s++);
}

static void print_c (ph_u8 y, const char *s)
{
    print ((ph_u8) ((40 - strlen (s)) / 2), y, s);
}

static void clear_rows (ph_u8 y0, ph_u8 y1)
{
    memset (SCR + (ph_u16) y0 * 40, ' ', (ph_u16) (y1 - y0 + 1) * 40);
}

static void wait_frame (void)
{
    ph_u8 f = (ph_u8) sl_frames;

    while ((ph_u8) sl_frames == f)
        ;
}

/* --- the sprites (slides_c64.s sl_spr) ------------------------------- */

extern ph_u8 sl_spr[39];
extern volatile ph_u8 sl_spr_go;

#define SPR_SLOT0 64                    /* $D000: the blocks' first    */
#define SPR_TIMER (SPR_SLOT0 + 16)

static ph_u8 spr_n, spr_set, timer_col;
static ph_u8 spr_x[8], spr_y[8], spr_fl[8], spr_col[8], spr_ptr[8];
static ph_u16 spr_blk[2][8];            /* each slot's block, 0xFFFF   */
static ph_u16 timer_x;
static ph_u8 timer_y;

/* a block copied to its slot, in the RAM under the I/O */
static void blk_copy (ph_u8 slot, const ph_u8 *src)
{
    ph_u8 *d = (ph_u8 *) (0xD000 + (ph_u16) slot * 64);

    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x34;
    memcpy (d, src, 64);
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
}

/* the sprites' registers as the state has them, put in at the next
 * frame (slides_c64.s) */
static void spr_commit (void)
{
    ph_u8 i, b, en = 0, msb = 0, xe = 0, ye = 0, mc = 0;
    ph_u16 x;

    while (sl_spr_go)
        ;
    for (i = 0, b = 1; i < spr_n; ++i, b <<= 1)
    {
        en |= b;
        mc |= b;
        if (spr_fl[i] & 1)
            xe |= b;
        if (spr_fl[i] & 2)
            ye |= b;
        if (spr_fl[i] & 4)
            msb |= b;
        sl_spr[i * 2] = spr_x[i];
        sl_spr[i * 2 + 1] = spr_y[i];
        sl_spr[21 + i] = spr_col[i];
        sl_spr[29 + i] = spr_ptr[i];
    }
    if (timer_col)
        for (i = 6, b = 0x40; i < 8; ++i, b <<= 1)
        {
            en |= b;
            x = timer_x + (i - 6) * 24;
            if (x > 255)
                msb |= b;
            sl_spr[i * 2] = (ph_u8) x;
            sl_spr[i * 2 + 1] = timer_y;
            sl_spr[21 + i] = timer_col;
            sl_spr[29 + i] = (ph_u8) (SPR_TIMER + i - 6);
        }
    sl_spr[16] = msb;
    sl_spr[17] = en;
    sl_spr[18] = ye;
    sl_spr[19] = mc;
    sl_spr[20] = xe;
    sl_spr_go = 1;
}

static void spr_off (void)
{
    spr_n = timer_col = 0;
    spr_commit ();
}

static void blank (ph_u8 border)
{
    if (sl_spr[17])
        spr_off ();
    sl_den = 0;
    VIC[0x20] = border;
    /* (bit 7 read is the raster's bit 8: written, the IRQ's line) */
    VIC[0x11] = (ph_u8) (VIC[0x11] & 0x6F);
}

static void show (void)
{
    VIC[0x20] = C_BLACK;
    sl_den = 0x10;
}

static void screen_init (void)
{
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x33;       /* the character ROM's lower */
    memcpy ((void *) FONT, (const void *) 0xD800, 0x400);  /* case set */
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
    CIA2_PRA = (ph_u8) (CIA2_PRA & 0xFC);           /* bank 3: $C000 */
    VIC[0x15] = 0;                      /* no sprites */
    VIC[0x21] = C_BLACK;
    clear_rows (0, 24);
    memset (COL, C_WHITE, 1000);
    /* the picture's row 21 and below: black (slides_c64.s) */
    memset (BITMAP + PIC_BMP, 0, 320);
    memset (PIC_SCR + PIC_CELLS, ' ', 1000 - PIC_CELLS);
    cur = 0xFF;
}

/* --- the keys and the time -------------------------------------------- */

/* a test's keys (tools/viceslides.py pokes them): each let go, then
 * pressed, in turn; then the real ones again */
ph_u8 sl_script[8];
static ph_u8 script_i, script_up;

static ph_u8 keys (void)
{
    ph_u8 j, k;

    if (sl_script[script_i])
    {
        script_up = (ph_u8) !script_up;
        return script_up ? 0 : sl_script[script_i++];
    }
    j = in_joy (2);
    k = kb_scan ();

    if (k == K_RETURN || k == K_SPACE)
        j |= IN_FIRE;
    if (in_stop ())
        j |= IN_BACK;
    return j;
}

static ph_u16 now (void)
{
    ph_u16 t;

    __asm__ ("sei");
    t = sl_frames;
    __asm__ ("cli");
    return t;
}

/* n frames (a test: 1), fire ending it if skip; RUN/STOP: the end */
static void wait_frames (ph_u16 n, ph_u8 skip)
{
    ph_u16 t0 = now ();
    ph_u8 k;

    if (auto_play && n)
        n = 1;
    while (!stop && (ph_u16) (now () - t0) < n)
    {
        k = keys ();
        if (k & IN_BACK)
            stop = 1;
        if (skip && (k & ~prev_keys & IN_FIRE))
            n = 0;
        prev_keys = k;
    }
}

/* a prompt on the text screen; fire (1) or RUN/STOP (0) */
static ph_u8 prompt (const char *a, const char *b, const char *c)
{
    ph_u8 k;

    sl_split = 0;
    blank (C_BLACK);
    wait_frame ();
    clear_rows (0, 24);
    memset (COL, C_WHITE, 1000);
    print_c (10, a);
    print_c (12, b);
    if (c)
        print_c (14, c);
    show ();
    while (keys ())
        ;
    do
        k = keys ();
    while (!(k & (IN_FIRE | IN_BACK)));
    while (keys ())
        ;
    blank (C_BLACK);
    clear_rows (0, 24);
    return (ph_u8) ((k & IN_FIRE) != 0);
}

/* --- the pictures ------------------------------------------------------ */

/* tools/mkslides.py pack undone (slides_c64.s) */
void __fastcall__ sl_unpack (const ph_u8 *s, ph_u8 *d, ph_u16 n);
#define unpack sl_unpack

static void draw (ph_u8 n)
{
    ph_u8 shown = sl_den, err;

    if (n == cur)
        return;
    blank (VIC[0x20]);
    name[0] = 's';
    name[1] = 'l';
    name[2] = (char) ('0' + n / 10);
    name[3] = (char) ('0' + n % 10);
    name[4] = 0;
    mus_pause (1);                      /* (the loader stops the IRQ) */
    err = disk_load (name, (ph_u16) packed);
    mus_pause (0);
    if (err)
    {
        stop = 1;                       /* (the disk taken out) */
        return;
    }
    unpack (packed, pic, PIC_LEN);
    memcpy (BITMAP, pic, PIC_BMP);
    memcpy (PIC_SCR, pic + PIC_BMP, PIC_CELLS);
    memcpy (COL, pic + PIC_BMP + PIC_CELLS, PIC_CELLS);
    cur = n;
    sl_split = 1;
    if (shown)
        show ();
}

/* --- the animations (tools/mkvictory.py) ------------------------------ */

static ph_u16 word_at (const ph_u8 *p)
{
    return (ph_u16) (p[0] | (ph_u16) p[1] << 8);
}

/* an event's cells: the runs (kept, changed), then the cells' bytes
 * (slides_c64.s) */
void __fastcall__ sl_cells (const ph_u8 *r);

/* the countdown's digits (tenths) in the timer's two blocks */
static void timer_draw (const ph_u8 *f, ph_u8 v)
{
    static ph_u8 rows[78], blk[2][64];
    ph_u8 dig[3], p, r, o, *q;
    const ph_u8 *g;

    memcpy (rows, f, 78);
    dig[0] = (ph_u8) (v / 100);
    dig[1] = (ph_u8) (v / 10 % 10);
    dig[2] = (ph_u8) (v % 10);
    for (p = 0; p < 3; ++p)
    {
        g = f + 81 + (p * 10 + dig[p]) * 39;
        o = f[78 + p];
        for (r = 0, q = rows + o; r < 13; ++r, q += 6, g += 3)
        {
            q[0] |= g[0];
            q[1] |= g[1];
            q[2] |= g[2];
        }
    }
    memset (blk, 0, sizeof blk);
    for (r = 0, q = rows; r < 13; ++r, q += 6)
    {
        memcpy (blk[0] + r * 3, q, 3);
        memcpy (blk[1] + r * 3, q + 3, 3);
    }
    blk_copy (16, blk[0]);
    blk_copy (17, blk[1]);
}

/* ANIM n: the file loaded and played (fire ends it) */
static void anim (ph_u8 n)
{
    const ph_u8 *p, *blocks, *font;
    ph_u16 t0, t, b, last = 0;
    ph_u8 k, i, shown = 0, pend = 0;

    blank (C_BLACK);
    name[0] = 's';
    name[1] = 'a';
    name[2] = (char) ('0' + n);
    name[3] = 0;
    mus_pause (1);
    k = disk_load (name, (ph_u16) anim_f);
    mus_pause (0);
    cur = 0xFF;
    if (k)
    {
        stop = 1;
        return;
    }
    memset (BITMAP, 0, PIC_BMP);        /* (the cells: from black) */
    memset (PIC_SCR, 0, PIC_CELLS);
    memset (COL, 0, PIC_CELLS);
    sl_split = 1;
    blocks = anim_f + word_at (anim_f);
    font = anim_f + word_at (anim_f + 4);
    sl_spr[37] = anim_f[2];
    sl_spr[38] = anim_f[3];
    timer_x = word_at (anim_f + 6);
    timer_y = anim_f[8];
    memset (spr_blk, 0xFF, sizeof spr_blk);
    p = anim_f + 9;
    t0 = now ();
    while (!stop)
    {
        t = word_at (p);
        k = p[2];
        p += 3;
        if (t != last || !k)
        {
            /* the events at a time done: the sprites' registers once
             * (a frame's wait at most), the screen on after the first */
            if (pend)
                spr_commit ();
            pend = 0;
            if (!shown)
                show ();
            shown = 1;
            last = t;
        }
        while (!auto_play && !stop && (ph_u16) (now () - t0) < t)
        {
            i = keys ();
            if (i & IN_BACK)
                stop = 1;
            if (i & ~prev_keys & IN_FIRE)
                k = 0;                  /* (fire: the end) */
            prev_keys = i;
            if (!k)
                break;
        }
        switch (k)
        {
        case 1:                         /* cells */
            unpack (p + 4, anim_raw, word_at (p + 2));
            sl_cells (anim_raw);
            p += 4 + word_at (p);
            break;
        case 2:                         /* sprites */
            n = *p++;
            if (!pend)
            {
                while (sl_spr_go)       /* (the set shown: the other) */
                    ;
                spr_set ^= 1;
            }
            for (i = 0; i < n; ++i, p += 6)
            {
                b = word_at (p + 4);
                k = (ph_u8) (spr_set * 8 + i);
                if (spr_blk[spr_set][i] != b)
                {
                    blk_copy (k, blocks + b * 64);
                    spr_blk[spr_set][i] = b;
                }
                spr_fl[i] = p[0];
                spr_x[i] = p[1];
                spr_y[i] = p[2];
                spr_col[i] = p[3];
                spr_ptr[i] = (ph_u8) (SPR_SLOT0 + k);
            }
            spr_n = n;
            pend = 1;
            break;
        case 3:                         /* the timer */
            if (p[1])
                timer_draw (font, p[0]);
            timer_col = p[1];
            p += 2;
            pend = 1;
            break;
        default:                        /* the end */
            return;
        }
    }
}

/* --- the script -------------------------------------------------------- */

static ph_u16 arg (const ph_u8 *p)
{
    return (ph_u16) (p[0] | (ph_u16) p[1] << 8);
}

static void run (void)
{
    const ph_u8 *p = script;
    ph_u8 n, y;
    ph_u16 t;

    t_sync = now ();
    clear_rows (0, 24);
    memset (COL, C_WHITE, 1000);
    while (!stop)
        switch (*p++)
        {
        case 0:                         /* the end */
            return;
        case 1:                         /* DRAW */
            draw (*p++);
            break;
        case 2:                         /* WAIT */
            wait_frames (arg (p), 1);
            p += 2;
            break;
        case 3:                         /* SYNC */
            t = (ph_u16) (now () - t_sync);
            if (t < arg (p))
                wait_frames ((ph_u16) (arg (p) - t), 0);
            p += 2;
            break;
        case 4:                         /* RESYNC */
            t_sync = now ();
            break;
        case 5:                         /* FTB */
        case 7:                         /* FTW */
            wait_frames (arg (p), 0);
            blank (p[-1] == 5 ? C_BLACK : C_WHITE);
            p += 2;
            break;
        case 6:                         /* FTC */
            show ();
            wait_frames (arg (p), 0);
            p += 2;
            break;
        case 8:                         /* TFI: its rows, at the bottom */
            n = *p++;
            clear_rows (TEXT_ROW, 24);
            for (y = (ph_u8) (25 - n); y < 25; ++y)
            {
                print_c (y, (const char *) p);
                p += strlen ((const char *) p) + 1;
            }
            break;
        case 9:                         /* TFO */
            clear_rows (TEXT_ROW, 24);
            break;
        case 10:                        /* CLS */
            blank (C_BLACK);
            memset (BITMAP, 0, PIC_BMP);
            cur = 0xFF;
            break;
        case 11:                        /* MUSIC */
            mus_start (sl_tunes[*p++]);
            break;
        case 12:                        /* ANIM */
            anim (*p++);
            break;
        default:
            return;
        }
}

int main (void)
{
    static const char marker[] = "uqm64";
    res_slides *sl = &g_res.u.slides;
    ph_u8 asked = 0;

    sl_irq_install ();
    *(volatile ph_u8 *) 0xD418 = 0x0F;  /* the SID's volume */
    in_init ();
    screen_init ();
    auto_play = (ph_u8) (sl->flags & RSLF_AUTO);
    stop = 0;
    while (load_new (sl->which == RSL_FINAL ? "sf" : "si",
            (ph_u16) script))
    {
        if (auto_play || !prompt ("Insert the story disk (disk 2)",
                "and press fire.", "RUN/STOP: on without it."))
        {
            stop = 1;
            break;
        }
        asked = 1;
    }
    if (!stop)
        run ();
    mus_stop ();
    blank (C_BLACK);
    sl_split = 0;
    while (sl_spr_go)
        ;
    if (asked)
        while (load_new (marker, (ph_u16) packed))
            prompt ("Insert the game disk (disk 1)", "and press fire.", 0);
    g_res.next = sl->back;
    g_res.prev = PRG_ID_SLIDES;
    res_switch ();
    return 0;
}
