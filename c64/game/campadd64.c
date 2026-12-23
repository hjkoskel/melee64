/*
 *  campadd64.c - camp_add (campcall64.h): HYPER's encounter ships (the
 *  systems' come from their groups, campsys64.c).
 *
 *  Strict C89.
 */

#include "campcall64.h"
#include "gstate64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif
#define C g_res.u.camp

void camp_add (ph_u8 race, ph_u8 crew)
{
    ph_u8 i = C.n, j, name;

    do
    {
        /* PickCaptainName */
        name = (ph_u8) (((ph_u8) TFB_Random () & 15) + 5);
        for (j = 0; j < i; ++j)
            if (C.name[j] == name && C.race[j] == race)
                break;
    } while (j < i);
    C.race[i] = race;
    C.crew[i] = crew;
    C.name[i] = name;
    C.n = (ph_u8) (i + 1);
}
