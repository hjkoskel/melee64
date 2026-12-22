/*
 *  evc64.c - the C64 driver of the event oracle (evside.h): runs every
 *  scenario (evscen.h) against the port (evport.c, the game state at
 *  RES_GAME) and writes each one's Fletcher-16 hash of the day records,
 *  its days and its time in jiffies to g_ev_out, which
 *  tools/evoracle/vice-ev.sh reads and compares with the host's
 *  (evhost.c: the same hash, and on the host the port equals UQM).
 *
 *  g_ev_out: 'E', 'V' when done, the number of scenarios, then each
 *  one's hash (2), days (2), jiffies (3), and the cycles of the port's
 *  day (MoveGameClockDays (1), what the game pays): the average (2) and
 *  the most (3).  CIA #2's timers count the cycles (evport.c built
 *  with EV_TIMING calls ev_time_begin / ev_time_end around the day).
 *
 *  Strict C89.
 */

#include <conio.h>

#include "evside.h"
#include "evscen.h"

#define EV_OUT 12
unsigned char g_ev_out[3 + EV_NSCEN * EV_OUT];

extern unsigned char ev_s1, ev_s2;      /* fletch_c64.s */
void __fastcall__ ev_fletcher (const unsigned char *p, unsigned n);

static unsigned int days;
static unsigned long t_mark, t_sum, t_max;

/* CIA #2: timer A counts cycles down from $FFFF, timer B its underflows */
#define EV_CIA2 ((volatile unsigned char *) 0xDD00)

static void
cyc_start (void)
{
    EV_CIA2[0x0F] = 0;                     /* stop B */
    EV_CIA2[0x0E] = 0;                     /* stop A */
    EV_CIA2[0x04] = EV_CIA2[0x05] = 0xFF;
    EV_CIA2[0x06] = EV_CIA2[0x07] = 0xFF;
    EV_CIA2[0x0F] = 0x51;                  /* B: load, count A's underflows */
    EV_CIA2[0x0E] = 0x11;                  /* A: load, count cycles */
}

static unsigned long
cyc (void)
{
    unsigned char a0, a1, b0, b1, c1;

    /* again if B moved meanwhile (A's two bytes can be 256 off) */
    do
    {
        b0 = EV_CIA2[0x06];
        b1 = EV_CIA2[0x07];
        a1 = EV_CIA2[0x05];
        a0 = EV_CIA2[0x04];
        c1 = EV_CIA2[0x06];
    } while (b0 != c1 || b1 != EV_CIA2[0x07]);
    return ~((unsigned long) b1 << 24 | (unsigned long) b0 << 16
            | (unsigned) a1 << 8 | a0);
}

#define JIFFY ((volatile unsigned char *) 0xA0)

/* evport.c's side_day (EV_TIMING): the cycles of MoveGameClockDays */
void
ev_time_begin (void)
{
    t_mark = cyc ();
}

void
ev_time_end (void)
{
    unsigned long t = cyc () - t_mark;

    t_sum += t;
    if (t > t_max)
        t_max = t;
}

static void
day (const unsigned char *rec)
{
    ev_fletcher (rec, EV_REC_SIZE);
    ++days;
    if (!(days & 31))
        cputc ('.');
}

static unsigned long
jiffies (void)
{
    unsigned char a, b, c;

    do
    {
        a = JIFFY[0];
        b = JIFFY[1];
        c = JIFFY[2];
    } while (a != JIFFY[0] || b != JIFFY[1]);
    return (unsigned long) a << 16 | (unsigned) b << 8 | c;
}

int
main (void)
{
    unsigned char i;
    unsigned char *o = g_ev_out + 3;
    unsigned long t, avg;

    clrscr ();
    cputs ("uqm64 event oracle\r\n");
    for (i = 0; i < EV_NSCEN; ++i)
    {
        ev_s1 = ev_s2 = 0;
        days = 0;
        t_sum = t_max = 0;
        t = jiffies ();
        cyc_start ();
        ev_run (ev_scen[i], day);
        t = jiffies () - t;
        avg = days ? t_sum / days : 0;
        o[0] = ev_s1;
        o[1] = ev_s2;
        o[2] = (unsigned char) days;
        o[3] = (unsigned char) (days >> 8);
        o[4] = (unsigned char) t;
        o[5] = (unsigned char) (t >> 8);
        o[6] = (unsigned char) (t >> 16);
        o[7] = (unsigned char) avg;
        o[8] = (unsigned char) (avg >> 8);
        o[9] = (unsigned char) t_max;
        o[10] = (unsigned char) (t_max >> 8);
        o[11] = (unsigned char) (t_max >> 16);
        cprintf ("\r\n%u: hash %04x days %u\r\n"
                "   day: %lu cycles, at most %lu\r\n", i,
                (unsigned) ev_s2 << 8 | ev_s1, days, avg, t_max);
        o += EV_OUT;
    }
    g_ev_out[2] = EV_NSCEN;
    g_ev_out[1] = 0x56;             /* 'V' (not PETSCII) */
    g_ev_out[0] = 0x45;             /* 'E' */
    for (;;)
        ;
    return 0;
}
