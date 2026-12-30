/*
 *  svlayout.c - the saved game's layout for the save disk editor
 *  (savedit/, tools/mksvlayout.py): game/save64f.h's lists with each
 *  field's kind, count and offset in the format, checked against
 *  game/save64.c's own walk (sv_offsets); and the stars (cur_star 1 ..
 *  NUM_STARS) as stars64.c uqm_set_star sets them.
 *
 *    svlayout              the layout as JSON
 *    svlayout --dump FILE  a block (SV_GAME_SIZE bytes, unpacked) read
 *                          by sv_unpack, every value a line "path=v"
 *                          (tools/saveditcheck.js compares the editor's
 *                          reading)
 *
 *  C89.
 */

#include <stdio.h>
#include <string.h>

#include "game/save64.h"
#include "game/save64f.h"
#include "game/worlds64.h"
#include "game/res64.h"
#include "data/stars64.h"

res_state g_res;

/* a kind's bytes in the format (a struct's: its list's) */
static unsigned ev_size, fleet_size, vel_size, star_size, enc_size;

static unsigned elem_size (const char *k)
{
    if (!strcmp (k, "U16") || !strcmp (k, "S16") || !strcmp (k, "U16A"))
        return 2;
    if (!strcmp (k, "U32") || !strcmp (k, "S32") || !strcmp (k, "U32A"))
        return 4;
    if (!strcmp (k, "EV"))
        return ev_size;
    if (!strcmp (k, "FLEET"))
        return fleet_size;
    if (!strcmp (k, "VEL"))
        return vel_size;
    if (!strcmp (k, "STAR"))
        return star_size;
    if (!strcmp (k, "ENC"))
        return enc_size;
    return 1;
}

/* the count of a field of kind k, the host's size n */
#define CNT_U8(n) 1
#define CNT_S8(n) 1
#define CNT_U16(n) 1
#define CNT_S16(n) 1
#define CNT_U32(n) 1
#define CNT_S32(n) 1
#define CNT_B(n) (n)
#define CNT_NAME(n) (n)
#define CNT_U16A(n) ((n) / sizeof (ph_u16))
#define CNT_U32A(n) ((n) / sizeof (ph_u32))
#define CNT_EV(n) ((n) / sizeof (ev64))
#define CNT_FLEET(n) ((n) / sizeof (fleet64))
#define CNT_VEL(n) ((n) / sizeof (ph_velocity))
#define CNT_STAR(n) ((n) / sizeof (star64))
#define CNT_ENC(n) ((n) / sizeof (enc64))

typedef struct
{
    const char *name, *kind;
    unsigned count, off;
} field;

#define MAXF 120
static field f_game[MAXF], f_ev[MAXF], f_fleet[MAXF], f_vel[MAXF],
        f_star[MAXF], f_enc[MAXF];
static unsigned n_game, n_ev, n_fleet, n_vel, n_star, n_enc;

/* the list's fields, their offsets; its size */
static unsigned lay (field *f, unsigned n)
{
    unsigned i, pos = 0;

    for (i = 0; i < n; ++i)
    {
        f[i].off = pos;
        pos += f[i].count * elem_size (f[i].kind);
    }
    return pos;
}

static void lists (void)
{
#define X(fn, k) f_ev[n_ev].name = #fn; f_ev[n_ev].kind = #k; \
    f_ev[n_ev++].count = (unsigned) CNT_##k (sizeof ((ev64 *) 0)->fn);
    SV_EV64
#undef X
#define X(fn, k) f_fleet[n_fleet].name = #fn; f_fleet[n_fleet].kind = #k; \
    f_fleet[n_fleet++].count = (unsigned) CNT_##k (sizeof ((fleet64 *) 0)->fn);
    SV_FLEET64
#undef X
#define X(fn, k) f_vel[n_vel].name = #fn; f_vel[n_vel].kind = #k; \
    f_vel[n_vel++].count = (unsigned) CNT_##k (sizeof ((ph_velocity *) 0)->fn);
    SV_VELOCITY
#undef X
#define X(fn, k) f_star[n_star].name = #fn; f_star[n_star].kind = #k; \
    f_star[n_star++].count = (unsigned) CNT_##k (sizeof ((star64 *) 0)->fn);
    SV_STAR64
#undef X
#define X(fn, k) f_enc[n_enc].name = #fn; f_enc[n_enc].kind = #k; \
    f_enc[n_enc++].count = (unsigned) CNT_##k (sizeof ((enc64 *) 0)->fn);
    SV_ENC64
#undef X
#define X(fn, k) f_game[n_game].name = #fn; f_game[n_game].kind = #k; \
    f_game[n_game++].count = (unsigned) CNT_##k (sizeof ((uqm_game *) 0)->fn);
    SV_GAME
#undef X
    ev_size = lay (f_ev, n_ev);
    fleet_size = lay (f_fleet, n_fleet);
    vel_size = lay (f_vel, n_vel);
    star_size = lay (f_star, n_star);
    enc_size = lay (f_enc, n_enc);
}

/* the layout against save64.c's walk: each list's offsets, then its
 * size (SV_GAME first, then ev64's, fleet64's, ph_velocity's, star64's,
 * enc64's, as tools/svoff.c's), and the format's size */
static int check (void)
{
    static ph_u16 o[SV_MAX_FIELDS + 8];
    static unsigned want[SV_MAX_FIELDS + 8];
    field *fs[6];
    unsigned ns[6], sz[6], i, j, n = 0;
    ph_u16 got = sv_offsets (o);
    int bad = 0;

    fs[0] = f_game, ns[0] = n_game, sz[0] = lay (f_game, n_game);
    fs[1] = f_ev, ns[1] = n_ev, sz[1] = ev_size;
    fs[2] = f_fleet, ns[2] = n_fleet, sz[2] = fleet_size;
    fs[3] = f_vel, ns[3] = n_vel, sz[3] = vel_size;
    fs[4] = f_star, ns[4] = n_star, sz[4] = star_size;
    fs[5] = f_enc, ns[5] = n_enc, sz[5] = enc_size;
    for (i = 0; i < 6; ++i)
    {
        for (j = 0; j < ns[i]; ++j)
            want[n++] = fs[i][j].off;
        want[n++] = sz[i];
    }
    if (got != n)
    {
        fprintf (stderr, "svlayout: %u offsets, save64.c %u\n", n,
                (unsigned) got);
        return 1;
    }
    for (i = 0; i < n; ++i)
        if (o[i] != want[i])
        {
            fprintf (stderr, "svlayout: offset %u: %u, save64.c %u\n", i,
                    want[i], o[i]);
            bad = 1;
        }
    if (sz[0] != SV_GAME_SIZE)
    {
        fprintf (stderr, "svlayout: %u bytes, not %u\n", sz[0],
                SV_GAME_SIZE);
        bad = 1;
    }
    return bad;
}

static void json_list (const char *name, field *f, unsigned n, unsigned size,
        int last)
{
    unsigned i;

    printf ("  \"%s\": {\"size\": %u, \"fields\": [\n", name, size);
    for (i = 0; i < n; ++i)
        printf ("    {\"name\": \"%s\", \"kind\": \"%s\", \"count\": %u, "
                "\"off\": %u}%s\n", f[i].name, f[i].kind, f[i].count,
                f[i].off, i + 1 < n ? "," : "");
    printf ("  ]}%s\n", last ? "" : ",");
}

/* --- --dump ---------------------------------------------------------- */

static void line_u (const char *p, unsigned long v)
{
    printf ("%s=%lu\n", p, v);
}

static void line_s (const char *p, long v)
{
    printf ("%s=%ld\n", p, v);
}

static char path[200];

#define D_U8(e, n) line_u (path, (unsigned long) (e))
#define D_S8(e, n) line_s (path, (long) (e))
#define D_U16(e, n) line_u (path, (unsigned long) (e))
#define D_S16(e, n) line_s (path, (long) (e))
#define D_U32(e, n) line_u (path, (unsigned long) (e))
#define D_S32(e, n) line_s (path, (long) (e))
#define D_BYTES(e, n, t) { size_t i_; size_t l_ = strlen (path); \
    for (i_ = 0; i_ < (n) / sizeof (t); ++i_) { \
        sprintf (path + l_, "[%u]", (unsigned) i_); \
        line_u (path, (unsigned long) ((const t *) (const void *) &(e))[i_] \
                & (sizeof (t) == 1 ? 0xFFuL : 0xFFFFFFFFuL)); } \
    path[l_] = 0; }
#define D_B(e, n) D_BYTES (e, n, ph_u8)
#define D_NAME(e, n) D_BYTES (e, n, ph_u8)
#define D_U16A(e, n) D_BYTES (e, n, ph_u16)
#define D_U32A(e, n) D_BYTES (e, n, ph_u32)
#define D_ARR(e, n, t, f) { size_t i_; size_t l_ = strlen (path); \
    for (i_ = 0; i_ < (n) / sizeof (t); ++i_) { \
        sprintf (path + l_, "[%u]", (unsigned) i_); \
        f ((const t *) (const void *) &(e) + i_); } \
    path[l_] = 0; }

static void d_ev (const ev64 *s);
static void d_fleet (const fleet64 *s);
static void d_vel (const ph_velocity *s);
static void d_star (const star64 *s);
static void d_enc (const enc64 *s);
#define D_EV(e, n) D_ARR (e, n, ev64, d_ev)
#define D_FLEET(e, n) D_ARR (e, n, fleet64, d_fleet)
#define D_VEL(e, n) D_ARR (e, n, ph_velocity, d_vel)
#define D_STAR(e, n) D_ARR (e, n, star64, d_star)
#define D_ENC(e, n) D_ARR (e, n, enc64, d_enc)

#define X(fn, k) { size_t l = strlen (path); \
    sprintf (path + l, ".%s", #fn); D_##k (s->fn, sizeof s->fn); \
    path[l] = 0; }
static void d_ev (const ev64 *s) { SV_EV64 }
static void d_fleet (const fleet64 *s) { SV_FLEET64 }
static void d_vel (const ph_velocity *s) { SV_VELOCITY }
static void d_star (const star64 *s) { SV_STAR64 }
static void d_enc (const enc64 *s) { SV_ENC64 }
static void d_game (const uqm_game *s) { SV_GAME }
#undef X

static int dump (const char *name)
{
    static ph_u8 b[SV_GAME_SIZE + 1];
    static uqm_game g;
    FILE *f = fopen (name, "rb");
    size_t n;

    if (!f)
    {
        perror (name);
        return 1;
    }
    n = fread (b, 1, sizeof b, f);
    fclose (f);
    if (n != SV_GAME_SIZE)
    {
        fprintf (stderr, "svlayout: %s: %u bytes, not %u\n", name,
                (unsigned) n, SV_GAME_SIZE);
        return 1;
    }
    sv_unpack (&g, b);
    path[0] = 0;
    d_game (&g);
    return 0;
}

/* "stars": cur_star 1 .. NUM_STARS: x, y, type, index, prefix, postfix,
 * star_rainbow, star_pre, star_name (the names: letters, digits,
 * spaces, '-') */
static void stars (void)
{
    ph_u16 cur;
    const star64 *t;

    printf ("  \"stars\": [\n");
    for (cur = 1; cur <= NUM_STARS; ++cur)
    {
        uqm_set_star (cur);
        t = &g_uqm.star;
        printf ("    [%u, %u, %u, %u, %u, %u, %u, \"%s\", \"%s\"]%s\n",
                t->x, t->y, t->type, t->index, t->prefix, t->postfix,
                g_uqm.star_rainbow, g_uqm.star_pre, g_uqm.star_name,
                cur < NUM_STARS ? "," : "");
    }
    printf ("  ]\n");
}

int main (int argc, char **argv)
{
    lists ();
    if (check ())
        return 1;
    if (argc == 3 && !strcmp (argv[1], "--dump"))
        return dump (argv[2]);
    printf ("{\n  \"size\": %u,\n", SV_GAME_SIZE);
    printf ("  \"format\": {\"version\": %u, \"file_max\": %u, "
            "\"list_hdr\": %u, \"wl_scans\": %u, \"wl_ram\": %u},\n",
            SV_VERSION, SV_FILE_MAX, SV_LIST_HDR, WL_SCANS, WL_RAM);
    json_list ("game", f_game, n_game, SV_GAME_SIZE, 0);
    json_list ("ev", f_ev, n_ev, ev_size, 0);
    json_list ("fleet", f_fleet, n_fleet, fleet_size, 0);
    json_list ("vel", f_vel, n_vel, vel_size, 0);
    json_list ("star", f_star, n_star, star_size, 0);
    json_list ("enc", f_enc, n_enc, enc_size, 0);
    stars ();
    printf ("}\n");
    return 0;
}
