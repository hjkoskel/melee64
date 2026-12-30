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

void
side_generate (sys_desc *world)
{
    const sys_info *si = &g_sys.info;
    ph_u8 scan, n, k;
    ph_u16 r;

    side_n = 0;
    if (world->data_index & PLANET_SHIELDED)
        return;
    for (scan = NUM_SCAN_TYPES; scan--; )
    {
        n = gen (world, scan, SYS_COUNT);
        while (n--)
        {
            /* isNodeRetrieved */
            if (si->ScanRetrieveMask[scan] & ((ph_u32) 1 << n))
                continue;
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
