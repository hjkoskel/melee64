/*
 *  orbsph64.c - ORBIT's overlay orbsph (orbsph64.h; orbsph.cfg at
 *  ORB_OVL_AT, its entry first: game/orbovl_c64.s): the turning planet's
 *  data from orbtopo's rows (the I/O out: their RAM under it), the
 *  turn's code (game/orbrend_c64.s) at ORB_REND, its first picture, the
 *  sprites' registers (not $D015: ORBIT's after its bm_init).
 *
 *  The light (planets.c GenerateSphereMask): from the sun, the planet's
 *  place the other way (normalize (-x, -y, 1.2 |(x, y)|): 0.64 across,
 *  0.77 out of the screen), on each pixel's normal (data/sphere64.h),
 *  in four shades (2 x 2 dithered): lit, two shaded (the colour's bits
 *  ANDed: 11 to 10 and 01), dark.
 *
 *  The host's check (tools/orbcheck) runs it too, in its own 64 K.
 *
 *  Strict C89.
 */

#include <string.h>

#define SPHERE64_DATA
#include "orbsph64.h"
#include "data/sphere64.h"

#ifdef __CC65__
#pragma static-locals (on)
#define AT(a) ((ph_u8 *) (a))
#define VIC ((volatile ph_u8 *) 0xD000)
extern ph_u8 orb_rend_rot, orb_rend_rn, orb_rend_dir, orb_rend_back,
        orb_rend_phase;
void __fastcall__ orb_rend_half (ph_u8 h);
extern ph_u8 _ORBREND_LOAD__[], _ORBREND_RUN__[], _ORBREND_SIZE__[];
#else
ph_u8 orb_mem[0x10000L];
#define AT(a) (orb_mem + (a))
ph_u8 orb_rend_rot, orb_rend_rn, orb_rend_dir, orb_rend_back,
        orb_rend_phase;
void orb_rend_half (ph_u8 h);       /* (tools/orbcheck/orbmodel.c) */
#endif

/* each row's records' end, map row (orbrend_c64.s RT) */
#define RTE AT (ORB_RENDT)
#define RTL AT (ORB_RENDT + SPH_SY)
#define RTH AT (ORB_RENDT + 2 * SPH_SY)

typedef char orb_rt_fits[1 / !!(ORB_RENDT + 3 * SPH_SY <= 0xD000u)];
typedef char orb_split[1 / !!(21 - SPH_OY == 17)];  /* (orbrend_c64.s) */

#define LZ 49                       /* the light out of the screen: 0.77
                                     * * 64 (across: 0.64 * 64) */
#define LXY 41

/* the light's terms (64 * 64): each pixel column's x, each row's y,
 * each z (sph_nz's); the normals' squares, each column's, row's (the
 * C64's: orbsphr_c64.s's, the bytes apart; the rows' one at a time) */
#ifdef __CC65__
extern ph_u8 orb_rb0, orb_rnb, orb_rdst, orb_rn, orb_thl[6], orb_thh[6],
        orb_trc[6], orb_txl[36], orb_txh[36], orb_qxl[36], orb_qxh[36],
        orb_tzl[65], orb_tzh[65];
extern ph_i16 orb_rty;
extern ph_u16 orb_rqy;
extern const ph_u8 *orb_rlon, *orb_usrc;
void orb_recs_row (void);
void __fastcall__ orb_unrow (ph_u8 *row);
#define SET2(l, h, k, v) (l[k] = (ph_u8) (v), h[k] = (ph_u8) ((v) >> 8))
#define SET_TX(k, v) SET2 (orb_txl, orb_txh, k, (ph_u16) (v))
#define SET_QX(k, v) SET2 (orb_qxl, orb_qxh, k, (ph_u16) (v))
#define SET_TZ(k, v) SET2 (orb_tzl, orb_tzh, k, (ph_u16) (v))
#else
static ph_i16 tx[36], ty[SPH_SY], tz[65];
static ph_u16 qx[36], qy[SPH_SY];
#define SET_TX(k, v) (tx[k] = (ph_i16) (v))
#define SET_QX(k, v) (qx[k] = (ph_u16) (v))
#define SET_TZ(k, v) (tz[k] = (ph_i16) (v))
#endif

/* the shades: the light d (0 .. 4096) * 5, 2 x 2 dithered (0, 2048,
 * 3072, 1024 / 4096 more), each 4096 a shade (3: lit, from 3 / 5 on);
 * so the shade is how many of its dither's thresholds d reaches (each
 * (s 4096 - dither) / 5 rounded up); 0 (the dark side): the first
 * dither's pixel the darkest shade (a trace of it) */
static const ph_i16 th[4][3] =
{
    { 820, 1639, 2458 }, { 410, 1229, 2048 }, { 205, 1024, 1844 },
    { 615, 1434, 2253 }
};

void
orb_sph_main (void)
{
    orb_sph *s = &orb_sp;
    ph_u8 *row = 0, j, k;
    ph_u16 a = ORB_MAP0;
    ph_i16 lx, ly;
    ph_u8 ang, dj;
#ifndef __CC65__
    const ph_u8 *lon = sph_lon, *src;
    ph_u8 x, c = 0;
    ph_u8 pix[4], b, m, n, px;
    ph_i16 d, tyj;
    ph_u16 r;
    const ph_i16 *t;
#endif

#ifdef __CC65__
    __asm__ ("sei");
    *(volatile ph_u8 *) 1 = 0x34;
#endif
    /* orbtopo's rows out of the way of the map's */
    memmove (AT (ORB_PACKED2), AT (ORB_PACKED), SPH_SY * ORB_HROW);
#ifdef __CC65__
    orb_usrc = AT (ORB_PACKED2);
#else
    src = AT (ORB_PACKED2);
#endif
    for (j = 0; j < SPH_SY; ++j)
    {
        if (!j || sph_hrow[j] != sph_hrow[j - 1])
        {
            /* the next map row: its colours (levels + 1), its first
             * columns again after its last */
            if (a < ORB_MAP1 && (ph_u16) (a + ORB_ROW) > ORB_MAP0_END)
                a = ORB_MAP1;
            row = AT (a);
#ifdef __CC65__
            orb_unrow (row);
#else
            for (x = 0; x < ORB_HW; ++x)
            {
                if (!(x & 3))
                    c = *src++;
                row[x] = (ph_u8) ((c >> 6) + 1);
                c = (ph_u8) (c << 2);
            }
            memcpy (row + ORB_HW, row, ORB_ROW - ORB_HW);
#endif
            RTL[j] = (ph_u8) a;
            RTH[j] = (ph_u8) (a >> 8);
            a += ORB_ROW;
        }
        else
        {
            RTL[j] = RTL[j - 1];
            RTH[j] = RTH[j - 1];
        }
    }

    /* the light */
    ang = ph_arctan ((ph_i16) -s->sun_x, (ph_i16) -s->sun_y);
    lx = ph_cosine (ang, LXY);
    ly = ph_sine (ang, LXY);
    for (k = 0; k < 36; ++k)
    {
        SET_TX (k, sph_nx[k] * lx);
        SET_QX (k, sph_nx[k] * sph_nx[k]);
    }
    for (k = 0; k < 65; ++k)
        SET_TZ (k, sph_nz[k] * LZ);

    /* the records: each sprite byte with a pixel not dark */
#ifdef __CC65__
    orb_rlon = sph_lon;
    orb_rn = 0;
    for (j = 0; j < SPH_SY; ++j)
    {
        orb_rb0 = sph_b0[j];
        orb_rnb = sph_nb[j];
        orb_rdst = (ph_u8) (3 * ((j + SPH_OY) % 21));
        dj = (ph_u8) ((j & 1) << 1);
        for (k = 0; k < 3; ++k)
        {
            orb_thl[k] = (ph_u8) th[dj][k];
            orb_thh[k] = (ph_u8) (th[dj][k] >> 8);
            orb_thl[k + 3] = (ph_u8) th[dj | 1][k];
            orb_thh[k + 3] = (ph_u8) (th[dj | 1][k] >> 8);
        }
        orb_trc[0] = (ph_u8) !dj;
        orb_rty = (ph_i16) (sph_ny[j] * ly);
        orb_rqy = (ph_u16) (sph_ny[j] * sph_ny[j]);
        orb_recs_row ();
        RTE[j] = orb_rn;
    }
#else
    for (k = 0; k < SPH_SY; ++k)
    {
        ty[k] = (ph_i16) (sph_ny[k] * ly);
        qy[k] = (ph_u16) (sph_ny[k] * sph_ny[k]);
    }
    for (j = 0, n = 0; j < SPH_SY; ++j)
    {
        tyj = ty[j];
        dj = (ph_u8) ((j & 1) << 1);
        for (b = sph_b0[j]; b < sph_b0[j] + sph_nb[j]; ++b)
        {
            m = 0;
            for (k = 0, px = (ph_u8) (b << 2); k < 4; ++k, ++px)
            {
                m <<= 2;
                x = *lon++;
                if (x == SPH_LON_NONE)
                {
                    pix[k] = 0;
                    continue;
                }
                pix[k] = x;
                r = (ph_u16) (qx[px] + qy[j]) >> 6;
                d = (ph_i16) (tx[px] + tyj + tz[r > 64 ? 64 : r]);
                t = th[(px & 1) | dj];
                m |= d >= t[2] ? 3 : d >= t[1] ? 2 : d >= t[0] ? 1
                        : !((px & 1) | dj);
            }
            if (!m)
                continue;
            AT (ORB_P0)[n] = pix[0];
            AT (ORB_P1)[n] = pix[1];
            AT (ORB_P2)[n] = pix[2];
            AT (ORB_P3)[n] = pix[3];
            AT (ORB_MSK)[n] = m;
            AT (ORB_DST)[n] = (ph_u8) (3 * ((j + SPH_OY) % 21)
                    + sph_coloff[b]);
            ++n;
        }
        RTE[j] = n;
    }
#endif

    /* the code, its first picture (sprites 0), shown */
    memset (AT (ORB_SPR), 0, 768);
#ifdef __CC65__
    memcpy (_ORBREND_RUN__, _ORBREND_LOAD__, (ph_u16) _ORBREND_SIZE__);
#endif
    orb_rend_rot = orb_rend_rn = 0;
    orb_rend_dir = (ph_u8) (s->tilt & 1 ? ORB_HW - 1 : 1);
    orb_rend_back = 0;
    orb_rend_phase = 0;
    orb_rend_half (0);
    orb_rend_half (1);
    orb_rend_back = 1;
    for (k = 0; k < 6; ++k)
        AT (0xC3F8u)[k] = (ph_u8) (ORB_BLOCK + k);
#ifdef __CC65__
    *(volatile ph_u8 *) 1 = 0x35;
    __asm__ ("cli");

    /* the sprites: multicolour, twice as tall, in front */
    VIC[0x1C] = 0x3F;
    VIC[0x17] = 0x3F;
    VIC[0x1D] = 0;
    VIC[0x1B] = 0;
    VIC[0x10] = 0;
    VIC[0x25] = s->col[0];
    VIC[0x26] = s->col[2];
    for (k = 0; k < 6; ++k)
    {
        VIC[0x27 + k] = s->col[1];
        VIC[k << 1] = (ph_u8) (ORB_SPR_X + 24 * (k % 3));
        VIC[(k << 1) + 1] = (ph_u8) (ORB_SPR_Y + (k < 3 ? 0 : 42));
    }
#endif
}
