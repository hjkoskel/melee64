/*
 *  main_starmap.c - the STARMAP mode program (game/res64.h,
 *  C64FULLUQMPORT.md §7.5): the starmap of game/starmap64.c on the hires
 *  bitmap, the cursor, the ship and the autopilot target as sprites.
 *
 *  Joystick (port 2) or cursor keys: the cursor, faster while held;
 *  fire or RETURN: the autopilot target (again: none); + and - (or Z
 *  and X): zoom; / : the search by name (UQM's; not in QuasiSpace):
 *  typing moves the cursor to the first match, / again to the next,
 *  RETURN or fire keeps it, RUN/STOP puts the cursor back; RUN/STOP:
 *  back to the program that opened the map.
 *  Until the game's other programs exist: D, M and Y let a day, 30 days
 *  or a year pass (the events run, the spheres move), T shows every
 *  race's sphere.  With no game in the resident state, a new one.
 *
 *  SM_RCHK: the render check instead (game/smtest64.c): each render's
 *  hash in g_sm_out, then 'S' 'M' (tools/vicesm.sh reads it).
 *
 *  Strict C89.
 */

#include <string.h>

#include "game/res64.h"
#include "game/gstate64.h"
#include "game/starmap64.h"
#include "game/bitmap64.h"
#include "game/smtest64.h"
#include "game/text64.h"
#include "game/input64.h"

extern volatile unsigned char frame_count;  /* irq_c64.s */
void irq_install (void);
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char kb_shift (void);
unsigned char in_keys (void);               /* keys_c64.s */

#define VIC ((volatile unsigned char *) 0xD000)
#define SPR_PTRS ((unsigned char *) 0xC3F8)
#define SPR_DATA ((unsigned char *) 0xC400)  /* 3 sprites, block 16.. */

/* the matrix codes (kbd_c64.s) of the keys used */
#define K_PLUS   40
#define K_MINUS  43
#define K_Z      12
#define K_X      23
#define K_D      18
#define K_M      36
#define K_Y      25
#define K_T      22
#define K_STOP   63
#define K_DEL    0
#define K_RETURN 1
#define K_SLASH  55

/* the search's characters by matrix code (as menuovl64.c's key_char),
 * unshifted; ASCII codes, as the names */
static const unsigned char key_char[64] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0x33, 0x77, 0x61, 0x34, 0x7A, 0x73, 0x65, 0,
    0x35, 0x72, 0x64, 0x36, 0x63, 0x66, 0x74, 0x78,
    0x37, 0x79, 0x67, 0x38, 0x62, 0x68, 0x75, 0x76,
    0x39, 0x69, 0x6A, 0x30, 0x6D, 0x6B, 0x6F, 0x6E,
    0, 0x70, 0x6C, 0x2D, 0x2E, 0, 0, 0x2C,
    0, 0, 0, 0, 0, 0, 0, 0,
    0x31, 0, 0, 0x32, 0x20, 0, 0x71, 0
};

/* the sprites: their shape's rows (3 bytes each) and its centre */
static const unsigned char spr_cursor[9 * 3] =
{
    0x08, 0, 0, 0x08, 0, 0, 0x08, 0, 0, 0, 0, 0, 0xE3, 0x80, 0,
    0, 0, 0, 0x08, 0, 0, 0x08, 0, 0, 0x08, 0, 0
};
static const unsigned char spr_ship[5 * 3] =
{
    0x20, 0, 0, 0x50, 0, 0, 0x88, 0, 0, 0x50, 0, 0, 0x20, 0, 0
};
static const unsigned char spr_auto[7 * 3] =
{
    0x82, 0, 0, 0x44, 0, 0, 0x28, 0, 0, 0, 0, 0, 0x28, 0, 0,
    0x44, 0, 0, 0x82, 0, 0
};
static const unsigned char spr_centre[3] = { 4, 2, 3 };

static void
spr_init (void)
{
    memset (SPR_DATA, 0, 3 * 64);
    memcpy (SPR_DATA, spr_cursor, sizeof spr_cursor);
    memcpy (SPR_DATA + 64, spr_ship, sizeof spr_ship);
    memcpy (SPR_DATA + 128, spr_auto, sizeof spr_auto);
    SPR_PTRS[0] = 16;
    SPR_PTRS[1] = 17;
    SPR_PTRS[2] = 18;
    VIC[0x27] = C_WHITE;
    VIC[0x28] = C_YELLOW;
    VIC[0x29] = C_LTRED;
    VIC[0x17] = 0;                  /* no expansion */
    VIC[0x1D] = 0;
    VIC[0x1C] = 0;                  /* hires */
    VIC[0x1B] = 0;                  /* in front */
}

/* sprite s on map pixel x, y (off the map: hidden) */
static void
spr_at (unsigned char s, ph_i16 x, ph_i16 y, unsigned char *on,
        unsigned char *msb)
{
    ph_u16 sx;

    if (x < 0 || x >= SM_W || y < 0 || y >= SM_H)
        return;
    sx = (ph_u16) (24 + x - spr_centre[s]);
    VIC[s * 2] = (unsigned char) sx;
    VIC[s * 2 + 1] = (unsigned char) (50 + y - spr_centre[s]);
    if (sx > 255)
        *msb |= (unsigned char) (1 << s);
    *on |= (unsigned char) (1 << s);
}

/* the sprites on the cursor, the ship and the autopilot target (after
 * these or the map moved); the ship's blinks (spr_blink) */
static unsigned char spr_on;

static void
spr_place (void)
{
    ph_i16 cx, cy, sx, sy, ax, ay;
    unsigned char msb = 0;

    spr_on = 0;
    sm_markers (&cx, &cy, &sx, &sy, &ax, &ay);
    spr_at (0, cx, cy, &spr_on, &msb);
    spr_at (1, sx, sy, &spr_on, &msb);
    spr_at (2, ax, ay, &spr_on, &msb);
    VIC[0x10] = msb;
}

static void
spr_blink (unsigned char frame)
{
    VIC[0x15] = (unsigned char) ((frame & 16) ? spr_on : spr_on & ~2);
}
#if defined(SM_RCHK) || defined(SM_PROF)
/* CIA #2's timers as one 32-bit cycle counter (A counts cycles, B its
 * underflows) */
#define CIA2 ((volatile unsigned char *) 0xDD00)

static void
cyc_start (void)
{
    CIA2[0x0F] = 0;
    CIA2[0x0E] = 0;
    CIA2[0x04] = CIA2[0x05] = CIA2[0x06] = CIA2[0x07] = 0xFF;
    CIA2[0x0F] = 0x51;
    CIA2[0x0E] = 0x11;
}

static unsigned long
cyc (void)
{
    unsigned char a0, a1, b0, b1, c1;

    do
    {
        b0 = CIA2[0x06];
        b1 = CIA2[0x07];
        a1 = CIA2[0x05];
        a0 = CIA2[0x04];
        c1 = CIA2[0x06];
    } while (b0 != c1 || b1 != CIA2[0x07]);
    return ~((unsigned long) b1 << 24 | (unsigned long) b0 << 16
            | (unsigned) a1 << 8 | a0);
}
#endif

#ifdef SM_RCHK
/* 'S' 'M', each render's hash, then the cycles / 256 (3 bytes) each
 * took with the steps before it (a new game, the cursor's moves, 1550
 * days), not counting the hashing */
unsigned char g_sm_out[2 + SM_TEST_RENDERS * 5];
static unsigned long rchk_mark;

static void
rchk_rendered (ph_u8 n, const char *name)
{
    unsigned long t = cyc () - rchk_mark;
    ph_u16 h = bm_hash ();
    unsigned char *o = g_sm_out + 2 + SM_TEST_RENDERS * 2 + n * 3;

    (void) name;
    g_sm_out[2 + n * 2] = (unsigned char) h;
    g_sm_out[3 + n * 2] = (unsigned char) (h >> 8);
    o[0] = (unsigned char) (t >> 8);
    o[1] = (unsigned char) (t >> 16);
    o[2] = (unsigned char) (t >> 24);
    rchk_mark = cyc ();
}
#endif

#ifdef SM_PROF
/* the cycles of sm_draw's parts (starmap64.c), summed: g_sm_prof[part],
 * part 0 the time outside sm_draw since the last mark */
unsigned long g_sm_prof[8];
static unsigned long prof_last;

void
sm_prof_mark (ph_u8 part)
{
    unsigned long t = cyc ();

    g_sm_prof[part] += t - prof_last;
    prof_last = cyc ();
}
#endif

/* the star found last (UQM moves the cursor only to a match, so the
 * text typed on past one leaves it there); -1 none */
static ph_i16 found;

/* the cursor on the star found last, the panel's lines anew */
static void
show_match (void)
{
    if (found >= 0)
    {
        sm_goto_star (found);
        spr_place ();
    }
    sm_draw_search (1);
}

/* the search by name (UQM's DoStarSearch, game/smsearch64.c): until
 * RETURN, fire or RUN/STOP; a key held repeats.  A key only matches
 * and shows the text: the cursor goes to the star found last (and the
 * map is drawn again if it is off it, a second) when no key has been
 * down for QUIET frames, so that the keys typed meanwhile are not
 * lost */
#define QUIET 12

static void
search (void)
{
    ph_i16 ox = sm_cux, oy = sm_cuy;
    unsigned char last_frame = frame_count, t, last = K_SLASH, held = 0;
    unsigned char c, n = 0, fire = 1, change, pending = 0, quiet = 0;

    ss_text[0] = '\0';
    ss_cur = -1;
    found = -1;
    sm_draw_search (1);
    for (;;)
    {
        while (frame_count == last_frame)
            ;
        last_frame = frame_count;
        spr_blink (last_frame);
        t = kb_scan ();
        if (in_joy (2) & IN_FIRE)
        {
            if (!fire)
                t = K_RETURN;       /* (fire: as RETURN) */
        }
        else
            fire = 0;
        if (t == 0xFF)
        {
            last = 0xFF;
            if (pending && ++quiet >= QUIET)
            {
                show_match ();
                pending = 0;
            }
            continue;
        }
        quiet = 0;
        if (t == last)
        {
            if (++held < 18 || (held & 3))
                continue;
        }
        else
        {
            last = t;
            held = 0;
        }
        if (t == K_RETURN)
        {
            if (pending)
                show_match ();
            break;
        }
        if (t == K_STOP)
        {
            sm_goto (ox, oy);
            spr_place ();
            break;
        }
        change = 0;
        if (t == K_SLASH)
            ss_match (0);           /* the next */
        else if (t == K_DEL)
        {
            if (!n)
                continue;
            ss_text[--n] = '\0';
            change = 1;
        }
        else
        {
            c = key_char[t];
            if (!c || n >= SS_TEXT_SIZE - 1)
                continue;
            if (kb_shift () && c >= 0x61 && c <= 0x7A)
                c = (unsigned char) (c - 0x20);
            ss_text[n++] = (char) c;
            ss_text[n] = '\0';
            change = 1;
        }
        if (change)
            ss_match (1);
        if (ss_star () >= 0)
        {
            found = ss_star ();
            pending = 1;
        }
        sm_draw_search (2);
    }
    /* the keys let go: RETURN would set the autopilot */
    while (kb_scan () != 0xFF || (in_joy (2) & IN_FIRE))
        ;
    sm_draw_search (0);
}

/* days pass (the debug keys): the events run, the map is seen anew */
static void
pass_days (ph_u16 days)
{
    MoveGameClockDays (days);
    sm_update_spheres ();
    sm_draw ();
}

int
main (void)
{
    unsigned char last_frame, joy, k, last_k = 0xFF;
    unsigned char held = 0, fire_was = 0, moved = 0, since_panel = 0;
    unsigned char place = 1;
    unsigned char n, i;
    ph_s8 sx, sy;

    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    irq_install ();
    in_init ();
    bm_init ();
    spr_init ();

#ifdef SM_RCHK
    cyc_start ();
#ifdef SM_PROF
    prof_last = cyc ();
#endif
    rchk_mark = cyc ();
    sm_selftest (rchk_rendered);
    g_sm_out[1] = 0x4D;             /* 'M' */
    g_sm_out[0] = 0x53;             /* 'S' */
    for (;;)
        ;
#endif

    if (!g_res.game_ok)
    {
        uqm_new_game ();
        g_res.game_ok = 1;
    }
    sm_enter ();
    sm_draw ();
    last_frame = frame_count;

    for (;;)
    {
        while (frame_count == last_frame)
            ;
        last_frame = frame_count;

        /* the cursor: the stick or the cursor keys; held, faster */
        joy = in_joy (2) | in_keys ();
        sx = (joy & IN_LEFT) ? -1 : (joy & IN_RIGHT) ? 1 : 0;
        sy = (joy & IN_UP) ? -1 : (joy & IN_DOWN) ? 1 : 0;
        if (!sx && !sy)
            held = 0;
        else
        {
            n = held == 0 ? 1 : held < 10 ? 0 : held < 40 ? 1
                    : held < 80 ? 2 : 4;
            if (held < 255)
                ++held;
            for (i = 0; i < n; ++i)
                if (sm_move_cursor ((ph_i16) sx, (ph_i16) sy))
                    since_panel = 0;
            if (n)
                moved = place = 1;
        }

        /* the autopilot target: fire or RETURN */
        k = kb_scan ();
        if ((joy & IN_FIRE) && !fire_was)
        {
            if (g_uqm.autopilot_x == sm_cux && g_uqm.autopilot_y == sm_cuy)
                g_uqm.autopilot_x = g_uqm.autopilot_y = NO_AUTOPILOT;
            else
            {
                g_uqm.autopilot_x = sm_cux;
                g_uqm.autopilot_y = sm_cuy;
            }
            sm_draw ();                 /* (its path: UQM draws it anew) */
            place = 1;
        }
        fire_was = joy & IN_FIRE;

        if (k != last_k)
        {
            last_k = k;
            place = 1;
            switch (k)
            {
                case K_PLUS:
                case K_Z:
                    sm_zoom_by (1);
                    break;
                case K_MINUS:
                case K_X:
                    sm_zoom_by (-1);
                    break;
                case K_D:
                    pass_days (1);
                    break;
                case K_M:
                    pass_days (30);
                    break;
                case K_Y:
                    pass_days (365);
                    break;
                case K_T:
                    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
                        ActivateStarShip (i, SPHERE_TRACKING);
                    sm_update_spheres ();
                    sm_draw ();
                    break;
                case K_SLASH:
                    /* (UQM: not in QuasiSpace) */
                    if (GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1)
                    {
                        search ();
                        last_k = 0xFF;
                        fire_was = 1;
                        since_panel = 0;
                        moved = 0;
                    }
                    break;
                case K_STOP:
                    if (g_res.switches > 1 && g_res.prev != PRG_ID_STARMAP)
                    {
                        bm_off ();
                        g_res.next = g_res.prev;
                        g_res.prev = PRG_ID_STARMAP;
                        res_switch ();
                    }
                    break;
            }
        }

        /* the panel's cursor lines: when the cursor stops, and while it
         * moves every 16 frames */
        ++since_panel;
        if (moved && (since_panel >= 16 || !held))
        {
            sm_draw_panel_cursor ();
            moved = 0;
            since_panel = 0;
        }
        if (place)
        {
            spr_place ();
            place = 0;
        }
        spr_blink (last_frame);
    }
    return 0;
}
