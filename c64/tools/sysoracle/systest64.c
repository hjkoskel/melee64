/*
 *  systest64.c - the solar system oracle's port side on the C64
 *  (tools/vicesys.sh): sysport.c's records of a new game's 502 stars,
 *  made by cc65's build, their CRCs as sysrun.c prints them, and the
 *  cycles they took, in g_sys_out:
 *
 *    $F000: 'S' 'Y', the CRC of all records with the conversations'
 *    ships surviving (2: sysrun.c's "all"), then per star: the CRC (2)
 *    of its record with them destroyed, the cycles of entering the
 *    system (sys_load: the planets, 3, in 256s) and of the whole record
 *    (sys_star: the moons, every world's orbit and nodes, 3, in 256s)
 *
 *  The record is made at $E000: the RAM under the KERNAL, banked out
 *  with the interrupts off (the cycles are the CPU's).  A new game's
 *  systems do not move the clock (only the hypnotized captain's jump
 *  does), so the two modes' records may come in turns.  Strict C89.
 */

#include "game/sysgen64.h"

#include "evside.h"
#include "sysside.h"

#define OUT_STAR 8
#define g_sys_out ((unsigned char *) 0xF000)    /* 4 + 8 * 502 */
#define rec ((unsigned char *) 0xE000)          /* SYS_REC_MAX */
static const unsigned char new_game[] = { OP_NEW, OP_END };

static void
no_day (const unsigned char *r)
{
    (void) r;
}

/* no fuzzing here */
void
sys_world_masks (unsigned star, unsigned planet, unsigned moon,
        unsigned long masks[3])
{
    (void) star;
    (void) planet;
    (void) moon;
    masks[0] = masks[1] = masks[2] = 0;
}

static unsigned
crc16 (unsigned crc, const unsigned char *p, unsigned n)
{
    unsigned char b;

    while (n--)
    {
        crc ^= (unsigned) *p++ << 8;
        for (b = 0; b < 8; ++b)
            crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}

/* CIA #2's timers as one 32-bit counter, counting down (A: cycles, B:
 * A's underflows) */
#define CIA2 ((volatile unsigned char *) 0xDD00)

static void
cyc_start (void)
{
    CIA2[0x0F] = 0;
    CIA2[0x0E] = 0;
    CIA2[0x04] = CIA2[0x05] = CIA2[0x06] = CIA2[0x07] = 0xFF;
    CIA2[0x0F] = 0x51;
    CIA2[0x0E] = 0x11;
}

static unsigned long
cyc (void)
{
    unsigned char a0, a1, b0, b1;

    do
    {
        b1 = CIA2[0x07];
        b0 = CIA2[0x06];
        a1 = CIA2[0x05];
        a0 = CIA2[0x04];
    }
    while (b0 != CIA2[0x06]);
    return ~((unsigned long) b1 << 24 | (unsigned long) b0 << 16
            | (unsigned) a1 << 8 | a0);
}

static void
put_cyc (unsigned char *o, unsigned long t)
{
    o[0] = (unsigned char) (t >> 8);
    o[1] = (unsigned char) (t >> 16);
    o[2] = (unsigned char) (t >> 24);
}

int
main (void)
{
    unsigned k, len, all = 0;      /* sysrun.c's */
    unsigned char *o;
    unsigned long t;

    __asm__ ("sei");
    *(volatile unsigned char *) 1 = 0x35;           /* RAM at $E000 */
    *(volatile unsigned char *) 0xD011 &= 0xEF;     /* no badlines */
    cyc_start ();
    ev_run (new_game, no_day);

    for (k = 0, o = g_sys_out + 4; k < SYS_STARS; ++k, o += OUT_STAR)
    {
        t = cyc ();
        g_uqm.star_index = star_table[k].index;
        sys_load ((ph_u16) k);
        g_uqm.star_index = 0;
        put_cyc (o + 2, cyc () - t);

        sys_mode = SYS_KILLED;
        t = cyc ();
        len = sys_star (k, rec);
        put_cyc (o + 5, cyc () - t);
        len = crc16 (0xFFFF, rec, len);
        o[0] = (unsigned char) len;
        o[1] = (unsigned char) (len >> 8);

        sys_mode = SYS_SURVIVED;
        all = crc16 (all, rec, sys_star (k, rec));
    }
    g_sys_out[2] = (unsigned char) all;
    g_sys_out[3] = (unsigned char) (all >> 8);
    g_sys_out[0] = 0x53;                /* 'S' 'Y' in ASCII (not cc65's */
    g_sys_out[1] = 0x59;                /* PETSCII literals)            */
    *(volatile unsigned char *) 0xD011 |= 0x10;
    for (;;)
        ;
    return 0;
}
