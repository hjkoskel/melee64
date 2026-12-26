/*
 *  orbmodel.c - the host's model of ORBIT's turning planet's code under
 *  the I/O (game/orbrend_c64.s: the half pictures, the tick) and the
 *  checks' CRC (orbmodel.h).
 *
 *  Strict C89.
 */

#include "game/orbsph64.h"
#include "data/sphere64.h"
#include "tools/orbcheck/orbmodel.h"

#define AT(a) (orb_mem + (a))

/* the model of orbrend_c64.s _orb_rend_half */
void
orb_rend_half (ph_u8 h)
{
    ph_u8 *spr = AT (ORB_SPR + orb_rend_back * 384u + h * 192u);
    const ph_u8 *rt = AT (ORB_RENDT), *m;
    ph_u8 j = (ph_u8) (h ? 17 : 0), jend = (ph_u8) (h ? SPH_SY : 17);
    unsigned y = h ? rt[16] : 0;

    for (; j < jend; ++j)
    {
        m = AT (rt[SPH_SY + j] | rt[2 * SPH_SY + j] << 8) + orb_rend_rn;
        for (; y < rt[j]; ++y)
            spr[AT (ORB_DST)[y]] = (ph_u8) ((m[AT (ORB_P0)[y]] << 6
                    | m[AT (ORB_P1)[y]] << 4 | m[AT (ORB_P2)[y]] << 2
                    | m[AT (ORB_P3)[y]]) & AT (ORB_MSK)[y]);
    }
}

/* the model of the tick (orbrend_c64.s tick) */
void
orb_model_tick (void)
{
    ph_u8 k;

    ++orb_rend_phase;
    if (orb_rend_phase == 1)
    {
        orb_rend_rn = (ph_u8) ((orb_rend_rot + orb_rend_dir) % ORB_HW);
        orb_rend_half (0);
    }
    else if (orb_rend_phase == 2)
        orb_rend_half (1);
    else if (orb_rend_phase >= 5)
    {
        orb_rend_phase = 0;
        orb_rend_rot = orb_rend_rn;
        for (k = 0; k < 6; ++k)
            AT (0xC3F8u)[k] = (ph_u8) (ORB_BLOCK + orb_rend_back * 6 + k);
        orb_rend_back ^= 1;
    }
}

ph_u16
orb_crc (const ph_u8 *p, unsigned n, ph_u16 c)
{
    unsigned i, b;

    for (i = 0; i < n; ++i)
    {
        c ^= (ph_u16) (p[i] << 8);
        for (b = 0; b < 8; ++b)
            c = (ph_u16) (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1);
    }
    return c;
}
