/*
 *  save64.c - saved games' format (save64.h): the header, its check,
 *  the slot list's records; on the host, the conversion of its own
 *  uqm_game to and from the C64's layout (save64f.h's lists).
 *
 *  Strict C89.
 */

#include <string.h>

#include "save64.h"
#include "save64f.h"
#include "res64.h"
#include "worlds64.h"

#ifdef __CC65__
#pragma static-locals (on)
/* the format is the C64's block: its size must be the format's */
typedef char sv_chk_size[1 / !(sizeof (uqm_game) - SV_GAME_SIZE)];
#endif

ph_u16 sv_sum (const ph_u8 *p, ph_u16 n)
{
    ph_u16 a = 0, b = 0;

    while (n--)
    {
        a += *p++;
        if (a >= 255)
            a -= 255;
        b += a;
        if (b >= 255)
            b -= 255;
    }
    return (ph_u16) (a | b << 8);
}

void sv_header (ph_u8 *h, ph_u8 prg, const ph_u8 *game, ph_u16 stored)
{
    ph_u16 s = sv_sum (game, SV_GAME_SIZE);

    h[SVH_MAGIC0] = 0x55;
    h[SVH_MAGIC1] = 0x53;
    h[SVH_VERSION] = SV_VERSION;
    h[SVH_PRG] = prg;
    h[SVH_SIZE] = (ph_u8) stored;
    h[SVH_SIZE + 1] = (ph_u8) (stored >> 8);
    h[SVH_SUM] = (ph_u8) s;
    h[SVH_SUM + 1] = (ph_u8) (s >> 8);
}

ph_u8 sv_check (const ph_u8 *h, const ph_u8 *game)
{
    ph_u16 s;

    if (h[SVH_MAGIC0] != 0x55 || h[SVH_MAGIC1] != 0x53)
        return SV_BAD_MAGIC;
    if (h[SVH_VERSION] != SV_VERSION
            || (ph_u16) (h[SVH_SIZE] | h[SVH_SIZE + 1] << 8) > SV_GAME_SIZE)
        return SV_BAD_VERSION;
    s = sv_sum (game, SV_GAME_SIZE);
    if (h[SVH_SUM] != (ph_u8) s || h[SVH_SUM + 1] != (ph_u8) (s >> 8))
        return SV_BAD_SUM;
    if (h[SVH_PRG] != PRG_ID_HYPER && h[SVH_PRG] != PRG_ID_SOLARSYS
            && h[SVH_PRG] != PRG_ID_ORBIT && h[SVH_PRG] != PRG_ID_COMM)
        return SV_BAD_PRG;
    /* (the names end in the block: game/gstate64.h) */
    if (game[SV_SHIP_NAME + SIS_NAME_SIZE - 1]
            || game[SV_CAPTAIN_NAME + SIS_NAME_SIZE - 1])
        return SV_BAD_SUM;
    return SV_OK;
}

ph_u16 sv_zpack (const ph_u8 *game, ph_u8 *out)
{
    ph_u16 i = 0, n = 0;
    ph_u8 r;

    while (i < SV_GAME_SIZE)
    {
        if (game[i])
        {
            if (n >= SV_GAME_SIZE - 1)
                goto as_is;
            out[n++] = game[i++];
            continue;
        }
        for (r = 0; i < SV_GAME_SIZE && !game[i] && r < 255; ++i)
            ++r;
        if (n >= SV_GAME_SIZE - 2)
            goto as_is;
        out[n++] = 0;
        out[n++] = r;
    }
    return n;
as_is:
    memcpy (out, game, SV_GAME_SIZE);
    return SV_GAME_SIZE;
}

ph_u8 sv_zunpack (const ph_u8 *in, ph_u16 n, ph_u8 *game)
{
    ph_u16 o = 0;
    ph_u8 r;

    if (n == SV_GAME_SIZE)
    {
        memcpy (game, in, SV_GAME_SIZE);
        return 1;
    }
    while (n)
    {
        if (*in)
        {
            if (o == SV_GAME_SIZE)
                return 0;
            game[o++] = *in++;
            --n;
            continue;
        }
        if (n < 2)
            return 0;
        r = in[1];
        in += 2;
        n -= 2;
        if (!r || r > SV_GAME_SIZE - o)
            return 0;
        memset (game + o, 0, r);
        o += r;
    }
    return (ph_u8) (o == SV_GAME_SIZE);
}

ph_u8 sv_load (const ph_u8 *h, ph_u8 *game)
{
    ph_u16 n = (ph_u16) (h[SVH_SIZE] | h[SVH_SIZE + 1] << 8);
    ph_u8 r;

    if (h[SVH_MAGIC0] != 0x55 || h[SVH_MAGIC1] != 0x53)
        return SV_BAD_MAGIC;
    if (h[SVH_VERSION] != SV_VERSION || n > SV_GAME_SIZE)
        return SV_BAD_VERSION;
    if (!sv_zunpack (h + SV_HDR, n, game))
        return SV_BAD_SUM;
    r = sv_check (h, game);
    if (r == SV_OK && !sv_list ((ph_u8 *) h, &n))
        return SV_BAD_SUM;
    return r;
}

ph_u8 *sv_list (ph_u8 *h, ph_u16 *n)
{
    ph_u16 s = (ph_u16) (h[SVH_SIZE] | h[SVH_SIZE + 1] << 8), m;
    ph_u8 *t = h + SV_HDR + s, *l = t + SV_LIST_HDR;

    m = (ph_u16) (t[0] | t[1] << 8);
    if (s > SV_GAME_SIZE || m > SV_LIST_ROOM (s)
            || sv_sum (l, m) != (ph_u16) (t[2] | t[3] << 8)
            || !wl_check (l, m))
        return 0;
    *n = m;
    return l;
}

void sv_list_header (ph_u8 *t, const ph_u8 *l, ph_u16 n)
{
    ph_u16 s = sv_sum (l, n);

    t[0] = (ph_u8) n;
    t[1] = (ph_u8) (n >> 8);
    t[2] = (ph_u8) s;
    t[3] = (ph_u8) (s >> 8);
}

void sv_record (ph_u8 *rec, ph_u8 prg)
{
    ph_u8 where, n;
    char *s = (char *) rec + SVR_NAME;

    memset (rec, 0, SV_REC);
    rec[SVR_USED] = 1;
    rec[SVR_DAY] = g_uqm.day_index;
    rec[SVR_MONTH] = g_uqm.month_index;
    rec[SVR_YEAR] = (ph_u8) g_uqm.year_index;
    rec[SVR_YEAR + 1] = (ph_u8) (g_uqm.year_index >> 8);
    rec[SVR_RU] = (ph_u8) g_uqm.res_units;
    rec[SVR_RU + 1] = (ph_u8) (g_uqm.res_units >> 8);
    rec[SVR_RU + 2] = (ph_u8) (g_uqm.res_units >> 16);
    rec[SVR_RU + 3] = (ph_u8) (g_uqm.res_units >> 24);
    if (prg == PRG_ID_COMM)
        where = SV_AT_STARBASE;
    else if (prg == PRG_ID_HYPER)
        where = GET_GAME_STATE (ARILOU_SPACE_SIDE) >= 2 ? SV_AT_QUASI
                : SV_AT_HYPER;
    else
    {
        where = SV_AT_SYSTEM;
        n = (ph_u8) strlen (g_uqm.star_pre);
        if (n)
        {
            memcpy (s, g_uqm.star_pre, n);
            s[n++] = ' ';
        }
        strncpy (s + n, g_uqm.star_name, SV_NAME_LEN - n);
    }
    rec[SVR_WHERE] = where;
}

/* --- the host's conversion ------------------------------------------- */

#ifndef __CC65__

#define SV_PACK   0
#define SV_UNPACK 1
#define SV_FUZZ   2
#define SV_OFFS   3

static ph_u8 mode, depth;
static ph_u8 *out_p;
static const ph_u8 *in_p;
static ph_u16 pos;
static ph_u32 (*rand_f) (void);
static ph_u16 *offs, n_offs;

/* a value of n bytes: written, read, made up */
static ph_u32 io (ph_u32 v, ph_u8 n)
{
    ph_u8 i;

    v &= n == 4 ? 0xFFFFFFFFuL : (1uL << (8 * n)) - 1;
    switch (mode)
    {
        case SV_PACK:
            for (i = 0; i < n; ++i)
                out_p[pos + i] = (ph_u8) (v >> (8 * i));
            break;
        case SV_UNPACK:
            for (v = 0, i = 0; i < n; ++i)
                v |= (ph_u32) in_p[pos + i] << (8 * i);
            break;
        case SV_FUZZ:
            v = rand_f () & (n == 4 ? 0xFFFFFFFFuL : (1uL << (8 * n)) - 1);
            break;
        default:
            break;
    }
    pos = (ph_u16) (pos + n);
    return v;
}

static void mark (void)
{
    if (mode == SV_OFFS && depth == 0 && n_offs < SV_MAX_FIELDS)
        offs[n_offs++] = pos;
}

static void w_u8 (ph_u8 *p)
{
    *p = (ph_u8) io (*p, 1);
}

static void w_s8 (ph_s8 *p)
{
    ph_u32 v = io ((ph_u8) *p, 1);

    *p = (ph_s8) (v & 0x80 ? (long) v - 0x100 : (long) v);
}

static void w_u16 (ph_u16 *p)
{
    *p = (ph_u16) io (*p, 2);
}

static void w_s16 (ph_i16 *p)
{
    ph_u32 v = io ((ph_u16) *p, 2);

    *p = (ph_i16) (v & 0x8000 ? (long) v - 0x10000L : (long) v);
}

static void w_u32 (ph_u32 *p)
{
    *p = io (*p, 4);
}

static void w_s32 (ph_i32 *p)
{
    ph_u32 v = io ((ph_u32) *p, 4);

    *p = v & 0x80000000uL ? -(ph_i32) ((~v & 0x7FFFFFFFuL) + 1uL)
            : (ph_i32) v;
}

static void w_bytes (void *p, size_t n)
{
    ph_u8 *b = (ph_u8 *) p;

    while (n--)
    {
        *b = (ph_u8) io (*b, 1);
        ++b;
    }
}

/* a name (gstate64.h): the host's ASCII, the C64's PETSCII (cc65's:
 * the letters' cases at $41 and $C1) in the block; made up of letters
 * (one to n - 1, then NULs) */
static void w_name (char *p, size_t n)
{
    size_t i, len;
    ph_u8 c;

    if (mode == SV_FUZZ)
    {
        len = 1 + rand_f () % (n - 1);
        for (i = 0; i < n; ++i)
            p[i] = (char) (i < len ? 0x41 + rand_f () % 26
                           + (rand_f () & 1 ? 0x20 : 0) : 0);
    }
    for (i = 0; i < n; ++i)
    {
        c = (ph_u8) p[i];
        if (mode == SV_PACK)
            c = (ph_u8) (c >= 0x41 && c <= 0x5A ? c + 0x80
                         : c >= 0x61 && c <= 0x7A ? c - 0x20 : c);
        c = (ph_u8) io (c, 1);
        if (mode == SV_UNPACK)
            c = (ph_u8) (c >= 0xC1 && c <= 0xDA ? c - 0x80
                         : c >= 0x41 && c <= 0x5A ? c + 0x20 : c);
        if (mode != SV_FUZZ)
            p[i] = (char) c;
    }
}

static void walk_ev (ev64 *s);
static void walk_fleet (fleet64 *s);
static void walk_vel (ph_velocity *s);
static void walk_star (star64 *s);
static void walk_enc (enc64 *s);

/* a field of a kind, at p, the host's size n */
#define SVK_U8(p, n) w_u8 (p)
#define SVK_S8(p, n) w_s8 (p)
#define SVK_U16(p, n) w_u16 (p)
#define SVK_S16(p, n) w_s16 (p)
#define SVK_U32(p, n) w_u32 (p)
#define SVK_S32(p, n) w_s32 (p)
#define SVK_B(p, n) w_bytes (p, n)
#define SVK_NAME(p, n) w_name ((char *) (p), n)
#define SVK_U16A(p, n) { size_t i_; \
        for (i_ = 0; i_ < (n) / sizeof (ph_u16); ++i_) \
            w_u16 ((ph_u16 *) (void *) (p) + i_); }
#define SVK_U32A(p, n) { size_t i_; \
        for (i_ = 0; i_ < (n) / sizeof (ph_u32); ++i_) \
            w_u32 ((ph_u32 *) (void *) (p) + i_); }
#define SV_ARRAY(p, n, t, f) { size_t i_; ++depth; \
        for (i_ = 0; i_ < (n) / sizeof (t); ++i_) \
            f ((t *) (void *) (p) + i_); \
        --depth; }
#define SVK_EV(p, n) SV_ARRAY (p, n, ev64, walk_ev)
#define SVK_FLEET(p, n) SV_ARRAY (p, n, fleet64, walk_fleet)
#define SVK_VEL(p, n) SV_ARRAY (p, n, ph_velocity, walk_vel)
#define SVK_STAR(p, n) SV_ARRAY (p, n, star64, walk_star)
#define SVK_ENC(p, n) SV_ARRAY (p, n, enc64, walk_enc)

#define X(f, k) mark (); SVK_##k (&s->f, sizeof s->f);
static void walk_ev (ev64 *s) { SV_EV64 }
static void walk_fleet (fleet64 *s) { SV_FLEET64 }
static void walk_vel (ph_velocity *s) { SV_VELOCITY }
static void walk_star (star64 *s) { SV_STAR64 }
static void walk_enc (enc64 *s) { SV_ENC64 }
static void walk_game (uqm_game *s) { SV_GAME }
#undef X

void sv_pack (const uqm_game *g, ph_u8 *out)
{
    uqm_game t = *g;

    mode = SV_PACK;
    out_p = out;
    pos = depth = 0;
    walk_game (&t);
}

void sv_unpack (uqm_game *g, const ph_u8 *in)
{
    mode = SV_UNPACK;
    in_p = in;
    pos = depth = 0;
    memset (g, 0, sizeof *g);
    walk_game (g);
}

void sv_fuzz (uqm_game *g, ph_u32 (*rnd) (void))
{
    mode = SV_FUZZ;
    rand_f = rnd;
    pos = depth = 0;
    memset (g, 0, sizeof *g);
    walk_game (g);
}

ph_u16 sv_offsets (ph_u16 *out)
{
    static uqm_game g;

    mode = SV_OFFS;
    offs = out;
    n_offs = 0;
    pos = depth = 0;
    walk_game (&g);
    out[n_offs++] = pos;                /* (the size, last) */
    pos = 0;
    walk_ev (g.events);
    out[n_offs++] = pos;
    pos = 0;
    walk_fleet (g.fleet);
    out[n_offs++] = pos;
    pos = 0;
    walk_vel (&g.velocity);
    out[n_offs++] = pos;
    pos = 0;
    walk_star (&g.star);
    out[n_offs++] = pos;
    pos = 0;
    walk_enc (g.enc);
    out[n_offs++] = pos;
    return n_offs;
}

#endif /* !__CC65__ */
