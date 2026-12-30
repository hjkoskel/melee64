/*
 *  main_lander.c - the LANDER program (C64FULLUQMPORT.md §7.8): the
 *  lander on the surface of the world ORBIT dispatched it to (UQM's
 *  PlanetSide, game/lander64.c's rules), then ORBIT again.
 *
 *  ORBIT's hand-over (lander64.h lnd_ho, at LND_HO_AT) is taken first;
 *  then the world's map is made by the overlay lndtopo (game/topo64.c at
 *  TOPO_OVL, its work in $C000-$E8FF with the I/O out; its rows into
 *  the characters' map, game/lnddraw64.c), the sprites come over it
 *  (lndsp1's 64 frames moved under the I/O to $D000, lndspr's to $E000;
 *  the three files packed, game/topunp_c64.s unpacks them), the
 *  characters are made, and the lander lands.  The
 *  screen: game/lnd_c64.s.  A step of the rules is one of UQM's frames
 *  (35 a second), the screen shows 50: the steps are paced by the
 *  frames.
 *
 *  The controls: the joystick (port 2) or the keys turn, thrust and
 *  shoot; RETURN takes off.
 *
 *  At the end the crew and the cargo are in g_uqm (lnd_finish), the
 *  nodes taken in its record (taken_*), and ORBIT goes on with its scan
 *  menu.
 *
 *  LND_RCHK: the check (tools/vicelander.py): the hand-over from the
 *  file lndho (test_lander's -o; after it the game's random seed and
 *  CrewEnlisted, the game otherwise a blank one), game/lndauto64.c
 *  plays; its results into g_lnd_out, then 'L' 'N'.  LND_TRIP: the
 *  trip's (tools/vicetrip.sh), game/lndauto64.c plays (20 seconds at
 *  most), then ORBIT as the player's.
 *
 *  Strict C89.
 */

#include <string.h>

#include "game/res64.h"
#include "game/gstate64.h"
#include "game/lander64.h"
#include "game/lnddraw64.h"
#include "game/topo64.h"
#include "game/input64.h"
#include "data/lander64.h"
#if defined (LND_RCHK) || defined (LND_TRIP)
#define LND_AUTO
#include "game/lndauto64.h"
#endif

#ifdef __CC65__
#pragma static-locals (on)
#endif

void irq_install (void);                    /* irq_c64.s */
void tfb_init (void);                       /* rand_c64.s (RAND_FAST) */
unsigned char kb_scan (void);               /* kbd_c64.s */
unsigned char in_keys (void);               /* keys_c64.s */
ph_u8 __fastcall__ disk_load (const char *name, ph_u16 addr);
/* the files lndtopo, lndsp1 and lndspr are packed (tools/toppack.py):
 * each unpacked to its place after its load (game/topunp_c64.s, at
 * $FE00: the switch puts it there) */
void top_unpack (void);
extern ph_u8 _LTOPBSS_RUN__[], _LTOPBSS_SIZE__[];  /* (prg.cfg) */
#ifdef MUS_MODE
#include "game/music64.h"
extern const unsigned char lnd_tune[];      /* lndmus_c64.s */
/* its sound effects without an event bit (lndmus_c64.s sfx_tab) */
#define LS_DEPARTS   8
#define LS_RETURNS   9
#define LS_DESTROYED 10
#endif
/* lnd_c64.s */
void ld_irq_on (void);
void __fastcall__ ld_copy (ph_u8 buf);
extern volatile ph_u8 ld_frames, ld_flip;
extern ph_u8 ld_show, ld_ys, ld_xs, ld_bg[3];
extern ph_u8 ld_sx[8], ld_sy[8], ld_sc[8], ld_sxh, ld_sen, ld_sxx, ld_syx;
extern ph_u8 ld_cl_lo[2 * LD_CL_N], ld_cl_hi[2 * LD_CL_N];
extern ph_u8 ld_cl_c[2 * LD_CL_N], ld_cl_n[2];
extern ph_u8 ld_cc;
extern ph_s8 ld_cr;

#define K_RETURN 1
#define VIC(r)  (*(volatile ph_u8 *) (0xD000u + (r)))
#define CIA2_PA (*(volatile ph_u8 *) 0xDD00u)
#define SCREEN(b) ((ph_u8 *) ((b) ? 0xC400u : 0xC000u))
#define CHARSET ((ph_u8 *) 0xC800u)
#define COLRAM  ((ph_u8 *) 0xD800u)
#define TOPO_A  ((void *) 0xC000u)
#define TOPO_B  ((void *) (0xC000u + TOPO_WORK_A))
#define TOPO_GEN ((ph_u8 (*) (ph_u32, ph_u8, void *, void *, topo_row_fn)) \
        TOPO_OVL)
typedef char topo_fits[1 / !!((TOPO_OVL - 0xC000u) / TOPO_WORK)];
#define SPR_PTR 64                  /* lndspr's first frame: $D000     */

/* where the lander is shown: its hotspot's pixel on the screen (x: of
 * the 40 columns') and its raster line */
#define LANDER_SX 160
#define LANDER_LINE 135
#define TOP_LINE 55                 /* the playfield's first line      */
#define LAST_LINE 215               /* (its last at the least)         */

#define LAVA_MAX 24                 /* lava cells drawn, a buffer      */
#define MSG_STEPS 70                /* a message's 2 seconds           */
#define STEP_RATE 35                /* PLANET_SIDE_RATE (and 50 Hz)    */

static ph_u16 ho_star;              /* the hand-over's ids, taken      */
static ph_u8 ho_planet, ho_orbit;
static ph_u32 ho_taken[NUM_SCAN_TYPES];

static ph_u8 back;                  /* the buffer drawn                */
static ph_u8 b_ok[2], b_cc[2];
static ph_s8 b_cr[2];
static ph_u8 b_nodes[2];            /* its colour cells of the nodes   */
static ph_u8 b_lava_n[2];
#ifdef __CC65__
#pragma bss-name (push, "LOWBSS")   /* (the SFX after it: LND_FLAGS) */
#endif
static ph_u16 b_lava_at[2][LAVA_MAX];
static ph_u8 b_lava_ch[2][LAVA_MAX];
#ifdef __CC65__
#pragma bss-name (pop)
#endif
static ph_u8 rot;                   /* the sprites' turns (too many)   */

#ifdef LND_RCHK
#define RCHK_MARKS 64
/* 'L' 'N', the steps, the map's sum, the last checksum, the crew back,
 * the minerals, the bio, then each 32nd step's checksum */
unsigned char g_lnd_out[12 + RCHK_MARKS * 2];
/* the rate (tools/vicelander.py): the frames drawn, the 50 Hz frames
 * they took, the times the steps fell 3 behind (some dropped); the
 * cycles (game/lnd_c64.s's lnd_cyc: CIA 2's timers): 0 the check's own
 * (its autopilot, its sums), 1 the steps' (lnd_step, events), 2 the
 * draws' (after the wait for the blank), 3 the rest */
ph_u16 g_lnd_rate[3];
void lnd_cyc_start (void);
void __fastcall__ lnd_cyc (ph_u8 k);
#define CYC(k) lnd_cyc (k)
static const char nm_ho[] = "lndho";
#else
#define CYC(k)
#ifdef LND_MUSCHK
static const char nm_ho[] = "lndho";
#endif
#endif
static const char nm_spr[] = "lndspr";
static const char nm_sp1[] = "lndsp1";
static const char nm_topo[] = "lndtopo";

/* --- the panel ----------------------------------------------------------- */

/* text at the panel's column x, row (0, 1): the screen codes of the
 * font's (PETSCII 0x20..0x5F, a-z as upper case), on both screens */
static void
text (ph_u8 x, ph_u8 row, const char *s)
{
    ph_u16 at = (ph_u16) (LD_PANEL_ROW + row) * 40 + x;
    ph_u8 c;

    for (; *s; ++s, ++at)
    {
        c = (ph_u8) *s;
        if (c >= 0x40)
            c = (ph_u8) ((c - 0x40) & 0x3F);
        SCREEN (0)[at] = SCREEN (1)[at] = (ph_u8) (LD_FONT + c);
    }
}

/* n in d digits (blanks before) */
static void
number (ph_u8 x, ph_u8 row, ph_u16 n, ph_u8 d)
{
    char b[6];

    b[d] = 0;
    do
    {
        b[--d] = (char) ('0' + n % 10);
        n /= 10;
    } while (d && n);
    while (d)
        b[--d] = ' ';
    text (x, row, b);
}

static ph_u8 shown_crew = 0xFF, msg_left;
static ph_u16 shown_min = 0xFFFF, shown_bio = 0xFFFF;

static void
message (const char *s)
{
    text (1, 1, "                                     ");
    text (1, 1, s);
    msg_left = MSG_STEPS;
}

static void
panel (void)
{
    if (lnd.crew != shown_crew)
    {
        shown_crew = lnd.crew;
        number (6, 0, lnd.crew, 2);
    }
    if (lnd.element_level != shown_min)
    {
        shown_min = lnd.element_level;
        number (19, 0, lnd.element_level, 3);
        number (23, 0, lnd.max_element_level, 3);
    }
    if (lnd.bio_level != shown_bio)
    {
        shown_bio = lnd.bio_level;
        number (32, 0, lnd.bio_level, 2);
    }
}

/* a step's events in the message line (and their sounds) */
static void
events (void)
{
#ifdef MUS_MODE
    static ph_u8 dying;

    if (lnd.events)
        sfx_events (lnd.events);    /* (lndmus_c64.s sfx_map) */
    if (lnd.phase == LP_DYING && !dying)
    {
        dying = 1;                  /* (lander.c: as it explodes) */
        sfx_play (LS_DESTROYED);
    }
#endif
    if (lnd.events & LE_PICKUP)
    {
        if (lnd.picked == LND_NONE)
            message ("biological sample");
        else
        {
            message (lnd_elem_name
                    + lnd_elem_off[lnd_w.node[lnd.picked].type]);
            /* (taken: its dot goes) */
            if (ld_take (lnd.picked))
                b_ok[0] = b_ok[1] = 0;
        }
    }
    else if (lnd.events & LE_FULL)
        message ("hold full");
    else if (lnd.events & LE_HURT)
        message ("crew lost");
    else if (msg_left && !--msg_left)
        message ("");
}

/* --- the screen ---------------------------------------------------------- */

/* buffer back's colour cells: the nodes' characters on its view */
static ph_u8
node_cells (ph_u8 cc, ph_s8 cr)
{
    ph_u8 k, n = 0, sc, ch, i = (ph_u8) (back ? LD_CL_N : 0);
    ph_s8 r;
    ph_u16 at;
    const lnd_node *nd;

    for (k = 0, nd = lnd_w.node; k < lnd_w.n_nodes; ++k, ++nd)
    {
        ch = ld_node_ch[k];
        if (!ch || n == LD_CL_N)
            continue;
        sc = (ph_u8) ((nd->x >> 1) - cc);
        if ((nd->x >> 1) < cc)
            sc = (ph_u8) (sc + LD_COLS);
        r = (ph_s8) ((nd->y >> 1) - cr);
        if (sc >= 40 || r < 0 || r >= LD_VIEW_ROWS)
            continue;
        at = (ph_u16) (0xD800u + (ph_u16) r * 40 + sc);
        ld_cl_lo[i] = (ph_u8) at;
        ld_cl_hi[i] = (ph_u8) (at >> 8);
        ld_cl_c[i] = (ph_u8) (LD_CL_DEF | ld_ncol[ch - LD_NODE]);
        ++i;
        ++n;
    }
    return n;
}

/* sprite's and obj_sprite's arguments (cc65: no C stack) */
static ph_u8 sp_s, sp_g, sp_col, sp_big;
static ph_i16 sp_x, sp_y;
static const lnd_obj *sp_o;
static const ph_u8 sp_bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

/* sprite sp_s: frame sp_g (lndspr's), its top left at sp_x (the
 * screen's pixels), raster line sp_y, colour sp_col, doubled sp_big */
static void
sprite (void)
{
    ph_u8 s = sp_s, bit = sp_bit[sp_s];
    ph_i16 x = (ph_i16) (sp_x + 24);

    ld_sx[s] = (ph_u8) x;
    if (x & 0x100)
        ld_sxh |= bit;
    ld_sy[s] = (ph_u8) sp_y;
    ld_sc[s] = sp_col;
    ld_sen |= bit;
    if (sp_big)
    {
        ld_sxx |= bit;
        ld_syx |= bit;
    }
    SCREEN (back)[0x3F8 + s] = (ph_u8) (SPR_PTR + sp_g);
}

/* element sp_o's sprite sp_s: 0 if it has none, or is off the screen */
static ph_u8
obj_sprite (void)
{
    const lnd_obj *o = sp_o;
    ph_u8 g, col, big = 0;
    ph_s8 ax, ay;
    ph_i16 x, y;

    switch (o->kind)
    {
        case LK_LIFE:
            if (o->hit_points)
            {
                g = (ph_u8) (LS_COUNT + (o->type << 2) + (o->frame & 3));
                col = lnd_life_col[o->type];
                big = lnd_life_x2[o->type];
                ax = lnd_life_anchor[o->type][0];
                ay = lnd_life_anchor[o->type][1];
                if (o->flash & 1)
                    col = 1;        /* (stunned: the flash) */
            }
            else
            {
                g = (ph_u8) (LS_CAN + (o->frame & 3));
                col = lnd_spr_col[g];
                ax = LS_CAN_AX;
                ay = LS_CAN_AY;
            }
            break;
        case LK_SHOT:
            g = (ph_u8) (LS_SHOT + o->facing);
            col = lnd_spr_col[g];
            ax = LS_SHOT_AX;
            ay = LS_SHOT_AY;
            break;
        case LK_QUAKE:
            g = (ph_u8) (LS_QUAKE + o->frame);
            col = lnd_spr_col[g];
            ax = LS_QUAKE_AX;
            ay = LS_QUAKE_AY;
            break;
        case LK_LIGHTNING:
            g = (ph_u8) (LS_LIGHT + o->frame);
            col = lnd_spr_col[g];
            ax = LS_LIGHT_AX;
            ay = LS_LIGHT_AY;
            big = 1;
            break;
        case LK_EXPLOSION:
            g = (ph_u8) (LS_EXPL + (ph_u8) (o->frame - LND_EXPL_FRAME));
            col = lnd_spr_col[g];
            ax = LS_EXPL_AX;
            ay = LS_EXPL_AY;
            break;
        default:
            return 0;
    }
    if (big)
    {
        ax = (ph_s8) (ax << 1);
        ay = (ph_s8) (ay << 1);
    }
    x = (ph_i16) (lnd_rel_x (o->x) + LANDER_SX - ax);
    y = (ph_i16) (o->y - lnd.y + LANDER_LINE - ay);
    if (x <= -48 || x >= 344 || y <= TOP_LINE - 42 || y >= LAST_LINE)
        return 0;
    sp_g = g;
    sp_x = x;
    sp_y = y;
    sp_col = col;
    sp_big = big;
    sprite ();
    return 1;
}

static void
sprites (void)
{
    ph_u8 s = 1, i, n = 0, skip, g;
    const lnd_obj *o;

    ld_sxh = ld_sen = ld_sxx = ld_syx = 0;
    /* the lander (gone: its explosion, an element) */
    if (lnd.crew)
    {
        g = (ph_u8) (LS_LANDER + lnd.facing);
        sp_s = 0;
        sp_g = g;
        sp_x = LANDER_SX - LS_LANDER_AX;
        sp_y = (ph_i16) (LANDER_LINE + lnd.offset - LS_LANDER_AY);
        sp_col = (ph_u8) (lnd.damage & 1 ? (lnd.shield_hit ? 7 : 2)
                : lnd_spr_col[g]);
        sp_big = 0;
        sprite ();
    }
    /* the elements: the ones that do not fit take turns */
    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = LND_AT (i);
        if (o->kind != LK_LAVA && !(o->flags & LF_GONE))
            ++n;
    }
    skip = (ph_u8) (n > 7 ? rot++ % n : 0);
    for (i = lnd_head; i != LND_NONE && s < 8; i = o->next)
    {
        o = LND_AT (i);
        if (o->kind == LK_LAVA || (o->flags & LF_GONE))
            continue;
        if (skip)
        {
            --skip;
            continue;
        }
        sp_s = s;
        sp_o = o;
        s = (ph_u8) (s + obj_sprite ());
    }
}

/* the lava spots: characters */
static ph_u8
lava (ph_u8 cc, ph_s8 cr, ph_u8 n)
{
    ph_u8 i, sc, j = (ph_u8) ((back ? LD_CL_N : 0) + n), c;
    ph_s8 r;
    ph_u16 at, ca;
    const lnd_obj *o;
    ph_u8 *scr = SCREEN (back);

    for (i = lnd_head; i != LND_NONE; i = o->next)
    {
        o = LND_AT (i);
        if (o->kind != LK_LAVA || n == LD_CL_N
                || b_lava_n[back] == LAVA_MAX)
            continue;
        c = (ph_u8) (o->x >> 3);
        sc = (ph_u8) (c - cc);
        if (c < cc)
            sc = (ph_u8) (sc + LD_COLS);
        r = (ph_s8) ((o->y >> 3) - cr);
        if (sc >= 40 || r < 0 || r >= LD_VIEW_ROWS)
            continue;
        at = (ph_u16) ((ph_u16) r * 40 + sc);
        b_lava_at[back][b_lava_n[back]] = at;
        b_lava_ch[back][b_lava_n[back]++] = scr[at];
        scr[at] = (ph_u8) (LD_LAVA + o->frame * 3 + ld_level (o->x, o->y));
        ca = (ph_u16) (0xD800u + at);
        ld_cl_lo[j] = (ph_u8) ca;
        ld_cl_hi[j] = (ph_u8) (ca >> 8);
        ld_cl_c[j] = LD_CL_DEF | 2;
        ++j;
        ++n;
    }
    return n;
}

/* the frame drawn into the back buffer, shown at the next blank */
static void
draw (void)
{
    ph_i16 vx, vy;
    ph_u8 cc, xs, ys, n, i;
    ph_s8 cr;
    ph_u8 *scr = SCREEN (back);

    /* the last frame shown first: back is the one it replaces (the
     * steps ran meanwhile) */
    while (ld_flip)
        ;
    CYC (3);
    /* the view: the lander at (LANDER_SX, LANDER_LINE) */
    vx = (ph_i16) (lnd.x - LANDER_SX);
    if (vx < 0)
        vx = (ph_i16) (vx + LND_W);
    xs = (ph_u8) ((8 - (vx & 7)) & 7);
    cc = (ph_u8) ((ph_u16) (vx + xs) >> 3);
    if (cc >= LD_COLS)
        cc = (ph_u8) (cc - LD_COLS);
    vy = (ph_i16) (lnd.y - (LANDER_LINE - TOP_LINE));
    ys = (ph_u8) (7 - (vy & 7));
    cr = (ph_s8) ((ph_i16) ((vy + 256) >> 3) - 32);

    if (!b_ok[back] || b_cc[back] != cc || b_cr[back] != cr)
    {
        ld_cc = cc;
        ld_cr = cr;
        ld_copy (back);
        b_ok[back] = 1;
        b_cc[back] = cc;
        b_cr[back] = cr;
        b_nodes[back] = node_cells (cc, cr);
    }
    else
        for (i = b_lava_n[back]; i--; )
            scr[b_lava_at[back][i]] = b_lava_ch[back][i];
    b_lava_n[back] = 0;
    n = lava (cc, cr, b_nodes[back]);
    ld_cl_n[back] = n;
    sprites ();

    ld_ys = ys;
    ld_xs = xs;
    ld_show = back;
    ld_flip = 1;
    back ^= 1;
    CYC (2);
}

/* the C64's font (its character ROM's screen codes 0..63) */
static void
font (void)
{
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x33;
    memcpy (CHARSET + (ph_u16) LD_FONT * 8, (const void *) 0xD000, 64 * 8);
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
}

/* --- the program --------------------------------------------------------- */

#ifndef LND_AUTO
static ph_u8
controls (void)
{
    ph_u8 j = (ph_u8) (in_joy (2) | in_keys ()), in = 0;

    if (j & IN_LEFT)
        in |= LI_LEFT;
    if (j & IN_RIGHT)
        in |= LI_RIGHT;
    if (j & IN_UP)
        in |= LI_UP;
    if (j & IN_FIRE)
        in |= LI_FIRE;
    if (kb_scan () == K_RETURN)
        in |= LI_LEAVE;
    return in;
}
#endif

static void
to_orbit (void)
{
    g_res.battle = RES_BATTLE_NONE;
    g_res.next = PRG_ID_ORBIT;
    g_res.prev = PRG_ID_LANDER;
    res_switch ();
}

/* the nodes taken into g_uqm's record (a new world's: its own) */
static void
keep_taken (void)
{
    ph_u8 i;

    if (g_uqm.taken_star != ho_star || g_uqm.taken_planet != ho_planet
            || g_uqm.taken_orbit != ho_orbit)
    {
        g_uqm.taken_star = ho_star;
        g_uqm.taken_planet = ho_planet;
        g_uqm.taken_orbit = ho_orbit;
        memset (g_uqm.taken, 0, sizeof g_uqm.taken);
    }
    for (i = 0; i < NUM_SCAN_TYPES; ++i)
        g_uqm.taken[i] |= ho_taken[i] | lnd.taken[i];
}

int
main (void)
{
    const lnd_ho *h = (const lnd_ho *) LND_HO_AT;
    ph_u8 f, in = 0, more = 1, steps;
    ph_u16 acc = 0, i;
#ifdef LND_RCHK
    ph_u16 n = 0, sum, map_sum;
#endif

    if (g_res.switches && g_res.switches <= RES_LOG_N)
        memcpy (g_res.sw_log[g_res.switches - 1], g_res.sw_time, 4);
    tfb_init ();                    /* (before any TFB_Random) */
    irq_install ();
    in_init ();
    VIC (0x20) = 0;

#if defined(LND_RCHK) || defined(LND_MUSCHK)
    /* (the checks: the hand-over from the disk; LND_MUSCHK, make
     * vice-lndmus: else the game's, with its music) */
    while (disk_load (nm_ho, 0) != 0)
        ;
    memset (&g_uqm, 0, sizeof g_uqm);
    memcpy (&g_uqm.seed, h + 1, 4);
    memcpy (&g_uqm.crew_enlisted, (const ph_u8 *) (h + 1) + 4, 2);
    g_uqm.landers = 1;
    g_res.game_ok = 1;
#endif
    if (!g_res.game_ok || h->magic[0] != LND_HO_MAGIC0
            || h->magic[1] != LND_HO_MAGIC1)
        to_orbit ();
    /* the hand-over, before the map is made there */
    ho_star = h->star;
    ho_planet = h->planet;
    ho_orbit = h->orbit;
    memcpy (ho_taken, h->taken, sizeof ho_taken);
    memcpy (&lnd_w, &h->w, sizeof lnd_w);
    ((lnd_ho *) LND_HO_AT)->magic[0] = 0;   /* (taken) */

    /* the map: the overlay's, with the RAM under the I/O */
    while (disk_load (nm_topo, 0) != 0)
        ;
    top_unpack ();
    ld_begin ((ph_i16) plan_topo[lnd_w.type][3]);
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x34;
    TOPO_GEN (lnd_w.seed, lnd_w.type, TOPO_A, TOPO_B, ld_row);
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
    /* the sprites over it */
    while (disk_load (nm_sp1, 0) != 0)
        ;
    top_unpack ();
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x34;
    memcpy ((void *) 0xD000u, (const void *) 0xE000u, 4096);
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");
    while (disk_load (nm_spr, 0) != 0)
        ;
    top_unpack ();
    /* its RAM, the unpacker's with it, free: LTOPBSS's (prg.cfg) */
    memset (_LTOPBSS_RUN__, 0, (ph_u16) _LTOPBSS_SIZE__);

    /* the characters, the screens, the colours */
    CIA2_PA = (ph_u8) (CIA2_PA & 0xFC);     /* the VIC's bank 3 */
    ld_chars (CHARSET);
    font ();
    lnd_start ();
    /* (the nodes taken before: the special worlds' pickups count them) */
    memcpy (lnd.taken, ho_taken, sizeof lnd.taken);
    ld_nodes (CHARSET);
#ifdef LND_RCHK
    for (map_sum = 0, i = 0; i < LD_ROWS * LD_COLS; ++i)
        map_sum = (ph_u16) (map_sum * 31 + ld_map[i]);
#endif
    memset (COLRAM, LD_CL_DEF, LD_VIEW_ROWS * 40);
    memset (COLRAM + LD_VIEW_ROWS * 40, 1, 80);
    for (i = LD_VIEW_ROWS * 40; i < 1000; ++i)
        SCREEN (0)[i] = SCREEN (1)[i] = LD_FONT + ' ';
    text (1, 0, "crew");
    text (10, 0, "minerals");
    text (22, 0, "/");
    text (28, 0, "bio");
    text (34, 0, "/50");
    ld_bg[0] = ld_col[0];
    ld_bg[1] = ld_col[1];
    ld_bg[2] = ld_col[2];
    panel ();
#ifdef LND_RCHK
    lnd_auto_init (35 * 60);
#endif
#ifdef LND_TRIP
    lnd_auto_init (35 * 20);
#endif
    ld_irq_on ();
#ifdef LND_RCHK
    lnd_cyc_start ();
#endif
#ifdef MUS_MODE
    mus_start (lnd_tune);           /* (UQM's: the orbit's tune) */
    sfx_play (LS_DEPARTS);
#endif
    draw ();

    f = ld_frames;
    while (more)
    {
        draw ();
        /* the steps due: 35 a second of the 50 frames */
#ifdef LND_RCHK
        ++g_lnd_rate[0];
        g_lnd_rate[1] += (ph_u8) (ld_frames - f);
#endif
        acc = (ph_u16) (acc + (ph_u8) (ld_frames - f) * STEP_RATE);
        f = ld_frames;
        if (acc > 3 * 50)
        {
            acc = 3 * 50;
#ifdef LND_RCHK
            ++g_lnd_rate[2];
#endif
        }
#ifndef LND_AUTO
        in = controls ();
#endif
        for (steps = 0; more && acc >= 50; acc -= 50, ++steps)
        {
            CYC (3);
#ifdef LND_AUTO
            in = lnd_auto_input ();
#endif
            CYC (0);
            more = lnd_step (in);
            events ();
            CYC (1);
#ifdef LND_RCHK
            if (!(++n & 31) && (n >> 5) <= RCHK_MARKS)
            {
                sum = lnd_checksum ();
                g_lnd_out[10 + (n >> 4)] = (unsigned char) sum;
                g_lnd_out[11 + (n >> 4)] = (unsigned char) (sum >> 8);
            }
            CYC (0);
#endif
        }
        panel ();
    }

#ifdef MUS_MODE
    /* (it plays on in the SID as the next program loads) */
    if (lnd.crew)
        sfx_play (LS_RETURNS);
#endif
    while (ld_flip)                 /* (the last frame's flip: its */
        ;                           /* sprites on, then off)       */
    VIC (0x15) = 0;
    lnd_finish ();
    keep_taken ();
#ifdef LND_RCHK
    g_lnd_out[2] = (unsigned char) n;
    g_lnd_out[3] = (unsigned char) (n >> 8);
    g_lnd_out[4] = (unsigned char) map_sum;
    g_lnd_out[5] = (unsigned char) (map_sum >> 8);
    sum = lnd_checksum ();
    g_lnd_out[6] = (unsigned char) sum;
    g_lnd_out[7] = (unsigned char) (sum >> 8);
    g_lnd_out[8] = lnd.crew;
    g_lnd_out[9] = (unsigned char) lnd.element_level;
    g_lnd_out[10] = (unsigned char) lnd.bio_level;
    g_lnd_out[1] = 0x4E;            /* 'N' */
    g_lnd_out[0] = 0x4C;            /* 'L' */
    for (;;)
        ;
#else
    if (lnd.rep_n)
    {
        /* the reports: COMM shows them, then back to the orbit */
        res_lrep *r = &g_res.u.lrep;

        r->n = lnd.rep_n;
        memcpy (r->disc, lnd.rep_disc, sizeof r->disc);
        memcpy (r->index, lnd.rep_index, sizeof r->index);
        r->disc_after = lnd_w.disc;
        r->index_after = lnd_w.disc_index;
        g_uqm.comm = COMM_REPORT;
        g_res.u.camp.back = PRG_ID_ORBIT;
        g_res.u.camp.flags &= RBF_AUTO | RBF_TALK;
        g_res.battle = RES_BATTLE_NONE;
        g_res.next = PRG_ID_COMM;
        g_res.prev = PRG_ID_ORBIT;
        res_switch ();
    }
    to_orbit ();
#endif
    return 0;
}
