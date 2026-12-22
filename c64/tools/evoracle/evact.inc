/*
 *  evact.inc - the story actions: what UQM's dialogue scripts do when
 *  they set a mission off (the AddEvent and the state around it), from
 *  uqm/src/uqm/comm/<race>/.  Included in side_act () of evuqm.c and
 *  evport.c: both have UQM's names.  `act' is the action, `i' an int.
 */

switch (act)
{
    case ACT_TRACK_ALL:
        for (i = 0; i < EV_RACES; ++i)
            ActivateStarShip (i, SPHERE_TRACKING);
        break;
    case ACT_ZOQFOT_ALLY:                       /* zoqfot/zoqfotc.c */
        ActivateStarShip (ZOQFOTPIK_SHIP, SET_ALLIED);
        AddEvent (RELATIVE_EVENT, 3, 0, 0, ZOQFOT_DISTRESS_EVENT);
        SET_GAME_STATE (ZOQFOT_HOME_VISITS, 0);
        break;
    case ACT_SPATHI_ALLY:                       /* spahome/spahome.c */
        ActivateStarShip (SPATHI_SHIP, SET_ALLIED);
        AddEvent (RELATIVE_EVENT, 6, 0, 0, SPATHI_SHIELD_EVENT);
        SET_GAME_STATE (SPATHI_HOME_VISITS, 0);
        SET_GAME_STATE (SPATHI_VISITS, 0);
        break;
    case ACT_SHOFIXTI_RECRUIT:                  /* shofixt/shofixt.c */
        SET_GAME_STATE (SHOFIXTI_RECRUITED, 1);
        SET_GAME_STATE (MAIDENS_ON_SHIP, 0);
        SET_GAME_STATE (BATTLE_SEGUE, 0);
        AddEvent (RELATIVE_EVENT, 2, 0, 0, SHOFIXTI_RETURN_EVENT);
        break;
    case ACT_PKUNK_ALLY:                        /* pkunk/pkunkc.c */
        SET_GAME_STATE (PKUNK_MANNER, 3);
        SET_GAME_STATE (PKUNK_VISITS, 0);
        SET_GAME_STATE (PKUNK_HOME_VISITS, 0);
        SET_GAME_STATE (PKUNK_INFO, 0);
        AddEvent (RELATIVE_EVENT, 6, 0, 0, ADVANCE_PKUNK_MISSION);
        break;
    case ACT_PKUNK_GO_HOME:                     /* pkunk/pkunkc.c */
        i = GET_GAME_STATE (PKUNK_REASONS) | 1;
        AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_PKUNK_MISSION);
        SET_GAME_STATE (PKUNK_REASONS, i);
        break;
    case ACT_ILWRATH_DECEIVE:                   /* ilwrath/ilwrathc.c */
        SET_GAME_STATE (ILWRATH_DECEIVED, 1);
        AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_ILWRATH_MISSION);
        break;
    case ACT_THRADD_ATTACK:                     /* thradd/thraddc.c */
        SET_GAME_STATE (BATTLE_SEGUE, 0);
        AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_THRADD_MISSION);
        SET_GAME_STATE (THRADD_STACK_1, 5);
        break;
    case ACT_YEHAT_REBEL:                       /* yehat/yehatc.c */
        SET_GAME_STATE (YEHAT_CIVIL_WAR, 1);
        SET_GAME_STATE (YEHAT_VISITS, 0);
        SET_GAME_STATE (YEHAT_HOME_VISITS, 0);
        SET_GAME_STATE (YEHAT_REBEL_VISITS, 0);
        SET_GAME_STATE (YEHAT_REBEL_INFO, 0);
        SET_GAME_STATE (YEHAT_REBEL_TOLD_PKUNK, 0);
        SET_GAME_STATE (NO_YEHAT_INFO, 0);
        AddEvent (RELATIVE_EVENT, 0, 0, 0, YEHAT_REBEL_EVENT);
        break;
    case ACT_MYCON_AMBUSH:                      /* mycon/myconc.c */
        SET_GAME_STATE (BATTLE_SEGUE, 0);
        SET_GAME_STATE (MYCON_FELL_FOR_AMBUSH, 1);
        AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_MYCON_MISSION);
        break;
    case ACT_ARILOU_UMGAH:                      /* arilou/arilouc.c */
        SET_GAME_STATE (ARILOU_CHECKED_UMGAH, 1);
        AddEvent (RELATIVE_EVENT, 0, 10, 0, ARILOU_UMGAH_CHECK);
        break;
    case ACT_UTWIG_BOMB:                        /* utwig/utwigc.c */
        if (!GET_GAME_STATE (KOHR_AH_FRENZY))
            AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_UTWIG_SUPOX_MISSION);
        SET_GAME_STATE (UTWIG_HAVE_ULTRON, 1);
        SET_GAME_STATE (ULTRON_CONDITION, 5);
        SET_GAME_STATE (UTWIG_VISITS, 0);
        SET_GAME_STATE (SUPOX_VISITS, 0);
        SET_GAME_STATE (UTWIG_HOME_VISITS, 0);
        SET_GAME_STATE (SUPOX_HOME_VISITS, 0);
        SET_GAME_STATE (BOMB_VISITS, 0);
        SET_GAME_STATE (SUPOX_INFO, 0);
        SET_GAME_STATE (UTWIG_INFO, 0);
        SET_GAME_STATE (SUPOX_WAR_NEWS, 0);
        SET_GAME_STATE (UTWIG_WAR_NEWS, 0);
        SET_GAME_STATE (SUPOX_HOSTILE, 0);
        SET_GAME_STATE (UTWIG_HOSTILE, 0);
        ActivateStarShip (UTWIG_SHIP, SET_ALLIED);
        ActivateStarShip (SUPOX_SHIP, SET_ALLIED);
        break;
    case ACT_SLY_DESTRUCT:                      /* slyhome/slyhome.c */
        SET_GAME_STATE (SLYLANDRO_KNOW_BROKEN, 1);
        SET_GAME_STATE (DESTRUCT_CODE_ON_SHIP, 1);
        i = GET_GAME_STATE (SLYLANDRO_MULTIPLIER) + 1;
        SET_GAME_STATE (SLYLANDRO_MULTIPLIER, i);
        AddEvent (RELATIVE_EVENT, 0, 0, 0, SLYLANDRO_RAMP_DOWN);
        break;
}
