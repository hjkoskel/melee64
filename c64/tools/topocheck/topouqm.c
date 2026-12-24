/*
 *  topouqm.c - the UQM side of the map oracle (topocheck.c): plangen.c's
 *  GeneratePlanetSurface, its generating part for the worlds it
 *  generates (TOPO_ALGO, CRATERED_ALGO) as it is, on UQM's own
 *  DeltaTopography (gentopo.c), MakeCrater, DitherMap and ValidateMap
 *  (topo_plangen.c: copied out of plangen.c by the Makefile, plangen.c
 *  needing the graphics), PlanData (plandata.c) and TFB_Random
 *  (random.c).  Built with TFB_Random and TFB_SeedRandom renamed
 *  uqm_random, uqm_seed_random: the port has its own.
 *
 *  Host only; needs ../uqm.
 */

#include "planets/planets.h"
#include "libs/mathlib.h"
#include <string.h>

#define RANGE_SHIFT 6
#include "topo_plangen.c"

int ScreenWidth = 320, ScreenHeight = 240;  /* UQM's own: MAP_WIDTH 242 */
extern const PlanetFrame planet_array[];

void
uqm_topo (SBYTE *map, DWORD seed, BYTE type)
{
    const PlanetFrame *PlanDataPtr = &planet_array[type];
    RECT r;
    COUNT i;
    DWORD old_seed = TFB_SeedRandom (seed);

    r.corner.x = r.corner.y = 0;
    r.extent.width = MAP_WIDTH;
    r.extent.height = MAP_HEIGHT;
    memset (map, 0, MAP_WIDTH * MAP_HEIGHT);
    /* (GeneratePlanetSurface's TOPO_ALGO and CRATERED_ALGO case) */
    if (PlanDataPtr->num_faults)
        DeltaTopography (PlanDataPtr->num_faults, map, &r,
                PlanDataPtr->fault_depth);
    for (i = 0; i < PlanDataPtr->num_blemishes; ++i)
    {
        RECT crater_r;
        UWORD loword;

        loword = LOWORD (TFB_Random ());
        switch (HIBYTE (loword) & 31)
        {
            case 0:
                crater_r.extent.width = (LOBYTE (loword) % (MAP_HEIGHT >> 2))
                        + (MAP_HEIGHT >> 2);
                break;
            case 1:
            case 2:
            case 3:
            case 4:
                crater_r.extent.width = (LOBYTE (loword) % (MAP_HEIGHT >> 3))
                        + (MAP_HEIGHT >> 3);
                break;
            default:
                crater_r.extent.width = (LOBYTE (loword) % (MAP_HEIGHT >> 4))
                        + 4;
                break;
        }
        loword = LOWORD (TFB_Random ());
        crater_r.extent.height = crater_r.extent.width;
        crater_r.corner.x = HIBYTE (loword)
                % (MAP_WIDTH - crater_r.extent.width);
        crater_r.corner.y = LOBYTE (loword)
                % (MAP_HEIGHT - crater_r.extent.height);
        MakeCrater (&crater_r, map, PlanDataPtr->fault_depth << 2,
                -(PlanDataPtr->fault_depth << 2), FALSE);
    }
    if (PLANALGO (PlanDataPtr->Type) == CRATERED_ALGO)
        DitherMap (map);
    ValidateMap (map);
    TFB_SeedRandom (old_seed);
}
