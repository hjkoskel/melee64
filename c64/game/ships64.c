/*
 *  ships64.c - MELEE64 ship table (values from ../uqm/src/uqm/ships/).
 *
 *  Order must match tools/mkgfx.py (sprite frames / colours).
 *
 *  Strict C89.
 */

#include "ships64.h"

#include <stddef.h>

static const b64_ship_desc g_ships[B64_ROWS] =
{
    /* Earthling Cruiser (human.c): nuke = MISSILE_SPEED max(24,40)=40,
     * accelerates to 80, life 60, dmg 4, track wait 3, offset 42+8.
     * Special: point-defence laser, range 100. */
    { "EARTHLING",  11, 18, 18,  1,  8, 24,  3, 1, 4, 10,  9,  9,  4,  6,
       40,  60,   4,   1,  50,   3, 180, 0 },
    /* Spathi Eluder (spathi.c): gun speed 120, life 10, dmg 1, offset
     * 16+1.  Special: B.U.T.T. speed 32, life 30, dmg 2. */
    { "SPATHI",     18, 30, 10,  1, 10, 48, 12, 1, 1,  0,  7,  2,  3,  5,
      120,  10,   1,   1,  17,   0,   0, 0 },
    /* Arilou Skiff (arilou.c): auto-aim laser, range 100+9, dmg 1.
     * Inertialess (THRUST_INCREMENT == MAX_THRUST).  Special: hyperjump. */
    { "ARILOU",     16,  6, 20,  1,  6, 40, 40, 0, 0,  1,  2,  2,  3,  1,
        0,   1,   1,   1,   9,   0, 109, DF_INERTIALESS },
    /* Yehat Terminator (yehat.c): twin shots speed 80, life 10, dmg 1,
     * offset 16+1.  Special: shield, SHIELD_LIFE 10. */
    { "YEHAT",      23, 20, 10,  2,  6, 30,  6, 2, 2,  0,  2,  1,  3,  3,
       80,  10,   1,   1,  17,   0,   0, 0 },
    /* Shofixti Scout (shofixti.c): dart speed 96, life 10, dmg 1,
     * offset 15+1.  Special: Glory device, range 180, max damage 18. */
    { "SHOFIXTI",    5,  6,  4,  1,  9, 35,  5, 1, 0,  3,  0,  1,  0,  1,
       96,  10,   1,   1,  16,   0,   0, 0 },
    /* Ilwrath Avenger (ilwrath.c): hellfire speed 25 (+ship velocity),
     * life 8, dmg 1, offset 29.  Special: cloak. */
    { "ILWRATH",    10, 22, 16,  4,  4, 25,  5, 2, 0,  0, 13,  1,  3,  7,
       25,   8,   1,   1,  29,   0,   0, 0 },
    /* Mycon Podship (mycon.c): plasmoid speed 32, life 11*13=143, dmg 10
     * fading with age, track wait 1, offset 24.  Special: regenerate 4
     * crew for a full battery. */
    { "MYCON",      21, 20, 40,  1,  4, 27,  9, 6, 6,  5,  0, 20, 40,  7,
       32, 143,  10,  10,  24,   1, 180, 0 },
    /* Ur-Quan Dreadnought (urquan.c): fusion blast speed 80, life 20,
     * hits 10, dmg 6, offset 32+8.  Special: fighters. */
    { "UR-QUAN",    30, 42, 42,  1,  4, 30,  6, 4, 6,  6,  9,  6,  8, 10,
       80,  20,   6,  10,  40,   0,   0, 0 },

    /* Androsynth Guardian (androsyn.c): bubbles speed 32, life 200, dmg 2,
     * hits 3, offset 14+3, track 2.  Special: Blazer form. */
    { "ANDROSYNTH", 15, 20, 24,  1,  8, 24,  3, 4, 0,  0,  0,  3,  2,  6,
       32, 200,   2,   3,  17,   2,   0, 0 },
    /* Chenjesu Broodhome (chenjesu.c): crystal speed 64, life 90, dmg 6,
     * hits 10, offset 16.  Special: DOGI, cost = all energy. */
    { "CHENJESU",   28, 36, 30,  1,  4, 27,  3, 6, 4,  0,  0,  5, 30, 10,
       64,  90,   6,  10,  16,   0,   0, 0 },
    /* Chmmr Avatar (chmmr.c): laser range 150+18.  Special: tractor beam;
     * three ZapSats. */
    { "CHMMR",      30, 42, 42,  1,  1, 35,  7, 3, 5,  0,  0,  2,  1, 10,
        0,   1,   2,   1,  18,   0, 168, 0 },
    /* Druuge Mauler (druuge.c): cannon speed 120, life 20, dmg 6, hits 4,
     * offset 24+6, recoil.  Special: crew to energy (UQM's cost 16 is the
     * energy gained: cost 0 here). */
    { "DRUUGE",     17, 14, 32,  1, 50, 20,  2, 4, 1, 10, 30,  4,  0,  5,
      120,  20,   6,   4,  30,   0,   0, 0 },
    /* Kohr-Ah Marauder (blackurq.c): blade speed 64, life 64, dmg 4,
     * hits 10, offset 28+9.  Special: F.R.I.E.D. ring. */
    { "KOHR-AH",    30, 42, 42,  1,  4, 30,  6, 4, 6,  6,  9,  6, 21, 10,
       64,  64,   4,  10,  37,   0,   0, 0 },
    /* Melnorme Trader (melnorme.c): pump-up speed 180, life 10, dmg 2+,
     * offset 24.  Special: confusion pulse. */
    { "MELNORME",   18, 20, 42,  1,  4, 36,  6, 4, 4,  1, 20,  5, 20,  7,
      180,  10,   2,   1,  24,   0,   0, 0 },
    /* Mmrnmhrm X-Form (mmrnmhrm.c): lasers range 125+16, dmg 1.
     * Special: transform to Y-Wing (missiles). */
    { "MMRNMHRM",   19, 20, 10,  2,  6, 20,  5, 2, 1,  0,  0,  1, 10,  3,
        0,   1,   1,   1,  16,   0, 141, 0 },
    /* Orz Nemesis (orz.c): turret shot speed 120, life 12, dmg 3, hits 2,
     * offset 14+1.  Special: turret turn / marines. */
    { "ORZ",        23, 16, 20,  1,  6, 35,  5, 1, 0,  4, 12,  6,  0,  4,
      120,  12,   3,   2,  15,   0,   0, 0 },
    /* Pkunk Fury (pkunk.c): three shots speed 96, life 5, dmg 1, offset
     * 15+1.  Special: insults (energy); reincarnation. */
    { "PKUNK",      20,  8, 12,  0,  0, 64, 16, 0, 0,  0, 16,  1,  0,  1,
       96,   5,   1,   1,  16,   0,   0, 0 },
    /* Slylandro Probe (slylandr.c): lightning, dmg 1.  Special: harvest
     * asteroids for energy. */
    { "SLYLANDRO",  17, 12, 20,  0, 10, 60, 60, 0, 0, 17, 20,  2,  0,  1,
        0,   1,   1,   1,   9,   0,  96, 0 },
    /* Supox Blade (supox.c): glob speed 120, life 10, dmg 1, offset 23+2.
     * Special: sideways / reverse thrust. */
    { "SUPOX",      16, 12, 16,  1,  4, 40,  8, 1, 0,  2,  0,  1,  1,  4,
      120,  10,   1,   1,  25,   0,   0, 0 },
    /* Syreen Penetrator (syreen.c): dagger speed 120, life 10, dmg 2,
     * offset 30+3.  Special: song, enemy crew abandons ship. */
    { "SYREEN",     13, 12, 16,  1,  6, 36,  9, 1, 1,  8, 20,  1,  5,  2,
      120,  10,   2,   1,  33,   0,   0, 0 },
    /* Thraddash Torch (thradd.c): horn speed 120, life 15, dmg 1, hits 2,
     * offset 9+3.  Special: afterburner with napalm. */
    { "THRADDASH",  10,  8, 24,  1,  6, 28,  7, 1, 0, 12,  0,  2,  1,  7,
      120,  15,   1,   2,  12,   0,   0, 0 },
    /* Umgah Drone (umgah.c): antimatter cone, dmg 1.  Special: retro
     * jump.  Energy refills all at once every 150 frames. */
    { "UMGAH",       7, 10, 30, 30,150, 18,  6, 4, 3,  0,  2,  0,  1,  1,
        0,   1,   1, 100,   0,   0,  40, 0 },
    /* Utwig Jugger (utwig.c): six lances speed 120, life 10, dmg 1,
     * offset 9+1.  Special: shield that turns hits into energy. */
    { "UTWIG",      22, 20, 20,  0,255, 36,  6, 1, 6,  7, 12,  0,  1,  8,
      120,  10,   1,   1,  10,   0,   0, 0 },
    /* VUX Intruder (vux.c): laser range 150+12, dmg 1.  Special: limpets
     * (speed 25, life 80); warps in close. */
    { "VUX",        12, 20, 40,  1,  8, 21,  7, 6, 4,  0,  7,  1,  2,  6,
        0,   1,   1,   1,  12,   0, 162, 0 },
    /* Zoq-Fot-Pik Stinger (zoqfot.c): spit speed 40, life 10, dmg 1,
     * offset 13.  Special: tongue, dmg 12. */
    { "ZOQFOTPIK",   6, 10, 10,  1,  4, 40, 10, 1, 0,  0,  6,  1,  7,  5,
       40,  10,   1,   1,  13,   0,   0, 0 },

    /* the campaign's flagship (sis_ship.c), before its modules
     * (races/flagship.c builds the row from b64_sis): crew and energy
     * MAX_CREW_SIZE / MAX_ENERGY_SIZE, the blaster speed 24 UQM px,
     * life 12, dmg 2, hits 2, offset 28+8 (the gun's; more for the
     * blaster and the cannon) */
    { "FLAGSHIP",   16, 42, 42,  1, 10, 10,  4,17, 6,  6,  9,  1,  0, 10,
       96,  12,   2,   2,  36,   0,   0, 0 }
#ifndef PRG_MELEE
    ,
    /* the Sa-Matra (lastbat.c): crew 1 (immune), never moves (mass
     * over 100: immovable, battle64.c), comets every 240 frames (speed
     * 12 UQM px, damage 2, 12 hits, homing every 4th frame) and
     * sentinels every 72 (races/samatra.c) */
    { "SA-MATRA",   16,  1, 42,  1,  6,  0,  0, 0, 0,240, 72,  2,  3,200,
       48,   2,   2,  12,   0,   3,   0, 0 }
#endif
};

#if !(defined (__CC65__) && defined (UQM_CAMP))  /* (UQM64's BATTLE: unused, C64FULLUQMPORT.md section 5.6) */
int b64_ship_count (void)
{
    return B64_NUM_SHIPS;           /* (SuperMelee's) */
}
#endif

const b64_ship_desc *b64_ship_get (int index)
{
    if (index < 0 || index >= B64_ROWS)
        return NULL;
    return &g_ships[index];
}
