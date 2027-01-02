/*
 *  main_comm.c - the COMM program (C64FULLUQMPORT.md section 7.9): a
 *  conversation, UQM's comm.c (InitCommunication, the end of
 *  RaceCommunication) and the conversations of starbase.c's
 *  VisitStarBase; game/commglue64.c runs the script.
 *
 *  It starts with the conversation in g_uqm.comm (a CONVERSATION, or
 *  COMM_SHIPS: the race of the first ship in g_res.u.camp, the npc
 *  queue; COMM_STARBASE: the starbase's) and the program to go back to
 *  in g_res.u.camp.back.  The script (init_race's choice) is an overlay
 *  (c<id>: tools/mkcomm.py) with its phrase index and the player's
 *  phrases; the alien's phrases come in banks from the disk (t<id><b>:
 *  tools/mktext.py).  After the conversation: the battle, if the
 *  BATTLE_SEGUE stays and ships do (the BATTLE program, then back), else
 *  back at once, as after a battle that was not fought (camp_back,
 *  over RB_NONE).
 *
 *  The screen is text (VIC bank 3, the ROM's lower case characters
 *  copied): the alien's words at the top, wrapped and paged, the
 *  responses below.
 *
 *  COMM_AUTO (comm_t.prg, make vice-comm): each of the 27 scripts in
 *  turn from a new game, the responses picked by rule (as
 *  tools/commwalk.c --auto picks them), each one's checksum of all
 *  that was said in g_comm_out; 'C' 'M' at its end.
 */

#include <stdlib.h>
#include <string.h>

#include "commrt64.h"
#include "game/input64.h"
#include "game/campcall64.h"
#include "data/plan64.h"
#define FLEET64_NAMES
#undef FLEET64_DATA_H
#include "data/fleet64.h"
#ifndef COMM_AUTO
#include "data/lrep64.h"
#endif

extern volatile unsigned char frame_count;  /* irq_c64.s */
void irq_install (void);
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char in_keys (void);               /* keys_c64.s */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
void __fastcall__ comm_unpack (void *dst, const void *src);  /* unpk */
void __fastcall__ comm_unpack_io (void *dst, const void *src);
/* the dialogue's tokens (ctext_c64.s; the dictionary: mktext.py) */
void __fastcall__ comm_expand (ph_u8 *dst, const ph_u8 *src,
                               const ph_u8 *end);
void __fastcall__ comm_phrase (ph_u8 *dst, const ph_u8 *src);
#include "data/commdict64.h"
#ifdef MUS_MODE
#include "music64.h"
/* the tunes in COMM itself: the starbase's menu (in MUSCODE with the
 * player) and the red alert (game/commmus_c64.s) */
extern const ph_u8 comm_sb_tune[], comm_alert_tune[];
#define MUS_START(t) mus_start (t)
#define MUS_STOP() mus_stop ()
#define SFX(n) sfx_play (n)         /* (the menus' sounds) */
#else
#define MUS_START(t)
#define MUS_STOP()
#define SFX(n) ((void) 0)
#endif
/* irq_c64.s (COMM_SPLIT): a portrait in rows 0-12, its background */
extern volatile ph_u8 comm_split, comm_bg;

#ifdef __CC65__
#pragma static-locals (on)
#endif

#define K_RETURN 1
#define K_SPACE  60

/* the screen and the keys: also the overlays' (game/commrt64.h) */
#define put comm_put
#define print comm_print
#define clear_rows comm_clear
#define rule comm_rule
#define keys comm_keys
#define wait_release comm_wait_release

#define VIC ((volatile ph_u8 *) 0xD000)
#define CIA2_PRA (*(volatile ph_u8 *) 0xDD00)
#define SCR ((ph_u8 *) COMM_SCREEN)
#define COL ((ph_u8 *) 0xD800)
#define OVL ((const comm_ovl *) COMM_SLOT)

#define C_BLACK  0
#define C_WHITE  1
#define C_CYAN   3
#define C_YELLOW 7
#define C_GREY   12
#define C_LTGREY 15
#define C_LTBLUE 14
#define C_LTGREEN 13

#define HAIL   0
#define ATTACK 1

/* --- the scripts (tools/commwalk.c's order: their ids) ---------------- */

#define S_ARILOU 0
#define S_BLACKURQ 1
#define S_CHMMR 2
#define S_COMMANDER 3
#define S_DRUUGE 4
#define S_ILWRATH 5
#define S_MELNORME 6
#define S_MYCON 7
#define S_ORZ 8
#define S_PKUNK 9
#define S_REBEL 10
#define S_SHOFIXTI 11
#define S_SLYLAND 12
#define S_SLYLANDRO 13
#define S_SPAHOME 14
#define S_SPATHI 15
#define S_STARBASE 16
#define S_SUPOX 17
#define S_SYREEN 18
#define S_TALKPET 19
#define S_THRADD 20
#define S_UMGAH 21
#define S_URQUAN 22
#define S_UTWIG 23
#define S_VUX 24
#define S_YEHAT 25
#define S_ZOQFOT 26
#define NUM_SCRIPTS 27

/* init_race: a CONVERSATION's script (COMMANDER and SPATHI: below) */
static const ph_u8 conv_script[INVALID_CONVERSATION + 1] =
{
    S_ARILOU, S_CHMMR, S_COMMANDER, S_ORZ, S_PKUNK, S_SHOFIXTI, S_SPATHI,
    S_SUPOX, S_THRADD, S_UTWIG, S_VUX, S_YEHAT, S_MELNORME, S_DRUUGE,
    S_ILWRATH, S_MYCON, S_SLYLAND, S_UMGAH, S_URQUAN, S_ZOQFOT, S_SYREEN,
    S_BLACKURQ, S_TALKPET, S_SLYLANDRO, S_URQUAN, S_REBEL, S_CHMMR
};

/* RACE_SHIP_FOR_COMM */
static const ph_u8 comm_ship[INVALID_CONVERSATION + 1] =
{
    ARILOU_SHIP, CHMMR_SHIP, HUMAN_SHIP, ORZ_SHIP, PKUNK_SHIP,
    SHOFIXTI_SHIP, SPATHI_SHIP, SUPOX_SHIP, THRADDASH_SHIP, UTWIG_SHIP,
    VUX_SHIP, YEHAT_SHIP, MELNORME_SHIP, DRUUGE_SHIP, ILWRATH_SHIP,
    MYCON_SHIP, SLYLANDRO_SHIP, UMGAH_SHIP, URQUAN_SHIP, ZOQFOTPIK_SHIP,
    SYREEN_SHIP, BLACK_URQUAN_SHIP, UMGAH_SHIP, SLYLANDRO_SHIP,
    URQUAN_DRONE_SHIP, YEHAT_SHIP, HUMAN_SHIP
};

/* RACE_COMMUNICATION: a ship's race's conversation */
static const ph_u8 race_comm[NUM_AVAILABLE_RACES] =
{
    ARILOU_CONVERSATION, CHMMR_CONVERSATION, INVALID_CONVERSATION,
    ORZ_CONVERSATION, PKUNK_CONVERSATION, SHOFIXTI_CONVERSATION,
    SPATHI_CONVERSATION, SUPOX_CONVERSATION, THRADD_CONVERSATION,
    UTWIG_CONVERSATION, VUX_CONVERSATION, YEHAT_CONVERSATION,
    MELNORME_CONVERSATION, DRUUGE_CONVERSATION, ILWRATH_CONVERSATION,
    MYCON_CONVERSATION, SLYLANDRO_CONVERSATION, UMGAH_CONVERSATION,
    URQUAN_CONVERSATION, ZOQFOTPIK_CONVERSATION, INVALID_CONVERSATION,
    BLACKURQ_CONVERSATION, YEHAT_REBEL_CONVERSATION,
    URQUAN_DRONE_CONVERSATION
};

/* the alien's name on the screen, by script */
static const char *const script_title[NUM_SCRIPTS] =
{
    "Arilou", "Kohr-Ah", "Chmmr", "Captain Hayes", "Druuge", "Ilwrath",
    "Melnorme", "Mycon", "Orz", "Pkunk", "Yehat Rebels", "Shofixti",
    "Slylandro Probe", "Slylandro", "Spathi", "Spathi", "Commander Hayes",
    "Supox", "Syreen", "Talking Pet", "Thraddash", "Umgah", "Ur-Quan",
    "Utwig", "VUX", "Yehat", "Zoq-Fot-Pik"
};
static const ph_u8 script_color[NUM_SCRIPTS] =
{
    C_LTBLUE, C_LTGREY, C_WHITE, C_LTBLUE, C_LTGREY, C_YELLOW, C_LTGREY,
    C_LTGREY, C_LTBLUE, C_CYAN, C_YELLOW, C_LTGREY, C_CYAN, C_CYAN,
    C_CYAN, C_CYAN, C_LTBLUE, C_YELLOW, C_LTBLUE, C_LTGREY, C_YELLOW,
    C_CYAN, C_LTGREY, C_YELLOW, C_LTBLUE, C_YELLOW, C_CYAN
};

/* --- the screen ------------------------------------------------------- */

/* the alien's window and the responses: rows 2-15 and 17-24 on a text
 * screen (the title in row 0), 14-19 and 20-24 under a portrait (a
 * conversation; rows 0-12 the picture, 13 black) */
#define WIN_X 1
#define WIN_W 38
#define RESP_X 3
#define RESP_W 36
static ph_u8 win_top = 2, win_bot = 15, resp_top = 17, resp_bot = 24;
#define WIN_TOP win_top
#define WIN_BOT win_bot
#define RESP_TOP resp_top
#define RESP_BOT resp_bot

static ph_u8 win_color;

#ifndef COMM_AUTO
static void portrait_off (void);
static ph_u8 portrait_ok;           /* the script's portrait at $E000 */
#define PORTRAIT ((ph_u8 *) 0xE000)
#endif

/* PETSCII (cc65's charmap) to the lower case set's screen codes */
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

void put (ph_u8 x, ph_u8 y, ph_u8 c, ph_u8 col)
{
    ph_u16 o = (ph_u16) y * 40 + x;

    SCR[o] = scr_code (c);
    COL[o] = col;
}

void print (ph_u8 x, ph_u8 y, const char *s, ph_u8 col)
{
    while (*s)
        put (x++, y, (ph_u8) *s++, col);
}

void clear_rows (ph_u8 y0, ph_u8 y1)
{
#ifndef COMM_AUTO
    if (y0 < 13 && comm_split)
        portrait_off ();            /* (a screen of text over it) */
#endif
    memset (SCR + (ph_u16) y0 * 40, ' ', (ph_u16) (y1 - y0 + 1) * 40);
}

void rule (ph_u8 y)
{
    memset (SCR + (ph_u16) y * 40, 0x40, 40);   /* the line character */
    memset (COL + (ph_u16) y * 40, C_GREY, 40);
}

static void screen_init (void)
{
    VIC[0x11] = 0x0B;               /* off while it is drawn */
    /* the character ROM's lower case set, seen while $01 is $33 */
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x33;
    memcpy ((void *) COMM_CHARS, (const void *) 0xD800, 0x400);   /* (not
                                     * the reversed half: no text shows
                                     * it; the music player's RAM) */
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
    CIA2_PRA = (ph_u8) (CIA2_PRA & 0xFC);           /* bank 3: $C000 */
    VIC[0x18] = 0x02;               /* screen $C000, characters $C800 */
    VIC[0x16] = 0x08;
    VIC[0x15] = 0;                  /* no sprites */
    VIC[0x20] = C_BLACK;
    VIC[0x21] = C_BLACK;
    clear_rows (0, 24);
    memset (COL, C_WHITE, 1000);
    VIC[0x11] = 0x1B;
}

static void title (const char *s, ph_u8 col)
{
    clear_rows (0, 0);
    print ((ph_u8) ((40 - strlen (s)) / 2), 0, s, col);
    rule (1);
    rule (16);
}

/* --- the keys --------------------------------------------------------- */

#ifdef COMM_AUTO
static ph_u16 auto_turn, auto_turns;
static ph_u8 auto_pass;
#else
/* a test (tools/vicecamp.py --comm): RBF_AUTO in g_res.u.camp.flags,
 * no player (no waits, the encounter attacked or, RBF_TALK, the
 * responses by rule) */
ph_u8 auto_play;                    /* (not static: its label, for the checks) */
static ph_u16 auto_turn;
#endif

/* a test's keys (tools/vicesave.py writes them while COMM runs): IN_*
 * bytes, each pressed once and let go, until a 0 */
ph_u8 comm_script[24];
static ph_u8 script_i, script_up;

ph_u8 keys (void)
{
    ph_u8 j, k;

    if (comm_script[script_i])
    {
        script_up = (ph_u8) !script_up;
        return script_up ? 0 : comm_script[script_i++];
    }
    j = (ph_u8) (in_joy (2) | in_keys ());
    k = kb_scan ();

    if (k == K_RETURN || k == K_SPACE)
        j |= IN_FIRE;
    if (in_stop ())
        j |= IN_BACK;
    return j;
}

void wait_release (void)
{
    while (keys ())
        ;
}

/* fire (RETURN, SPACE) pressed and let go */
static void wait_fire (void)
{
#ifndef COMM_AUTO
    if (auto_play)
    {                               /* (half a second: a test's look) */
        SleepThread (420);
        return;
    }
    wait_release ();
    while (!(keys () & IN_FIRE))
        ;
    wait_release ();
#endif
}

/* --- the alien's window: the words wrapped, paged --------------------- */

static ph_u8 wx, wy;                /* the cursor (0.., WIN_TOP..)     */
static char word[WIN_W];
static ph_u8 wlen;

static void win_clear (void)
{
    clear_rows (WIN_TOP, WIN_BOT);
    wx = 0;
    wy = WIN_TOP;
}

/* a full window: wait (an arrow in its corner), then a clean one */
static void win_more (void)
{
    put (39, WIN_BOT, 0x3E, C_WHITE);       /* '>' */
    wait_fire ();
    put (39, WIN_BOT, ' ', C_WHITE);
    win_clear ();
}

static void win_newline (void)
{
    wx = 0;
    if (++wy > WIN_BOT)
        win_more ();
}

static void win_flush (void)
{
    ph_u8 i;

    if (!wlen)
        return;
    if (wx + wlen > WIN_W)
        win_newline ();
    for (i = 0; i < wlen; ++i)
        put ((ph_u8) (WIN_X + wx++), wy, (ph_u8) word[i], win_color);
    wlen = 0;
}

static void win_char (ph_u8 c)
{
    if (c == ' ' || c == 13)
    {
        win_flush ();
        if (wx >= WIN_W)
            win_newline ();
        else if (wx)
            ++wx;
        return;
    }
    if (wlen == WIN_W)
        win_flush ();
    word[wlen++] = (char) c;
}

static void win_text (const char *s)
{
    while (*s)
        win_char ((ph_u8) *s++);
}

/* a new paragraph: on a line of its own, a blank one before */
static void win_paragraph (void)
{
    win_flush ();
    if (wx || wy != WIN_TOP)
    {
        win_newline ();
        if (wy != WIN_TOP)
            win_newline ();
    }
}

/* --- the text: the overlay's index, the banks ------------------------- */

static ph_u8 cur_script = 0xFF;
static ph_u8 cur_bank = 0xFF;
static ph_u16 n_phrases;
static char file_name[8];

#ifdef COMM_AUTO
/* the run's output (make vice-comm): 'C' 'M' and each script's checksum
 * and turns (words), as tools/commwalk.c --auto */
#pragma bss-name (push, "TOPBSS")
ph_u8 g_comm_out[2 + NUM_SCRIPTS * 4];
#pragma bss-name (pop)
static ph_u16 crc;

static void crc_add (ph_u8 b)
{
    ph_u8 i;

    crc ^= (ph_u16) b << 8;
    for (i = 0; i < 8; ++i)
        crc = (ph_u16) (crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1);
}

static void crc_text (const char *s)
{
    while (*s)
        crc_add ((ph_u8) *s++);
    crc_add (0);
}
#endif

/* packed data loaded to end at end (its address in its last word),
 * unpacked in place to dst */
static void load_packed (ph_u16 dst, ph_u16 end)
{
#ifndef COMM_AUTO
    portrait_ok = 0;                /* (the lander's reports, the credits:
                                     * at $E000) */
#endif
    while (disk_load (file_name, 0) != 0)
        ;                           /* (the resident loader asks again) */
    comm_unpack ((void *) dst, *(void **) (end - 2));
}

static void load_bank (ph_u8 b)
{
    file_name[0] = 't';
    file_name[1] = (char) ('0' + cur_script / 10);
    file_name[2] = (char) ('0' + cur_script % 10);
    file_name[3] = (char) ('0' + b);
    file_name[4] = 0;
#ifndef COMM_AUTO
    if (comm_split)                 /* (no split while it loads: the */
        VIC[0x11] = 0x0B;           /* screen in one mode, half wrong) */
#endif
    while (disk_load (file_name, 0) != 0)
        ;
    comm_unpack_io ((void *) COMM_TBANK_BUF,
            *(void **) (COMM_TLOAD_END - 2));
    cur_bank = b;
#ifndef COMM_AUTO
    if (comm_split)
        VIC[0x11] = 0x1B;
#endif
}

static void load_script (ph_u8 s)
{
    if (s == cur_script)
        return;
    file_name[0] = 'c';
    file_name[1] = (char) ('0' + s / 10);
    file_name[2] = (char) ('0' + s % 10);
    file_name[3] = 0;
    MUS_STOP ();                    /* (its tune may be in the slot) */
#ifdef COMM_AUTO
    load_packed (COMM_SLOT, COMM_SLOT_END + COMM_MARGIN);
#else
    {
        /* the portrait first (tools/mkcomm.py: its start before the
         * overlay's), then the overlay over the file */
        const ph_u8 *o;

        if (comm_split)
            portrait_off ();
        while (disk_load (file_name, 0) != 0)
            ;
        o = *(const ph_u8 **) (COMM_SLOT_END + COMM_MARGIN - 2);
        comm_unpack (PORTRAIT, *(void **) (o - 2));
        comm_unpack ((void *) COMM_SLOT, (void *) o);
        portrait_ok = 1;
    }
#endif
    comm_expand ((ph_u8 *) OVL->player, OVL->ptok, OVL->pend);
    cur_script = s;
    cur_bank = 0xFF;
    n_phrases = OVL->index[0] | (ph_u16) OVL->index[1] << 8;
}

static const ph_u8 *entry (COUNT index)
{
    return OVL->index + 2 + (index - 1) * 3;
}

const char *comm_text (COUNT index)
{
    const ph_u8 *e;
    ph_u8 b;
    ph_u16 off;

    if (index < 1 || index > n_phrases)
        return "";
    e = entry (index);
    b = (ph_u8) (e[0] & 0x7F);
    off = e[1] | (ph_u16) e[2] << 8;
    if (b == COMM_PLAYER_BANK)
        return OVL->player + off;
    if (b != cur_bank)
        load_bank (b);
    comm_phrase ((ph_u8 *) COMM_PHRASE,
            (const ph_u8 *) COMM_TBANK_BUF + off);
    return (const char *) COMM_PHRASE;
}

#ifndef COMM_AUTO
/* --- the portrait (C64FULLUQMPORT.md section 7.9) --------------------- */

/* the script's (tools/mkportraits.py: 32 x 13 cells, the bitmap, the
 * colours, the colour RAM, the background), unpacked to PORTRAIT ($E000,
 * the bitmap's) by load_script, set out there in the middle of rows
 * 0-12, black left and right; row 13 black (the IRQ's split: irq_c64.s) */
#define P_COLS 32
#define P_ROWS 13

static void portrait_show (void)
{
    static ph_u8 r, *b;
    static const ph_u8 *c;

    if (!portrait_ok)
        return;                     /* (not since the script's load) */
    portrait_ok = 0;                /* (set out: it is no more) */
    VIC[0x11] = 0x0B;               /* off while it is drawn */
    c = PORTRAIT + P_COLS * P_ROWS * 8;
    for (r = 0; r < P_ROWS; ++r)
    {
        memcpy (SCR + r * 40 + 4, c, P_COLS);
        b = COL + r * 40;
        memset (b, C_BLACK, 4);
        memcpy (b + 4, c + P_COLS * P_ROWS, P_COLS);
        memset (b + 36, C_BLACK, 4);
        c += P_COLS;
    }
    comm_bg = c[P_COLS * P_ROWS];
    r = P_ROWS;
    do                              /* (the last row first: up) */
    {
        --r;
        b = PORTRAIT + r * 320;
        memmove (b + 32, PORTRAIT + r * 256, 256);
        memset (b, 0xFF, 32);       /* %11: the colour RAM's black */
        memset (b + 288, 0xFF, 32);
    } while (r);
    memset (PORTRAIT + P_ROWS * 320, 0xFF, 320);
    memset (COL + P_ROWS * 40, C_BLACK, 40);
    win_top = 14;
    win_bot = 19;
    resp_top = 20;
    resp_bot = 24;
    clear_rows (P_ROWS, 24);
    comm_split = 1;
    VIC[0x11] = 0x1B;
}

/* the text screen again (the window's rows as before; rows 0-13 clear) */
static void portrait_off (void)
{
    ph_u8 f, on = (ph_u8) (VIC[0x11] & 0x10);  /* (as the caller has it) */

    VIC[0x11] = 0x0B;
    comm_split = 0;
    f = frame_count;
    while ((ph_u8) (frame_count - f) < 2)
        ;                           /* (the split's last frame) */
    win_top = 2;
    win_bot = 15;
    resp_top = 17;
    resp_bot = 24;
    clear_rows (0, P_ROWS);
    VIC[0x11] = (ph_u8) (0x0B | on);
}
#endif

ph_u8 comm_joins (COUNT index)
{
    return (ph_u8) (index >= 1 && index <= n_phrases
            && !(entry (index)[0] & 0x80));
}

/* --- the alien's words since the last response ------------------------ */

/* comm.c's conversation summary (DoConvSummary, cancel) and replay
 * (SelectReplay, left): the track's subtitles, the alien's words since
 * the player's last response (StopTrack empties it), shown again in the
 * window, paged by fire.  The log: strings, each with its NUL: a phrase's
 * index as two bytes with bit 7 set (7 bits each), or the words
 * themselves (a name, a number); a speech longer than LOG_SIZE: its
 * start */
extern ph_u8 _LOWBSS_RUN__[], _LOWBSS_SIZE__[];     /* (prg.cfg) */
#ifndef COMM_AUTO
#define LOG_SIZE 255
#pragma bss-name (push, "LOWBSS")
static char log_buf[LOG_SIZE];
#pragma bss-name (pop)
static ph_u8 log_len;
static ph_u8 log_off;               /* (full, or shown again: no more) */

static void log_add (const char *s)
{
    static char code[3];
    static ph_u8 n;

    if (comm_say_index)
    {
        code[0] = (char) (0x80 | comm_say_index >> 7);
        code[1] = (char) (0x80 | (comm_say_index & 0x7F));
        s = code;
        comm_say_index = 0;
    }
    if (log_off)
        return;
    n = (ph_u8) (strlen (s) + 1);
    if (n > (ph_u8) (LOG_SIZE - log_len))
    {
        log_off = 1;
        return;
    }
    memcpy (log_buf + log_len, s, n);
    log_len += n;
}

static void history (void)
{
    static ph_u8 i;
    static const char *s;
    static COUNT ix;

    log_off = 1;
    win_clear ();
    for (i = 0; i < log_len; i += (ph_u8) (strlen (s) + 1))
    {
        s = log_buf + i;
        if (*s & 0x80)
        {
            ix = (COUNT) ((s[0] & 0x7F) << 7 | (s[1] & 0x7F));
            comm_say (comm_text (ix), comm_joins (ix));
        }
        else
            comm_say (s, 1);
    }
    win_flush ();
}
#endif

/* --- the runtime's other hooks (commrt64.h) --------------------------- */

void comm_say (const char *s, ph_u8 join)
{
#ifdef COMM_AUTO
    crc_text (s);
    comm_say_index = 0;
#else
    log_add (s);
#endif
    if (!join)
        win_paragraph ();
    win_text (s);
}

void comm_segue (void)
{
    win_flush ();
}

void comm_colormap (ph_u8 index)
{
    (void) index;
}

TimeCount GetTimeCounter (void)
{
    return (TimeCount) frame_count * 17;    /* ONE_SECOND 840: 16.8 */
}

void SleepThread (TimeCount t)
{
#ifndef COMM_AUTO
    ph_u8 f = frame_count, n = (ph_u8) (t / 17);

    while ((ph_u8) (frame_count - f) < n)
        ;
#else
    (void) t;
#endif
}

BOOLEAN AnyButtonPress (BOOLEAN check_special)
{
    (void) check_special;
    return (BOOLEAN) (keys () != 0);
}

/* --- the responses ----------------------------------------------------- */

static const char *resp_text[COMM_MAX_RESPONSES];
static ph_u8 resp_lines[COMM_MAX_RESPONSES];

/* the lines s takes wrapped to w (as resp_draw draws it) */
static ph_u8 wrap_lines (const char *s, ph_u8 w)
{
    ph_u8 n = 1, x = 0, l;
    const char *p;

    for (;;)
    {
        while (*s == ' ' || *s == 13)
            ++s;
        if (!*s)
            return n;
        for (p = s; *p && *p != ' ' && *p != 13; ++p)
            ;
        l = (ph_u8) (p - s > w ? w : p - s);
        if (x && x + l > w)
        {
            ++n;
            x = 0;
        }
        x = (ph_u8) (x + l + 1);
        s += l;
    }
}

/* s wrapped to RESP_W from row y, at most to RESP_BOT; the next row */
static ph_u8 resp_draw (const char *s, ph_u8 y, ph_u8 col)
{
    ph_u8 x = 0, l, i;
    const char *p;

    for (;;)
    {
        while (*s == ' ' || *s == 13)
            ++s;
        if (!*s)
            return (ph_u8) (y + 1);
        for (p = s; *p && *p != ' ' && *p != 13; ++p)
            ;
        l = (ph_u8) (p - s > RESP_W ? RESP_W : p - s);
        if (x && x + l > RESP_W)
        {
            ++y;
            x = 0;
        }
        if (y > RESP_BOT)
            return y;
        for (i = 0; i < l; ++i)
            put ((ph_u8) (RESP_X + x + i), y, (ph_u8) s[i], col);
        x = (ph_u8) (x + l + 1);
        s += l;
    }
}

static void resp_show (ph_u8 n, ph_u8 sel)
{
    ph_u8 top = 0, y, i, h;

    /* the first response shown: the chosen one's last line on screen */
    for (;;)
    {
        for (h = 0, i = top; i <= sel; ++i)
            h = (ph_u8) (h + resp_lines[i]);
        if (h <= RESP_BOT - RESP_TOP + 1 || top == sel)
            break;
        ++top;
    }
    clear_rows (RESP_TOP, RESP_BOT);
    y = RESP_TOP;
    if (top)
        put (1, RESP_TOP, 0x1E, C_GREY);    /* (an up arrow: more) */
    for (i = top; i < n && y <= RESP_BOT; ++i)
    {
        if (i == sel)
            put (1, y, 0x3E, C_WHITE);
        y = resp_draw (resp_text[i], y, i == sel ? C_WHITE : C_GREY);
    }
    if (i < n || y > RESP_BOT + 1)
        put (1, RESP_BOT, 0x3C, C_GREY);    /* '<': more below */
}

ph_u8 comm_choose (void)
{
    ph_u8 n = comm_n_resp, i, sel = 0, j, held = 0;

    win_flush ();
    for (i = 0; i < n; ++i)
    {
        resp_text[i] = comm_resp_str[i] ? (const char *) comm_resp_str[i]
                : comm_text (comm_resp_ref[i]);
        resp_lines[i] = wrap_lines (resp_text[i], RESP_W);
    }
#ifdef COMM_AUTO
    for (i = 0; i < n; ++i)
        crc_text (resp_text[i]);
    sel = comm_auto_pick (auto_turn, auto_pass, n);
    ++auto_turn;
    ++auto_turns;
    crc_add (sel);
#else
    if (auto_play)
    {
        sel = comm_auto_pick (auto_turn, 0, n);
        ++auto_turn;
        goto picked;
    }
    resp_show (n, sel);
    wait_release ();
    for (;;)
    {
        j = keys ();
        if (j & IN_FIRE)
        {
            SFX (SFX_OK);           /* (UQM's comm.c menu sounds) */
            break;
        }
        if ((j & IN_LEFT) || ((j & IN_BACK)
                && (g_uqm.activity & 0xFF) != WON_LAST_BATTLE))
        {   /* the alien's words again (comm.c: replay, summary) */
            history ();
            wait_release ();
            continue;
        }
        if (j & (IN_UP | IN_DOWN))
        {
            if (!held || held > 12)
            {
                SFX (SFX_MOVE);
                if ((j & IN_UP) && sel)
                    --sel;
                else if ((j & IN_DOWN) && sel + 1 < n)
                    ++sel;
                resp_show (n, sel);
            }
            if (held < 255)
                ++held;
            j = frame_count;
            while (frame_count == j)
                ;
        }
        else
            held = 0;
    }
    wait_release ();
picked:
#endif
    clear_rows (RESP_TOP, RESP_BOT);
#ifndef COMM_AUTO
    log_len = log_off = 0;          /* (StopTrack: a new speech) */
#endif
    /* the player's words, then the alien's again */
    win_clear ();
    j = win_color;
    win_color = C_GREY;
    win_text (resp_text[sel]);
    win_flush ();
    win_color = j;
    win_newline ();
    return sel;
}

/* --- the encounter (encount.c InitEncounter) --------------------------- */

static ph_u8 init_encounter (void)
{
    res_battle *c = &g_res.u.camp;
    ph_u8 i;

#ifdef COMM_AUTO
    return HAIL;
#else
    if (auto_play)
        return (ph_u8) (c->flags & RBF_TALK ? HAIL : ATTACK);
#endif
#ifdef MUS_MODE
    mus_start (comm_alert_tune);    /* encount.c: the red alert, to its */
    mus_wait ();                    /* end first */
#endif
    win_clear ();
    clear_rows (RESP_TOP, RESP_BOT);
    win_color = C_WHITE;
    win_text ("You have encountered:");
    win_flush ();
    win_newline ();
    win_newline ();
    for (i = 0; i < c->n && i < WIN_BOT - WIN_TOP - 2; ++i)
        if (c->race[i] < NUM_AVAILABLE_RACES)
            print (6, wy++, fleet_name[c->race[i]], fleet_color[c->race[i]]);
    if (c->infinite)
        print (6, wy, "and more, without end", C_LTGREY);
    print (RESP_X, RESP_TOP, "Converse", C_WHITE);
    print (RESP_X, RESP_TOP + 1, "Attack", C_GREY);
    for (i = 0;;)
    {
        put (1, (ph_u8) (RESP_TOP + i), 0x3E, C_WHITE);
        put (1, (ph_u8) (RESP_TOP + 1 - i), ' ', C_WHITE);
        wait_release ();
        while (!(keys () & (IN_FIRE | IN_UP | IN_DOWN)))
            ;
        if (keys () & IN_FIRE)
            break;
        i = (ph_u8) (keys () & IN_DOWN ? 1 : 0);
        print (RESP_X, RESP_TOP, "Converse", i ? C_GREY : C_WHITE);
        print (RESP_X, RESP_TOP + 1, "Attack", i ? C_WHITE : C_GREY);
    }
    wait_release ();
    clear_rows (RESP_TOP, RESP_BOT);
    win_clear ();
    return i ? ATTACK : HAIL;
}

/* --- the conversation (comm.c InitCommunication) ----------------------- */

/* init_race: the script and its LOCDATA */
static LOCDATA *init_race (ph_u8 which)
{
    ph_u8 s = conv_script[which];

    if (which == COMMANDER_CONVERSATION && GET_GAME_STATE (STARBASE_AVAILABLE))
        s = S_STARBASE;
    else if (which == SPATHI_CONVERSATION
            && (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) & (1 << 7)))
        s = S_SPAHOME;
#ifndef COMM_AUTO
    if (!portrait_ok)
        cur_script = 0xFE;          /* (loaded again for its portrait) */
#endif
    load_script (s);
    win_color = script_color[s];
    title (script_title[s], win_color);
    return OVL->init ();
}

/* 1: a battle follows (its ships in g_res.u.camp) */
static ph_u8 init_communication (ph_u8 which)
{
    ph_u8 status;
    LOCDATA *loc;

#ifndef COMM_AUTO
    log_len = log_off = 0;          /* (a new conversation) */
#endif
    if (which > INVALID_CONVERSATION)
        which = INVALID_CONVERSATION;
    if (which == URQUAN_DRONE_CONVERSATION)
    {
        status = URQUAN_DRONE_SHIP;
        which = URQUAN_CONVERSATION;
    }
    else
    {
        if (which == YEHAT_REBEL_CONVERSATION)
        {
            status = YEHAT_REBEL_SHIP;
            which = YEHAT_CONVERSATION;
        }
        else
        {
            status = comm_ship[which];
            if (status >= YEHAT_REBEL_SHIP)
                status = HUMAN_SHIP;
        }
        ActivateStarShip (status, SPHERE_TRACKING);
        /* BuildBattle (NPC_PLAYER_NUM): the ships are the caller's
         * g_res.u.camp; none, no battle */
        if ((which == ORZ_CONVERSATION
                || (which == TALKING_PET_CONVERSATION
                && (!GET_GAME_STATE (TALKING_PET_ON_SHIP)
                || LOBYTE (g_uqm.activity) == IN_LAST_BATTLE))
                || (which != CHMMR_CONVERSATION
                && which != SYREEN_CONVERSATION))
                && !g_res.u.camp.n)
            SET_GAME_STATE (BATTLE_SEGUE, 0);
    }
    loc = init_race (status != YEHAT_REBEL_SHIP ? which
            : YEHAT_REBEL_CONVERSATION);
    win_clear ();
    if (!GET_GAME_STATE (BATTLE_SEGUE))
        status = HAIL;
    else if (init_encounter () == HAIL)
    {
        SET_GAME_STATE (BATTLE_SEGUE, 0);
        status = HAIL;
    }
    else
    {
        status = ATTACK;
        SET_GAME_STATE (BATTLE_SEGUE, 1);
    }
    if (status == HAIL)
    {
        MUS_START (OVL->tune);      /* comm.c: the alien's song */
#ifndef COMM_AUTO
        portrait_show ();
        win_clear ();
#endif
        comm_hail (loc);
        win_flush ();
        if (wx || wy != WIN_TOP)
            win_more ();            /* the last words read */
    }
    else
        comm_no_hail (loc);

    if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
        return 0;
    if (LOBYTE (g_uqm.activity) == IN_LAST_BATTLE
            && (comm_glob_flags & CYBORG_ENABLED))
        g_res.u.camp.n = 0;
    SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0);
    if (GET_GAME_STATE (BATTLE_SEGUE) && g_res.u.camp.n)
        return 1;
    SET_GAME_STATE (BATTLE_SEGUE, 0);
    return 0;
}

/* --- going on ---------------------------------------------------------- */

#ifndef COMM_AUTO
static void game_over (void);
#define CHECK_OVER() if (g_uqm.crew_enlisted == 0xFFFF) game_over ()
#else
#define CHECK_OVER()
#endif

/* to the battle; it goes back to g_res.u.camp.back */
static void to_battle (void)
{
    res_battle *c = &g_res.u.camp;

    CHECK_OVER ();                  /* (a conversation's end: the Ur-Quan's) */

    VIC[0x11] = 0x0B;
    /* battle.c RunAwayAllowed (IN_ENCOUNTER: always here; a test's
     * RBF_AUTO kept) */
    c->flags &= RBF_AUTO;
    if (GET_GAME_STATE (STARBASE_AVAILABLE) && !GET_GAME_STATE (BOMB_CARRIER))
        c->flags |= RBF_RUN;
    if (GET_GAME_STATE (PROBE_ILWRATH_ENCOUNTER))
        c->flags |= RBF_NO_CLOAK;   /* (ilwrath.c's intelligence) */
    c->over = RB_NONE;
    c->killed = 0;
    g_res.battle = RES_BATTLE_CAMP;
    g_res.next = PRG_ID_BATTLE;
    g_res.prev = PRG_ID_COMM;
    res_switch ();
}

/* back with no battle: as a battle not fought (camp_back takes it) */
static void to_back (void)
{
    res_battle *c = &g_res.u.camp;

    CHECK_OVER ();

    VIC[0x11] = 0x0B;
    c->over = RB_NONE;
    c->killed = 0;
    g_res.battle = RES_BATTLE_CAMP;
    g_res.next = c->back;
    g_res.prev = PRG_ID_COMM;
    res_switch ();
}

/* comm.c RaceCommunication, the npc queue's conversation: its race's,
 * then its ends there */
static void race_communication (void)
{
    ph_u8 race = g_res.u.camp.race[0], battle;

    if (LOBYTE (g_uqm.activity) == IN_LAST_BATTLE)
    {
        /* the Talking Pet's, the Sa-Matra's ship: its battle, then the
         * end (back in ORBIT: WON_LAST_BATTLE) */
        g_res.u.camp.n = 0;
        g_res.u.camp.infinite = 0;
        camp_add (SAMATRA_SHIP, 0);
        if (init_communication (TALKING_PET_CONVERSATION))
            to_battle ();
        if (!(g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
                && g_uqm.crew_enlisted != 0xFFFF)
            g_uqm.activity = WON_LAST_BATTLE;
        to_back ();
    }

    battle = init_communication (g_res.u.camp.n && race < NUM_AVAILABLE_RACES
            ? race_comm[race] : INVALID_CONVERSATION);
    if (g_uqm.activity & (CHECK_ABORT | CHECK_LOAD))
        to_back ();
    if (race == CHMMR_SHIP)
        g_res.u.camp.n = 0;
    if (LOBYTE (g_uqm.activity) == IN_INTERPLANETARY && race == SLYLANDRO_SHIP
            && !battle)
        g_res.u.camp.n = 0;         /* (the destruct code) */
    if (battle)
        to_battle ();
    to_back ();
}

/* starbase.c VisitStarBase: its conversations, its menu (the outfit
 * and the shipyard: the overlay "sb").  g_uqm.comm_step: 0 the start,
 * 1 back from the Ilwrath's battle */
/* DoTimePassage: two weeks, the screen dark a moment */
static void time_passage (void)
{
    VIC[0x11] = 0x0B;
    MoveGameClockDays (14);         /* LOST_DAYS */
    SleepThread (ONE_SECOND);
    VIC[0x11] = 0x1B;
}

#ifndef COMM_AUTO                   /* (its check: the scripts alone) */
/* the starbase's overlay "sb" (game/sbovl64.c) or the ship's menu's
 * "mn" (game/menuovl64.c) into the slot, run: its answer (SBR_*) */
static ph_u8 run_sb (ph_u8 what)
{
    file_name[0] = what >= SB_RUN_MENU ? 'm' : 's';
    file_name[1] = what >= SB_RUN_MENU ? 'n' : 'b';
    file_name[2] = 0;
    if (comm_split)
        portrait_off ();
    MUS_STOP ();                    /* (a tune in the slot) */
    load_packed (COMM_SLOT, COMM_SLOT_END + COMM_MARGIN);
    cur_script = 0xFE;              /* (the next script loaded again; the
                                     * text bank's buffer may hold a
                                     * saved game) */
    return ((const sb_ovl *) COMM_SLOT)->run (what);
}

static void dispatch (ph_u8 r);

/* DoStarBase: the starbase overlay's menu (UQM's picture, the menu on
 * its left: sbovl64.c base_menu, which runs Outfit and Shipyard), the
 * commander and the game's menu from here; the check (auto_play): the
 * overlay's rule once, then away */
ph_u8 sb_sel;                       /* (the overlay's: the item chosen) */
ph_u8 sb_scr;                       /* (the overlay's bitmap screen shown,
                                     * for the checks: tools/vicecamp.py) */
/* ultoa linked here, as before the menu went: the overlays share it
 * (tools/mkcomm.py links them against this program's labels first) */
const void *const comm_keep_ultoa = (const void *) ultoa;

static void starbase_menu (void)
{
    static ph_u8 j;

    sb_sel = 0;
    for (;;)
    {
        if (auto_play)
        {
            run_sb (SB_RUN_AUTO);
            break;
        }
        j = run_sb (SB_RUN_BASE);
        if (j == SBR_TALK)
        {
            init_communication (COMMANDER_CONVERSATION);
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0xFF);
        }
        else if (j == SBR_GAME)
        {
            /* (outfit.c's OUTFIT_SAVELOAD: a game loaded, or quit, goes
             * from here) */
            j = run_sb (SB_RUN_GAME);
            if (j != SBR_BACK)
                dispatch (j);
        }
        else
            break;
    }
    SET_GAME_STATE (STARBASE_VISITED, 0);
}
#endif

static void visit_starbase (void)
{
    res_battle *c = &g_res.u.camp;

    if (g_uqm.comm_step == 0)
    {
        if (GET_GAME_STATE (CHMMR_BOMB_STATE) == 2)
        {
            if (!GET_GAME_STATE (STARBASE_AVAILABLE))
            {
                /* starcon.c: InstallBombAtEarth */
                time_passage ();
                SET_GAME_STATE (CHMMR_BOMB_STATE, 3);
                goto done;
            }
            SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0xFF);
        }
        if (!GET_GAME_STATE (STARBASE_AVAILABLE))
        {
            c->n = 0;
            init_communication (COMMANDER_CONVERSATION);
            if (!GET_GAME_STATE (PROBE_ILWRATH_ENCOUNTER))
                goto done;
            /* an Ilwrath answers the Ur-Quan probe's broadcast */
            c->n = 0;
            c->infinite = 0;
            camp_add (ILWRATH_SHIP, 7);
            if (init_communication (ILWRATH_CONVERSATION))
            {
                g_uqm.comm_step = 1;
                c->back = PRG_ID_COMM;
                to_battle ();
            }
        }
        g_uqm.comm_step = 1;
    }
    if (g_uqm.comm_step == 1 && !GET_GAME_STATE (STARBASE_AVAILABLE))
    {
        /* after the Ilwrath: about to ally */
        init_communication (COMMANDER_CONVERSATION);
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0xFF);
    }
    if (GET_GAME_STATE (MOONBASE_ON_SHIP)
            || GET_GAME_STATE (CHMMR_BOMB_STATE) == 2)
    {
        /* the starbase available at last, or the bomb installed: the
         * commander at once, two weeks later */
        time_passage ();
        init_communication (COMMANDER_CONVERSATION);
        SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0xFF);
    }
#ifndef COMM_AUTO
    starbase_menu ();
#endif
done:
    /* CleanupAfterStarBase (ORBIT's, as it gets back: out into the
     * system) */
    SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0);
    g_uqm.comm_step = 0;
    c->n = 0;
    c->back = PRG_ID_ORBIT;
    to_back ();
}

#ifndef COMM_AUTO
/* --- the ship's menu, the end, the title (C64FULLUQMPORT.md §7.12-15) --- */

/* back to the program that called the menu: it goes on as it was */
static void menu_back (void)
{
    VIC[0x11] = 0x0B;
    g_res.battle = RES_BATTLE_NONE;
    g_uqm.comm = COMM_MENU;
    g_res.next = g_res.u.camp.back;
    g_res.prev = PRG_ID_COMM;
    res_switch ();
}

/* a new game: the intro (starcon.c StartGame: Introduction; SLIDES,
 * a test's at once), then HYPER makes it */
static void new_game (void)
{
    res_slides *sl = &g_res.u.slides;

    VIC[0x11] = 0x0B;
    g_res.game_ok = 0;
    g_res.battle = RES_BATTLE_NONE;
    sl->which = RSL_INTRO;
    sl->back = PRG_ID_HYPER;
    sl->flags = (ph_u8) (auto_play ? RSLF_AUTO : 0);
    g_res.next = PRG_ID_SLIDES;
    g_res.prev = PRG_ID_COMM;
    res_switch ();
}

/* a saved game loaded: on in its program, as back from the menu (at the
 * starbase: its menu, COMM started again: no deeper on the stack when a
 * game is loaded at the starbase's menu) */
static void resume (void)
{
    res_battle *c = &g_res.u.camp;

    g_res.game_ok = 1;
    c->n = 0;
    c->infinite = 0;
    c->flags = 0;
    if (c->back == PRG_ID_COMM)
    {
        VIC[0x11] = 0x0B;
        g_uqm.comm = COMM_STARBASE;
        g_uqm.comm_step = 1;
        g_res.battle = RES_BATTLE_NONE;
        g_res.next = PRG_ID_COMM;
        g_res.prev = PRG_ID_COMM;
        res_switch ();
    }
    menu_back ();
}

/* a device's effect (devices.c, comm.c RaceCommunication's "fake load"
 * and the Sun Device's Chmmr): the encounter's conversation, then back
 * to the flight, which goes on as it was */
static void device_effect (void)
{
    if (g_uqm.crew_enlisted == 0xFFFF)
        game_over ();
    if (g_uqm.activity & START_ENCOUNTER)
    {
        init_communication (g_uqm.comm);
        g_uqm.activity &= (ph_u16) ~START_ENCOUNTER;
        if (g_uqm.crew_enlisted == 0xFFFF)
            game_over ();
    }
    menu_back ();
}

static void dispatch (ph_u8 r)
{
    if (r == SBR_MELEE)
    {                               /* SuperMelee, from disk 2 */
        g_res.melee_ok = 0;
        g_res.next = PRG_ID_MELEE;
        g_res.prev = PRG_ID_COMM;
        res_switch ();
    }
    if (r == SBR_NEW)
        new_game ();
    if (r == SBR_LOADED)
        resume ();
    if (r == SBR_DEVICE)
        device_effect ();
    menu_back ();
}

/* the flagship lost (starcon.c: the crew ~0): the Kohr-Ah's last words
 * if they won, the end, the title */
static void game_over (void)
{
    res_battle *c = &g_res.u.camp;

    if (auto_play)
        new_game ();                /* (a test's: as before, a new game) */
    if (GET_GAME_STATE (KOHR_AH_KILLED_ALL))
    {
        c->n = 0;
        init_communication (BLACKURQ_CONVERSATION);
    }
    g_res.game_ok = 0;
    dispatch (run_sb (SB_RUN_OVER));
}
#endif

#ifndef COMM_AUTO
/* --- the lander's reports (C64FULLUQMPORT.md §7.8) --------------------- */

/* COMM_REPORT: g_res.u.lrep's reports (the files lrep<b>, made by
 * tools/mklrep.py: data/lrep64.h says where each table is), each paged
 * in the window as UQM's MakeReport; then back to ORBIT */
static void show_reports (void)
{
    res_lrep *r = &g_res.u.lrep;
    const char *t;
    ph_u8 i, j, d;

    title ("Lander Report", C_LTGREEN);
    win_color = C_LTGREEN;
    for (i = 0; i < r->n && i < RES_LREP_MAX; ++i)
    {
        d = r->disc[i];
        if (!d || d >= sizeof lrep_bank)
            continue;
        file_name[0] = 'l';
        file_name[1] = 'r';
        file_name[2] = 'e';
        file_name[3] = 'p';
        file_name[4] = (char) ('0' + lrep_bank[d]);
        file_name[5] = 0;
        load_packed (COMM_TEXT_BUF, COMM_TEXT_BUF + COMM_BANK + COMM_MARGIN);
        cur_bank = 0xFF;            /* (the text buffer is the report's) */
        t = (const char *) COMM_TEXT_BUF + lrep_off[d];
        for (j = r->index[i]; j; --j)
            t += strlen (t) + 1;
        win_clear ();
        for (; *t; ++t)
            if (*t == 13)
            {                       /* (its lines kept) */
                win_flush ();
                win_newline ();
            }
            else
                win_char ((ph_u8) *t);
        win_flush ();
        win_more ();
    }
    VIC[0x11] = 0x0B;
    g_res.battle = RES_BATTLE_NONE;
    g_res.next = g_res.u.camp.back;
    g_res.prev = PRG_ID_COMM;
    res_switch ();
}
#endif

#ifndef COMM_AUTO
/* --- the end (starcon.c: Victory's slides, then Credits (TRUE)) -------- */

/* credits.c OutTakes: the races' last words (WON_LAST_BATTLE) */
static const ph_u8 outtakes[] =
{
    ZOQFOTPIK_CONVERSATION, TALKING_PET_CONVERSATION, ORZ_CONVERSATION,
    UTWIG_CONVERSATION, THRADD_CONVERSATION, SUPOX_CONVERSATION,
    SYREEN_CONVERSATION, SHOFIXTI_CONVERSATION, PKUNK_CONVERSATION,
    YEHAT_CONVERSATION, DRUUGE_CONVERSATION, URQUAN_CONVERSATION,
    VUX_CONVERSATION, BLACKURQ_CONVERSATION, ARILOU_CONVERSATION
};

/* the credits (the file "credits": tools/mklrep.py), rolled up from
 * the bottom a line each 1/3 s, fire to end them; then the title */
/* name loaded (to addr, 0: its own), "Insert ..." asked until it is
 * there (a test's too: tools/viceend.py puts the disk in and presses) */
static void ask_disk (const char *s, const char *name, ph_u16 addr)
{
    for (;;)
    {
        if (g_res.fast)
            g_res.fast |= 0x80;     /* (another disk: game/drive.s) */
        if (disk_load (name, addr) == 0)
            break;
        clear_rows (0, 24);
        print (5, 11, s, C_WHITE);
        print (5, 13, "and press fire.", C_GREY);
        wait_release ();
        while (!(keys () & IN_FIRE))
            ;
        wait_release ();
        clear_rows (0, 24);
    }
}

static void the_end (void)
{
    const ph_u8 *t;
    ph_u8 i, k;

    g_uqm.activity = WON_LAST_BATTLE;
    for (i = 0; i < sizeof outtakes; ++i)
    {
        g_res.u.camp.n = 0;
        g_res.u.camp.infinite = 0;
        init_communication (outtakes[i]);
    }
    /* the credits: on disk 2 (the game disk's room went to the
     * starbase's picture) */
    memcpy (file_name, "credits", 8);
    portrait_ok = 0;
    ask_disk ("Insert disk 2 (the story disk)", file_name, 0);
    comm_unpack ((void *) COMM_TEXT_BUF, *(void **) (COMM_TEXT_BUF
            + COMM_BANK + COMM_MARGIN - 2));
    cur_bank = 0xFF;
    clear_rows (0, 24);
    wait_release ();
    for (t = (const ph_u8 *) COMM_TEXT_BUF, k = 0; k < 25; )
    {
        memmove (SCR, SCR + 40, 24 * 40);
        memmove (COL, COL + 40, 24 * 40);
        clear_rows (24, 24);
        if (*t == 0xFF)
            ++k;                    /* (the last ones go up and out) */
        else
        {
            print (0, 24, (const char *) t + 1, *t ? C_YELLOW : C_LTGREY);
            t += strlen ((const char *) t + 1) + 2;
        }
        for (i = 0; i < 17; ++i)
        {
            if (keys () & IN_FIRE)
                k = 25;
            SleepThread (17);       /* (a frame) */
        }
    }
    /* the game disk back (its sign: SOLARSYS's overlay ssfl2, as the
     * ship's menu's menuovl64.c insert_disk) */
    ask_disk ("Insert disk 1 (the game disk)", "ssfl2", COMM_TEXT_BUF);
    g_res.game_ok = 0;
    dispatch (run_sb (SB_RUN_TITLE));
}
#endif

#ifdef COMM_AUTO
/* each script from a new game, the responses by rule */
static void comm_auto (void)
{
    ph_u8 s;

    for (s = 0; s < NUM_SCRIPTS; ++s)
    {
        crc = 0xFFFF;
        auto_turns = 0;
        for (auto_pass = 0; auto_pass < COMM_AUTO_PASSES; ++auto_pass)
        {
            uqm_new_game ();
            g_res.u.camp.n = 0;
            if (s == S_STARBASE)    /* (its game: allied, as the
                                     * commander's script leaves it) */
            {
                SET_GAME_STATE (STARBASE_AVAILABLE, 1);
                SET_GAME_STATE (STARBASE_MONTH, g_uqm.month_index);
                SET_GAME_STATE (STARBASE_DAY, g_uqm.day_index);
            }
            auto_turn = 0;
            load_script (s);
            win_color = script_color[s];
            title (script_title[s], win_color);
            win_clear ();
            comm_hail (OVL->init ());
        }
        g_comm_out[2 + s * 4] = (ph_u8) crc;
        g_comm_out[3 + s * 4] = (ph_u8) (crc >> 8);
        g_comm_out[4 + s * 4] = (ph_u8) auto_turns;
        g_comm_out[5 + s * 4] = (ph_u8) (auto_turns >> 8);
    }
    g_comm_out[1] = 0x4D;           /* 'M' */
    g_comm_out[0] = 0x43;           /* 'C' */
    for (;;)
        ;
}
#endif

int main (void)
{
    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    /* the low RAM's variables (LOWBSS: irq_install zeroes it only with
     * the battles' code) */
    memset (_LOWBSS_RUN__, 0, (ph_u16) _LOWBSS_SIZE__);
    in_init ();
    screen_init ();
#ifdef COMM_AUTO
    comm_auto ();
#else
    auto_play = (ph_u8) (g_res.u.camp.flags & RBF_AUTO);
#endif
#ifndef COMM_AUTO
    if (!g_res.game_ok)
        dispatch (run_sb (SB_RUN_TITLE));   /* no game: the title */
    if (g_res.prev == PRG_ID_BATTLE && g_res.battle == RES_BATTLE_CAMP)
        camp_back ();               /* back from a battle of ours (the
                                     * starbase's Ilwrath) */
    /* the flagship lost: in a battle (BATTLE comes here), to the
     * Kohr-Ah's last cleansing (HYPER, SOLARSYS) */
    if (g_uqm.crew_enlisted == 0xFFFF)
        game_over ();
    if (g_uqm.comm == COMM_MENU)
        dispatch (run_sb (SB_RUN_MENU));
    if (g_uqm.comm == COMM_REPORT)
        show_reports ();
    if (g_uqm.comm == COMM_ENDING)
        the_end ();
#endif
    if (g_uqm.comm == COMM_STARBASE)
        visit_starbase ();
    if (g_uqm.comm == COMM_SHIPS)
        race_communication ();
    if (init_communication (g_uqm.comm))
        to_battle ();
    to_back ();
    return 0;
}
