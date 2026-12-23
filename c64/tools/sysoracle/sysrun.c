/*
 *  sysrun.c - the solar system oracle's driver (sysside.h), the same for
 *  both sides: the game state of a new game, or of an event scenario at
 *  its end (tools/evoracle: ev_*.bin), then every star's record as text,
 *  with its CRC, and the CRC of all.  "make syscheck" compares the two
 *  sides' text.
 *
 *  usage: sysuqm|sysport [-p] [-g] [-s] [-r SEED] [SCENARIO.bin]
 *    -p  each orbit's scan nodes too (sysside.h: sys_side)
 *    -g  the IP groups too (sys_groups)
 *    -s  the conversations' ships survive (sysside.h: SYS_SURVIVED)
 *    -r  then the game state, the fleets and the nodes taken at random
 *        (sysside.h: fuzzing), from SEED
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "evside.h"
#include "sysside.h"

static unsigned char rec[SYS_REC_MAX];
static unsigned char scen[4096];
static const unsigned char new_game[] = { OP_NEW, OP_END };

static void
no_day (const unsigned char *r)
{
    (void) r;
}

/* CRC-16-CCITT */
static unsigned
crc16 (unsigned crc, const unsigned char *p, unsigned n)
{
    int b;
    while (n--)
    {
        crc ^= (unsigned) *p++ << 8;
        for (b = 0; b < 8; ++b)
            crc = (crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1) & 0xFFFF;
    }
    return crc;
}

static const unsigned char *rp;

/* the *_GRPOFFS game states' bits, [from, to) (data/state64.h):
 * SHOFIXTI0 .. MELNORME8_GRPOFFS3, URQUAN_PROBE, COLONY, SAMATRA */
static const unsigned grpoffs[] = { 52, 404, 451, 483, 879, 911, 931, 963 };

/* fuzzing: a 32-bit LCG (Numerical Recipes), its high byte */
static unsigned long fuzz;

static unsigned
fuzz8 (unsigned long *x)
{
    *x = (*x * 1664525uL + 1013904223uL) & 0xFFFFFFFFuL;
    return (unsigned) (*x >> 24);
}

void
sys_world_masks (unsigned star, unsigned planet, unsigned moon,
        unsigned long masks[3])
{
    unsigned long x;
    int i, j;

    masks[0] = masks[1] = masks[2] = 0;
    if (!fuzz)
        return;
    x = fuzz ^ ((unsigned long) star << 12) ^ (planet << 4) ^ moon;
    fuzz8 (&x);
    if (fuzz8 (&x) & 1)             /* half the worlds: none taken */
        return;
    for (i = 0; i < 3; ++i)
        for (j = 0; j < 4; ++j)
            masks[i] = (masks[i] << 8 | fuzz8 (&x)) & 0xFFFFFFFFuL;
}

static unsigned g8 (void) { return *rp++; }
static unsigned g16 (void) { unsigned v = rp[0] | rp[1] << 8; rp += 2; return v; }
static int s16 (void) { unsigned v = g16 (); return v >= 0x8000 ? (int) v - 0x10000 : (int) v; }

static void
world (void)
{
    unsigned n = g8 (), i, orbit, ds;

    printf ("   ");
    for (i = 0; i < n; ++i)
        printf (" comm %u", g8 ());
    orbit = g8 ();
    ds = g8 ();
    i = g8 ();
    if (ds)
        printf (" report %u.%u", ds, i);
    ds = g8 ();
    i = g8 ();
    if (ds)
        printf (" shown %u.%u", ds, i);
    if (!orbit)
        printf (" no orbit");
    else
    {
        int t = s16 ();
        unsigned d = g16 (), r = g16 (), g = g16 (), rot = g16 ();
        int tilt = s16 ();
        unsigned tec = g16 (), w = g16 (), atmo = g16 ();
        int life = s16 ();
        unsigned dist = g16 ();
        printf (" T%d D%u R%u G%u rot%u tilt%d tec%u w%u atmo%u life%d"
                " dist%u\n", t, d, r, g, rot, tilt, tec, w, atmo, life, dist);
        n = g8 ();
        printf ("    min %u:", n);
        for (i = 0; i < n; ++i)
        {
            unsigned x = g8 (), y = g8 (), ty = g8 ();
            printf (" %u,%u,%u,%04x", x, y, ty, g16 ());
        }
        n = g8 ();
        printf ("\n    energy %u:", n);
        for (i = 0; i < n; ++i)
        {
            unsigned x = g8 ();
            printf (" %u,%u", x, g8 ());
        }
        n = g8 ();
        printf ("\n    bio %u:", n);
        for (i = 0; i < n; ++i)
        {
            unsigned x = g8 (), y = g8 ();
            printf (" %u,%u,%u", x, y, g8 ());
        }
        printf ("\n   ");
    }
    if (sys_side)
    {
        /* GeneratePlanetSide's nodes: scan.node x,y type/size */
        unsigned calls = g8 ();
        unsigned long seed;

        n = g8 ();
        printf (" side x%u %u:", calls, n);
        for (i = 0; i < n; ++i)
        {
            unsigned k = g8 (), x = g8 (), y = g8 (), t = g8 ();
            printf (" %u.%u@%u,%u:%u/%u", k >> 5, k & 31, x, y, t, g8 ());
        }
        seed = g16 ();
        seed |= (unsigned long) g16 () << 16;
        printf (" seed %08lx\n   ", seed);
    }
    {
        unsigned eg = g8 (), er = g8 ();
        unsigned long fuel = g16 (), lx, ly;
        fuel |= (unsigned long) g16 () << 16;
        lx = g16 ();
        lx |= (unsigned long) g16 () << 16;
        ly = g16 ();
        ly |= (unsigned long) g16 () << 16;
        n = g8 ();
        printf (" enc %u,%u fuel %lu at %lu,%lu", eg, er, fuel, lx, ly);
        if (n)
        {
            unsigned t = g8 (), ix = g8 ();
            int ox = s16 (), oy = s16 ();
            unsigned r = g16 ();
            int sx = s16 (), sy = s16 ();
            unsigned long elx = g16 (), ely;
            elx |= (unsigned long) g16 () << 16;
            ely = g16 ();
            ely |= (unsigned long) g16 () << 16;
            printf ("\n    %u enc: %u/%02x from %d,%d r%u at %d,%d %lu,%lu",
                    n, t, ix, ox, oy, r, sx, sy, elx, ely);
        }
        printf (" state %04x\n", g16 ());
    }
}

/* the IP groups' record (sysside.h) */
static void
ip_group (const char *tag)
{
    unsigned c = g16 ();
    int x = s16 (), y = s16 ();
    unsigned sl = g8 (), dl = g8 (), t = g8 (), op = g8 (), id = g8 ();

    printf (" %s%u: c%u at %d,%d loc %u>%u task %x orb %u in %u",
            tag, id, c, x, y, sl, dl, t, op, g8 ());
}

static void
grp_header (const char *tag)
{
    unsigned n = g8 (), i, s;

    if (n == 0xFF)
        return;
    printf ("    %s %u:", tag, n);
    for (i = 1; i <= n; ++i)
    {
        unsigned race = g8 (), f = g8 ();
        if (f & 0x20)
        {
            printf (" %u gone", i);
            continue;
        }
        printf (" %u r%u x%u", i, race, f);
        for (s = 0; s < f; ++s)
        {
            unsigned name = g8 ();
            printf ("%s%u/%u", s ? "," : " (", name, g8 ());
        }
        if (f)
            printf (")");
    }
    printf ("\n");
}

static void
grp_rec (const char *what)
{
    unsigned ref = g16 (), n, i;
    unsigned long seed = g16 ();

    seed |= (unsigned long) g16 () << 16;
    n = g8 ();
    printf ("  %s: ref %u seed %lu, %u groups\n", what, ref, seed, n);
    for (i = 0; i < n; ++i)
    {
        printf ("   race %u", g8 ());
        ip_group ("g");
        printf ("\n");
    }
    {
        unsigned star = g16 (), d = g8 (), m = g8 (), y = g16 ();
        printf ("    random: star %u until %u/%u/%u", star, m, d, y);
    }
    n = g8 ();
    if (n != 0xFF)
    {
        unsigned last = n;
        n = g8 ();
        printf (", list (last %u) %u:", last, n);
        for (i = 0; i < n; ++i)
        {
            printf ("\n     race %u", g8 ());
            ip_group ("l");
        }
    }
    printf ("\n");
    grp_header ("random groups");
    grp_header ("defined groups");
    printf ("    defined file %u bytes\n", g16 ());
}

/* the flight's record: the seed, the queue, the elements (group id,
 * shown 2 | nonsolid 1) */
static void
fly_rec (unsigned frame)
{
    unsigned long seed = g16 ();
    unsigned n, i;

    seed |= (unsigned long) g16 () << 16;
    n = g8 ();
    printf ("  fly %u: seed %lu, %u groups\n", frame, seed, n);
    for (i = 0; i < n; ++i)
    {
        printf ("   race %u", g8 ());
        ip_group ("g");
        printf ("\n");
    }
    n = g8 ();
    printf ("    elements %u:", n);
    for (i = 0; i < n; ++i)
    {
        unsigned id = g8 ();
        printf (" %u/%u", id, g8 ());
    }
    printf ("\n");
}

#define FLY_FRAMES 600
#define FLY_EVERY  100

static void
groups (void)
{
    unsigned n, i;

    grp_rec ("in");
    n = g8 ();
    if (n != 0xFF)
    {
        unsigned ok = g8 ();
        printf ("  met group %u: %u,", n, ok);
        n = g8 ();
        for (i = 0; i < n; ++i)
        {
            unsigned r = g8 (), nm = g8 ();
            printf (" r%u n%u c%u", r, nm, g8 ());
        }
        printf ("\n");
        grp_rec ("after it");
    }
    grp_rec ("out");
    grp_rec ("in again");
    {
        unsigned f;

        for (f = 0; f <= FLY_FRAMES; f += FLY_EVERY)
            fly_rec (f);
        if (g8 ())                  /* in planet 0's view */
            for (f = FLY_FRAMES + FLY_EVERY; f <= 2 * FLY_FRAMES;
                    f += FLY_EVERY)
                fly_rec (f);
    }
    grp_rec ("out again");
}

int
main (int argc, char **argv)
{
    unsigned k, len, all = 0, np, nm, i, j;

    if (argc > 1 && !strcmp (argv[1], "-p"))
    {
        sys_side = 1;
        --argc;
        ++argv;
    }
    if (argc > 1 && !strcmp (argv[1], "-g"))
    {
        sys_groups = 1;
        --argc;
        ++argv;
    }
    if (argc > 1 && !strcmp (argv[1], "-s"))
    {
        sys_mode = SYS_SURVIVED;
        --argc;
        ++argv;
    }
    if (argc > 2 && !strcmp (argv[1], "-r"))
    {
        fuzz = strtoul (argv[2], 0, 0);
        argc -= 2;
        argv += 2;
    }
    if (argc > 1)
    {
        FILE *f = fopen (argv[1], "rb");
        if (!f || fread (scen, 1, sizeof scen, f) == 0)
        {
            fprintf (stderr, "sysrun: cannot read %s\n", argv[1]);
            return 2;
        }
        fclose (f);
        ev_run (scen, no_day);
    }
    else
        ev_run (new_game, no_day);
    if (fuzz)
    {
        static unsigned char b[SYS_FUZZ_BYTES];
        unsigned long x = fuzz;

        for (k = 0; k < SYS_FUZZ_BYTES; ++k)
            b[k] = (unsigned char) fuzz8 (&x);
        /* but no group offsets (the *_GRPOFFS game states, LSB first):
         * a game holds only the offsets of its defined-groups file, and
         * UQM's state.c would seek to a random one */
        for (k = 0; k < sizeof grpoffs / sizeof grpoffs[0]; k += 2)
        {
            unsigned bit;

            for (bit = grpoffs[k]; bit < grpoffs[k + 1]; ++bit)
                b[bit >> 3] &= (unsigned char) ~(1u << (bit & 7));
        }
        sys_fuzz_state (b);
    }

    for (k = 0; k < SYS_STARS; ++k)
    {
        len = sys_star (k, rec);
        if (len > SYS_REC_MAX)
            abort ();
        all = crc16 (all, rec, len);
        rp = rec;
        np = g8 ();
        printf ("star %u: %u planets, crc %04x\n", k, np,
                crc16 (0xFFFF, rec, len));
        for (i = 0; i < np; ++i)
        {
            unsigned t = g8 (), r = g16 ();
            int x = s16 (), y = s16 ();
            nm = g8 ();
            printf (" planet %u type %u r %u at %d,%d moons %u T%d\n",
                    i, t, r, x, y, nm, s16 ());
            world ();
            for (j = 0; j < nm; ++j)
            {
                t = g8 ();
                r = g16 ();
                x = s16 ();
                y = s16 ();
                printf ("  moon %u type %u r %u at %d,%d\n", j, t, r, x, y);
                world ();
            }
        }
        if (sys_groups)
            groups ();
        if (rp != rec + len)
            abort ();
    }
    printf ("all %04x\n", all);
    return 0;
}
