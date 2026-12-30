/*
 *  smsearch64.c - the star map's search by name (UQM's pstarmap.c
 *  DoStarSearch: SortStarsOnName, SplitStarName, FindNextStarIndex,
 *  MatchNextStar; C64FULLUQMPORT.md section 7.5): the stars in UQM's
 *  order by name (data/stars64.h star_clust_*: the clusters as
 *  SortStarsOnName puts them, made by tools/mkstars.py; in a cluster
 *  its stars by their prefix, found as the search comes to it), the
 *  typed text
 *  split into a prefix ("Alpha") and a cluster's name, the first match
 *  and the next ones.  As UQM's, step for step: make smsearchcheck
 *  compares it with UQM's own functions (tools/smsearch_oracle.py) on
 *  every star's names typed.  Its text is ASCII (the keys typed).
 *
 *  A name's NUL never equals a typed character, so comparing the typed
 *  text's n characters with a name also says if the name is shorter
 *  (UQM's length checks), and a prefix (one word) with the full name
 *  "Alpha Centauri" is with "Alpha" (its space never equals one).
 *
 *  Strict C89.
 */

#include <string.h>

/* (the order's data here: before starmap64.h includes stars64.h) */
#define STARS64_SORTED_DATA
#include "game/starmap64.h"

/* ASCII, as the names (cc65 would make the literals PETSCII) */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

char ss_text[SS_TEXT_SIZE];
ph_i16 ss_cur;                      /* in the order, or -1 */
ph_u8 ss_single_clust, ss_single_match;

static ph_i16 first_i, last_i;
static ph_i16 hit, cur_star, first_star;    /* the stars found */
static ph_u16 cl_star[STAR_CLUST_MAX];      /* a cluster's, by prefix */
static ph_u8 cl_for = 0xFF;                 /* (the cluster in cl_star) */
static char buf[SS_TEXT_SIZE];      /* the text split (SplitStarName) */
static const char *prefix, *cluster;
static ph_u8 cluster_len, prefix_len;

#define NAME(n) (star_names + star_name_off[n])

/* cluster c's stars in cl_star, by their prefix (an insertion sort) */
static void
load_cluster (ph_u8 c)
{
    static ph_u16 k;
    static ph_u8 p, n, j, q;

    if (cl_for == c)
        return;
    p = star_clust_post[c];
    n = 0;
    for (k = 0; k < NUM_STARS; ++k)
        if (star_table[k].postfix == p)
        {
            q = star_table[k].prefix;
            for (j = n; j && star_table[cl_star[j - 1]].prefix > q; --j)
                cl_star[j] = cl_star[j - 1];
            cl_star[j] = k;
            ++n;
        }
    cl_for = c;
}

/* the first n characters of s and d equal, case aside (cc65: static
 * variables, not its slow stack, in this and find_next's loops) */
static ph_u8
same (const char *s, const char *d, ph_u8 n)
{
    static const char *sp, *dp;
    static ph_u8 a, b, k;

    sp = s;
    dp = d;
    for (k = n; k; --k)
    {
        a = (ph_u8) *sp++;
        b = (ph_u8) *dp++;
        if (a >= 'a' && a <= 'z')
            a -= 'a' - 'A';
        if (b >= 'a' && b <= 'z')
            b -= 'a' - 'A';
        if (a != b)
            return 0;
    }
    return 1;
}

static void
split (void)
{
    char *b = buf, *sep;

    prefix = cluster = 0;
    while (*b == ' ')
        ++b;
    if (!*b)
        return;                     /* no text */
    prefix = b;
    while (*b && *b != ' ')
        ++b;
    sep = b;
    while (*b == ' ')
        ++b;
    if (!*b)
    {   /* the end: a cluster's name only (its spaces after it kept) */
        cluster = prefix;
        prefix = 0;
    }
    else
    {
        cluster = b;                /* the rest, whatever there is */
        *sep = '\0';
        prefix_len = (ph_u8) strlen (prefix);
    }
    cluster_len = (ph_u8) strlen (cluster);
}

/* FindNextStarIndex, a cluster at a time (star_clust_*: the order's
 * clusters): a cluster whose name does not match is passed whole, as
 * UQM's SkipStarCluster, with one look at its name */
static ph_i16
find_next (ph_i16 from, ph_u8 within)
{
    static ph_i16 i, at, end;       /* the cluster's stars: at..end-1 */
    static ph_u8 c, c0, n0;
    static const star64 *s;
    static const char *name;

    if (!cluster)
        return -1;
    i = from;
    at = 0;
    c = 0;
    c0 = (ph_u8) *cluster;
    if (c0 >= 'a' && c0 <= 'z')
        c0 -= 'a' - 'A';
    for (; c < STAR_CLUSTERS; ++c, at = end)
    {
        end = at + star_clust_n[c];
        if (i >= end)
            continue;               /* (before the search's start) */
        if (i < at)
            i = at;
        name = NAME (star_clust_post[c]);
        n0 = (ph_u8) *name;
        if (n0 >= 'a' && n0 <= 'z')
            n0 -= 'a' - 'A';
        if (n0 != c0 || !same (cluster, name, cluster_len))
            continue;
        load_cluster (c);
        for (; i < end; ++i)
        {
            hit = (ph_i16) cl_star[i - at];
            s = star_table + hit;
            if (prefix && !s->prefix)
                continue;           /* a prefix given, a single star */
            if (within)
                return i;           /* within a cluster: any prefix */
            if (!prefix)
            {   /* a cluster's name: only its first star */
                if (i == at)
                    return i;
                break;
            }
            if (same (prefix, NAME (STAR_NAME_PREFIX + s->prefix - 1),
                    prefix_len))
                return i;
        }
    }
    return -1;
}

void
ss_match (ph_u8 reset)
{
    if (reset)
        first_i = -1;
    if (first_i < 0)
    {   /* the first time after a change */
        ss_cur = -1;
        last_i = -1;
        ss_single_clust = ss_single_match = 0;
        strcpy (buf, ss_text);
        split ();
    }
    ss_cur = find_next ((ph_i16) (ss_cur + 1), ss_single_clust);
    if (ss_cur >= 0)
        cur_star = hit;
    if (first_i < 0)
    {
        first_i = ss_cur;
        first_star = cur_star;
    }
    if (ss_cur >= 0)
        last_i = ss_cur;            /* (searching forward only) */
    else
    {   /* round again */
        ss_cur = first_i;
        cur_star = first_star;
        if (first_i == last_i && first_i != -1)
        {
            if (!prefix)
                ss_single_clust = 1;    /* one cluster matches */
            else
                ss_single_match = 1;    /* one star */
        }
    }
}

ph_i16
ss_star (void)
{
    return ss_cur < 0 ? -1 : cur_star;
}
