/*
 *  randtest64.c - game/rand_c64.s against TFB_Random's C (gstate64.c):
 *  the step of edge seeds and of 20000 others (a 32-bit LCG's), a
 *  CRC-16 of the results.  On the host it prints the CRC; on the C64
 *  (tools/vicesys.sh's first part) it stores 'R' 'N' and the CRC at
 *  $C000.  RAND_FUSED (LANDER's): each step TFB_Random's, on the seed
 *  in g_uqm (res64.h RES_GAME + gstate64.h's offset: rand_c64.s SEED),
 *  which must hold what it returns.  Strict C89.
 */

#ifndef __CC65__
#include <stdio.h>
#endif

typedef unsigned long u32;

#ifdef __CC65__
u32 __fastcall__ tfb_step (u32 s);
void tfb_init (void);               /* (RAND_FAST: its table) */
#ifdef RAND_FUSED
u32 TFB_Random (void);
#define SEED (*(volatile u32 *) (0xB6E0u + 863u))
#endif
#else
static u32
tfb_step (u32 s)
{
    s = (16807uL * (s % 127773uL) - 2836uL * (s / 127773uL)) & 0xFFFFFFFFuL;
    if (s > 2147483647uL)
        s -= 2147483647uL;
    else if (!s)
        s = 1;
    return s;
}
#endif

static const u32 edge[] =
{
    0, 1, 2, 127772uL, 127773uL, 127774uL, 255546uL, 2147483646uL,
    2147483647uL, 2147483648uL, 2147483649uL, 4294967294uL, 4294967295uL,
    65535uL, 65536uL, 16807uL, 0x7FFF0000uL, 0xFFFF0000uL, 0x0001F31DuL,
    127773uL * 33613uL, 127773uL * 33614uL, 127773uL * 33614uL - 1
};

static unsigned crc;

static void
crc8 (unsigned char v)
{
    unsigned char b;

    crc ^= (unsigned) v << 8;
    for (b = 0; b < 8; ++b)
        crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
#ifndef __CC65__
    crc &= 0xFFFF;
#endif
}

static void
step (u32 s)
{
#ifdef RAND_FUSED
    SEED = s;
    s = TFB_Random ();
    if (SEED != s)
        crc ^= 0x5A5A;              /* (not the seed: a wrong CRC) */
#else
    s = tfb_step (s);
#endif
    crc8 ((unsigned char) s);
    crc8 ((unsigned char) (s >> 8));
    crc8 ((unsigned char) (s >> 16));
    crc8 ((unsigned char) (s >> 24));
}

int
main (void)
{
    unsigned i;
    u32 x = 1, s;

#ifdef RAND_FAST
    tfb_init ();
#endif
    crc = 0xFFFF;
    for (i = 0; i < sizeof edge / sizeof edge[0]; ++i)
        step (edge[i]);
    /* where Schrage's t changes sign (s % Q near R * (s / Q) / A: UQM's
     * "t > M" step, rand_c64.s RAND_FAST's test of it) */
    for (s = 1; s < 16808; s += 37)
        for (i = 0; i < 5; ++i)
            step (127773uL * s + (2836uL * s) / 16807uL + i - 2);
    for (i = 0; i < 20000; ++i)
    {
        x = (x * 1664525uL + 1013904223uL) & 0xFFFFFFFFuL;
        step (x);
        /* and a seed of the sequence (as the game's are) */
        s = x % 2147483647uL;
        step (s);
    }
#ifdef __CC65__
    ((unsigned char *) 0xC000)[2] = (unsigned char) crc;
    ((unsigned char *) 0xC000)[3] = (unsigned char) (crc >> 8);
    ((unsigned char *) 0xC000)[0] = 0x52;   /* 'R' 'N' in ASCII */
    ((unsigned char *) 0xC000)[1] = 0x4E;
    for (;;)
        ;
#else
    printf ("rand %04x\n", crc);
#endif
    return 0;
}
