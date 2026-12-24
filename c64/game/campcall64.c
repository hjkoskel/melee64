/*
 *  campcall64.c - a campaign battle from the HYPER, SOLARSYS and ORBIT
 *  programs (campcall64.h).
 *
 *  Strict C89.
 */

#include "campcall64.h"
#include "gstate64.h"

/* cc65: locals in static memory; g_res is at a fixed address (C64) */
#ifdef __CC65__
#pragma static-locals (on)
#endif
#define C g_res.u.camp

#define THRADDASH_BODY_THRESHOLD 25 /* globdata.h */

/* (the battle's flags and its result: COMM's, main_comm.c to_battle) */
void camp_call (ph_u8 back, ph_u8 conv)
{
    g_uqm.comm = conv;
    C.back = back;
    C.flags &= RBF_AUTO | RBF_TALK;     /* (a test's only: no player) */
    g_res.battle = RES_BATTLE_NONE;     /* (COMM's, after the talk) */
    g_res.next = PRG_ID_COMM;
    g_res.prev = back;
#ifdef __CC65__
    res_switch ();
#endif
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
ph_u8 camp_back (void)
{
    ph_u8 n;

    if (g_res.battle != RES_BATTLE_CAMP)
        return 0;
    g_res.battle = RES_BATTLE_NONE;
    /* encount.c UninitEncounter */
    if (C.killed && C.race[0] == THRADDASH_SHIP && !GET_GS1 (THRADD_MANNER))
    {
        n = (ph_u8) (C.killed + GET_GAME_STATE (THRADDASH_BODY_COUNT));
        if (n > THRADDASH_BODY_THRESHOLD)
            n = THRADDASH_BODY_THRESHOLD;
        SET_GAME_STATE (THRADDASH_BODY_COUNT, n);
    }
    return 1;
}
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif
