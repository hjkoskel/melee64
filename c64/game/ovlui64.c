/*
 *  ovlui64.c - the screen's small parts of the COMM program's overlays
 *  "sb" (game/sbovl64.c: the outfit, the shipyard) and "mn"
 *  (game/menuovl64.c: the ship's menu): compiled into each.
 *
 *  C89 (cc65), built with game/commshim on the include path.  SB_HOST:
 *  the host's build for test_sbui.c.
 */

#include <stdlib.h>
#include <string.h>

#include "game/commrt64.h"
#include "game/input64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#ifdef SB_HOST
extern ph_u8 sb_host_vic[64];
char *sb_ultoa (unsigned long v, char *s, int radix);
#define VIC sb_host_vic
#define ultoa sb_ultoa
#define SB_SFX(n) ((void) 0)
#else
extern volatile unsigned char frame_count;  /* irq_c64.s */
#define VIC ((volatile ph_u8 *) 0xD000)
#include "game/music64.h"
#define SB_SFX(n) sfx_play (n)      /* (COMM's menu sounds) */
#endif

#define C_YELLOW  7
#define C_LTRED  10
#define C_GREY   12

ph_u8 sb_msg_y;                     /* sb_message's row (the overlay's) */
static char nbuf[12];

void sb_frames (ph_u8 n)
{
#ifndef SB_HOST
    ph_u8 f;

    while (n--)
    {
        f = frame_count;
        while (frame_count == f)
            ;
    }
#else
    (void) n;
#endif
}

void sb_num (ph_u8 x, ph_u8 y, ph_u32 v, ph_u8 col)
{
    ultoa (v, nbuf, 10);
    comm_print (x, y, nbuf, col);
}

void sb_message (const char *s)
{
    comm_clear (sb_msg_y, sb_msg_y);
    if (s)
        comm_print ((ph_u8) ((40 - strlen (s)) / 2), sb_msg_y, s, C_LTRED);
}

void sb_help (const char *a, const char *b)
{
    comm_clear (22, 23);
    comm_print ((ph_u8) ((40 - strlen (a)) / 2), 22, a, C_GREY);
    if (b)
        comm_print ((ph_u8) ((40 - strlen (b)) / 2), 23, b, C_GREY);
}

void sb_screen (const char *t)
{
    VIC[0x11] = 0x0B;
    comm_clear (0, 24);
    comm_print ((ph_u8) ((40 - strlen (t)) / 2), 0, t, C_YELLOW);
    comm_rule (1);
}

/* a key pressed (the arrows repeat while held; fire and back once) */
ph_u8 sb_key (void)
{
    static ph_u8 last, held;
    ph_u8 j;

    for (;;)
    {
        sb_frames (1);
        j = comm_keys ();
        if (!j)
        {
            last = held = 0;
            continue;
        }
        if (j != last)
        {
            last = j;
            held = 0;
            /* UQM's menu sounds (gameinp.c): a move, a choice */
            if (j & IN_FIRE)
                SB_SFX (SFX_OK);
            else if (!(j & IN_BACK))
                SB_SFX (SFX_MOVE);
            return j;
        }
        if (j & (IN_FIRE | IN_BACK))
            continue;
        if (++held >= 18 && !(held & 3))
        {
            SB_SFX (SFX_MOVE);
            return j;
        }
    }
}
