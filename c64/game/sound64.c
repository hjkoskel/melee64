/*
 *  sound64.c - SID sound effects (see sound64.h).
 *
 *  Each effect restarts its voice's envelope (gate 0 -> 1) and lets the
 *  ADSR decay do the rest, so no per-frame work is needed.  Weapon and
 *  special sounds are per ship (g_sfx).
 *
 *  Strict C89.
 */

#include <stddef.h>
#include "sound64.h"
#include "battle64.h"
#include "display.h"
#include "music64.h"

#define SID 0xD400

#ifndef __CC65__                    /* C64: sound_c64.s */
/* hold: frames the effect owns the voice (the music leaves it alone) */
static void voice (unsigned char v, unsigned short freq, unsigned char wave,
        unsigned char ad, unsigned char sr, unsigned char hold)
{
    unsigned short base = (unsigned short) (SID + v * 7);
    mus_hold[v] = hold;             /* first: the music IRQ may come */
    disp_poke ((unsigned short) (base + 4), wave);          /* gate off */
    disp_poke ((unsigned short) (base + 0), (unsigned char) freq);
    disp_poke ((unsigned short) (base + 1), (unsigned char) (freq >> 8));
    disp_poke ((unsigned short) (base + 2), 0x00);          /* pulse 50% */
    disp_poke ((unsigned short) (base + 3), 0x08);
    disp_poke ((unsigned short) (base + 5), ad);
    disp_poke ((unsigned short) (base + 6), sr);
    disp_poke ((unsigned short) (base + 4), (unsigned char) (wave | 1));
}
#endif

void snd_init (void)
{
    unsigned char i;
    mus_stop ();
    for (i = 0; i < 0x18; ++i)
        disp_poke ((unsigned short) (SID + i), 0);
    disp_poke (SID + 0x18, 0x0F);       /* volume 15, no filter */
}

/* the winner's ditty, over the battle music (which then goes on) */
void snd_ditty (unsigned char side)
{
    const unsigned char *d = mus_ditty (side);
    if (d != NULL && g_snd_music)
        mus_over (d);
}

unsigned char g_snd_music = 1;

void snd_music (void)
{
    if (g_snd_music)
        mus_start (mus_battle);
}

/* each ship's weapon and special sound (ships64.c order): frequency
 * high byte, then waveform (high nibble: 1 triangle, 2 saw, 4 pulse,
 * 8 noise) and decay (low nibble), picked after UQM's effects.  Side 1
 * plays a quarter lower. */
#define TRI(d)   (0x10 | (d))
#define SAW(d)   (0x20 | (d))
#define PUL(d)   (0x40 | (d))
#define NOI(d)   (0x80 | (d))
const unsigned char g_sfx[B64_NUM_TYPES][4] =
{
    { 0x10, SAW (8), 0x50, PUL (4) },   /* Earthling: nuke / point defense */
    { 0x30, PUL (5), 0x14, SAW (7) },   /* Spathi: blaster / B.U.T.T.     */
    { 0x50, TRI (4), 0x30, NOI (9) },   /* Arilou: laser / hyperjump      */
    { 0x28, PUL (5), 0x08, TRI (10) },  /* Yehat: cannons / shield        */
    { 0x40, PUL (4), 0x04, NOI (11) },  /* Shofixti: dart / glory device  */
    { 0x20, NOI (6), 0x06, TRI (9) },   /* Ilwrath: hellfire / cloak      */
    { 0x0A, TRI (9), 0x18, TRI (10) },  /* Mycon: plasma / regenerate     */
    { 0x1C, SAW (7), 0x34, PUL (6) },   /* Ur-Quan: fusion / fighters     */
    { 0x20, TRI (6), 0x10, NOI (10) },  /* Androsynth: bubble / Blazer    */
    { 0x38, TRI (7), 0x14, PUL (7) },   /* Chenjesu: crystal / DOGI       */
    { 0x0C, SAW (3), 0x06, TRI (6) },   /* Chmmr: laser / tractor         */
    { 0x0C, NOI (8), 0x08, SAW (8) },   /* Druuge: cannon / furnace       */
    { 0x30, SAW (6), 0x08, NOI (11) },  /* Kohr-Ah: blade / F.R.I.E.D.    */
    { 0x2C, TRI (8), 0x48, PUL (8) },   /* Melnorme: pump-up / confusion  */
    { 0x44, PUL (3), 0x10, SAW (10) },  /* Mmrnmhrm: lasers / transform   */
    { 0x14, NOI (7), 0x20, PUL (6) },   /* Orz: howitzer / marines        */
    { 0x3C, PUL (4), 0x30, SAW (9) },   /* Pkunk: shots / insult          */
    { 0x40, NOI (5), 0x24, TRI (8) },   /* Slylandro: lightning / harvest */
    { 0x18, TRI (6), 0x06, NOI (5) },   /* Supox: glob / side thrust      */
    { 0x2C, PUL (5), 0x40, TRI (11) },  /* Syreen: dagger / song          */
    { 0x20, SAW (6), 0x0A, NOI (8) },   /* Thraddash: horn / afterburner  */
    { 0x18, NOI (5), 0x0C, SAW (7) },   /* Umgah: cone / retro jump       */
    { 0x38, PUL (5), 0x0C, TRI (9) },   /* Utwig: lances / shield         */
    { 0x40, SAW (4), 0x10, TRI (6) },   /* VUX: laser / limpets           */
    { 0x30, NOI (4), 0x0A, SAW (6) },   /* Zoq-Fot-Pik: spray / tongue    */
    { 0x28, PUL (5), 0x50, PUL (4) },   /* the flagship: guns / defense   */
    { 0x0C, NOI (9), 0x30, TRI (7) }    /* Sa-Matra: comet / sentinel     */
};
/* frames a decay lasts (the voice is the effect's that long) */
const unsigned char g_decay[16] =
{
    1, 2, 3, 4, 6, 9, 11, 12, 15, 38, 75, 75, 75, 75, 75, 75
};

#ifndef __CC65__                    /* C64: sound_c64.s */
/* sound k (0: weapon, 2: special) of side's ship on voice v */
static void ship_sfx (unsigned char v, unsigned char side, unsigned char k)
{
    const unsigned char *p = &g_sfx[B64_SHIP (&g_battle, side)->type][k];
    unsigned short f = (unsigned short) ((unsigned short) p[0] << 8);
    unsigned char wd = p[1];
    if (side)
        f = (unsigned short) (f - (f >> 2));
    voice (v, f, (unsigned char) (wd & 0xF0), (unsigned char) (wd & 0x0F),
            0x00, g_decay[wd & 0x0F]);
}

void snd_events (unsigned char sfx)
{
    if (sfx & SFX_BOOM)
        voice (2, 0x0600, 0x80, 0x0B, 0x00, 75);  /* noise, long decay */
    if (sfx & SFX_FIRE0)
        ship_sfx (0, 0, 0);
    else if (sfx & SFX_FIRE1)
        ship_sfx (0, 1, 0);
    if (sfx & SFX_SPECIAL)
        ship_sfx (1, (unsigned char) ((sfx & SFX_SPEC1) != 0), 2);
    else if (sfx & SFX_HIT)
        voice (1, 0x1800, 0x80, 0x05, 0x00, 6);   /* short noise */
    /* a ship destroyed: the winner's victory ditty (not if both died) */
    if ((sfx & (SFX_DIE0 | (SFX_DIE0 << 1))) == SFX_DIE0)
        snd_ditty (1);
    else if ((sfx & (SFX_DIE0 | (SFX_DIE0 << 1))) == (SFX_DIE0 << 1))
        snd_ditty (0);
}
#endif

/* the effects and the battle music stop (the end of a battle); a ditty
 * plays on */
void snd_off (void)
{
    mus_end_loop ();
    if (mus_busy)
        return;
    disp_poke (SID + 4, 0);
    disp_poke (SID + 11, 0);
    disp_poke (SID + 18, 0);
}
