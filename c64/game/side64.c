/*
 *  side64.c - the planet's scan nodes (side64.h): scan.c's
 *  GeneratePlanetSide and generateBioNode, the parts that decide where
 *  the nodes are (the frames and the creatures' graphics are the
 *  lander's, later).
 *
 *  Strict C89.
 */

#define PLAN64_ELEM                 /* (plan_elem_cat, here) */
#include "side64.h"

#ifdef __CC65__
#pragma static-locals (on)          /* (shorter code; not recursive) */
#endif

ph_u8 side_n;
ph_u8 side_scan[SIDE_MAX];
ph_u8 side_x[SIDE_MAX];
ph_u8 side_y[SIDE_MAX];
ph_u8 side_type[SIDE_MAX];
ph_u8 side_size[SIDE_MAX];
ph_u8 side_amt[SIDE_MAX];

/* callGenerateForScanType */
static ph_u8
gen (sys_desc *world, ph_u8 scan, ph_u8 which)
{
    switch (scan)
    {
        case MINERAL_SCAN:
            return g_sys.gen->minerals (world, which);
        case ENERGY_SCAN:
            return g_sys.gen->energy (world, which);
        default:
            return g_sys.gen->life (world, which);
    }
}

/* a scan's nodes as the shared generators make them (sys_node_hook):
 * generating node n again from the scan's seed (UQM's way: n squared
 * random numbers for n nodes) leaves g_sys.info as it was when node n
 * was made in the count's pass.  Every generator that calls the shared
 * ones returns what they return (game/sysspec64.c); one that makes its
 * nodes itself reports none, and rec_ok then leaves it to UQM's way. */
static ph_u8 rec_x[32], rec_y[32], rec_t[32];
static ph_u16 rec_d[32];
static ph_u8 rec_n, rec_ok;         /* (each node once, in order) */

static void
rec (ph_u8 i)
{
    const sys_info *si = &g_sys.info;

    if (i != rec_n || i >= 32 || si->CurType > 255)
    {
        rec_ok = 0;
        return;
    }
    ++rec_n;
    rec_x[i] = si->CurPt_x;
    rec_y[i] = si->CurPt_y;
    rec_t[i] = (ph_u8) si->CurType;
    rec_d[i] = si->CurDensity;
}

void
side_generate (sys_desc *world)
{
    sys_info *si = &g_sys.info;
    ph_u8 scan, n, k, one;
    ph_u16 r;

    side_n = 0;
    if (world->data_index & PLANET_SHIELDED)
        return;
    for (scan = NUM_SCAN_TYPES; scan--; )
    {
        rec_n = 0;
        rec_ok = 1;
        sys_node_hook = rec;
        n = gen (world, scan, SYS_COUNT);
        sys_node_hook = 0;
        one = (ph_u8) (rec_ok && rec_n == n);
        while (n--)
        {
            /* isNodeRetrieved */
            if (si->ScanRetrieveMask[scan] & ((ph_u32) 1 << n))
                continue;
            if (one)
            {
                si->CurPt_x = rec_x[n];
                si->CurPt_y = rec_y[n];
                si->CurType = rec_t[n];
                si->CurDensity = rec_d[n];
            }
            else
                gen (world, scan, n);
            k = side_n++;
            side_scan[k] = (ph_u8) (scan << 5 | n);
            side_x[k] = si->CurPt_x;
            side_y[k] = si->CurPt_y;
            side_type[k] = 0;
            side_size[k] = 0;
            side_amt[k] = 0;
            if (scan == MINERAL_SCAN)
            {
                side_type[k] = (ph_u8) si->CurType;
                side_size[k] = (ph_u8) si->CurDensity;     /* LOBYTE */
                side_amt[k] = (ph_u8) (si->CurDensity >> 8);
            }
            else if (scan == BIOLOGICAL_SCAN)
            {
                /* generateBioNode: a moving creature at random */
                side_type[k] = (ph_u8) si->CurType;
                if (PLAN_LIFE_MOVING & ((ph_u32) 1 << side_type[k]))
                {
                    r = (ph_u16) TFB_Random ();
                    side_x[k] = (ph_u8) ((ph_u8) r % (MAP_WIDTH - (8 << 1))
                            + 8);
                    side_y[k] = (ph_u8) ((ph_u8) (r >> 8)
                            % (MAP_HEIGHT - (8 << 1)) + 8);
                }
                side_amt[k] = (ph_u8) TFB_Random ();    /* its frame */
            }
        }
    }
}

#if !(defined (__CC65__) && defined (PRG_ORBIT) && !defined (OR_RCHK))  /* (ORBIT: its check's) */
ph_u16
side_checksum (void)
{
    ph_u16 s = 0x5349;
    ph_u8 i;

    for (i = 0; i < side_n; ++i)
    {
        s = (ph_u16) ((s << 3 | s >> 13) ^ side_scan[i]);
        s = (ph_u16) ((s << 3 | s >> 13) ^ (side_x[i] | side_y[i] << 8));
        s = (ph_u16) ((s << 3 | s >> 13)
                ^ (side_type[i] | side_size[i] << 8));
    }
    return (ph_u16) (s ^ side_n);
}
#endif
