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
static ph_u8 packed[SL_PACKED_MAX];
static ph_u8 pic[PIC_LEN];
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

static void blank (ph_u8 border)
{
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

/* tools/mkslides.py pack: a literal run, or a copy from behind */
static void unpack (const ph_u8 *s, ph_u8 *d, ph_u16 n)
{
    ph_u8 *e = d + n, *p, b, c;

    while (d < e)
    {
        b = *s++;
        if (b < 0x80)
        {
            c = (ph_u8) (b + 1);
            memcpy (d, s, c);
            d += c;
            s += c;
        }
        else
        {
            c = (ph_u8) (((b >> 3) & 15) + 3);
            p = d - ((((ph_u16) (b & 7) << 8) | *s++) + 1);
            do
                *d++ = *p++;
            while (--c);
        }
    }
}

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
    if (asked)
        while (load_new (marker, (ph_u16) packed))
            prompt ("Insert the game disk (disk 1)", "and press fire.", 0);
    g_res.next = sl->back;
    g_res.prev = PRG_ID_SLIDES;
    res_switch ();
    return 0;
}
