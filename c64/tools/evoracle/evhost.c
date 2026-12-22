/*
 *  evhost.c - the host driver of the event oracle (evside.h): runs the
 *  scenario in a .bin file (evscen.py) against the side it is linked
 *  with (evuqm.c: UQM's code, evport.c: the port) and prints each day's
 *  record as text, then the Fletcher-16 hash of all the records, which
 *  the C64 run (evc64.c) must match.  `make evcheck' diffs the two
 *  sides.
 *
 *  usage: evhost SCEN.bin [-q]     -q: the hash only
 */

#include <stdio.h>
#include <stdlib.h>

#include "evside.h"

static unsigned s1, s2;
static unsigned long days;
static int quiet;

static unsigned
w16 (const unsigned char *p)
{
    return p[0] | (unsigned) p[1] << 8;
}

static int
s16 (const unsigned char *p)
{
    return (short) w16 (p);
}

static void
day (const unsigned char *rec)
{
    int i, k;
    const unsigned char *p;

    for (i = 0; i < EV_REC_SIZE; ++i)
    {
        s1 = (s1 + rec[i]) % 255;
        s2 = (s2 + s1) % 255;
    }
    ++days;
    if (quiet)
        return;

    printf ("%04u-%02u-%02u tick %d/%d", w16 (rec + 2), rec[1], rec[0],
            s16 (rec + 4), s16 (rec + 6));
    p = rec + EV_REC_MISC;
    printf (" activity %04x star %u crewcost %u enlisted %u hyperchecks %u\n",
            w16 (p), p[2], p[3], w16 (p + 4), p[6]);

    p = rec + EV_REC_EVENTS;
    printf ("  events %u:", p[0]);
    for (i = 0, ++p; i < EV_EVENTS; ++i, p += 5)
        if (p[0] || p[1] || p[4])
            printf (" %04u-%02u-%02u/%u", w16 (p + 2), p[1], p[0], p[4]);
    printf ("\n");

    for (i = 0; i < EV_RACES; ++i)
    {
        p = rec + EV_REC_FLEETS + i * EV_FLEET_SIZE;
        printf ("  fleet %2d: str %5u known %5u at %5d,%5d known %5d,%5d"
                " dest %5d,%5d allied %u days %3u growth %3u/%3u/%3u"
                " func %3u\n", i, w16 (p), w16 (p + 2), s16 (p + 4),
                s16 (p + 6), s16 (p + 8), s16 (p + 10), s16 (p + 12),
                s16 (p + 14), p[16], p[17], p[18], p[19], p[20], p[21]);
    }

    p = rec + EV_REC_STATE;
    for (i = 0; i < EV_STATE_BYTES; i += 32)
    {
        printf ("  state %3d:", i);
        for (k = i; k < i + 32 && k < EV_STATE_BYTES; ++k)
            printf (" %02x", p[k]);
        printf ("\n");
    }
}

int
main (int argc, char **argv)
{
    static unsigned char scen[65536];
    FILE *f;
    size_t n;

    if (argc < 2 || !(f = fopen (argv[1], "rb")))
    {
        fprintf (stderr, "usage: evhost SCEN.bin [-q]\n");
        return 2;
    }
    n = fread (scen, 1, sizeof scen - 1, f);
    fclose (f);
    scen[n] = OP_END;
    quiet = argc > 2;

    ev_run (scen, day);
    printf ("hash %04x days %lu\n", s2 << 8 | s1, days);
    return 0;
}
