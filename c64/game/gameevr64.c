/*
 *  gameevr64.c - the rare game events of UQM's gameev.c: the Kohr-Ah's
 *  victory and genocide, the races' missions (Pkunk, Thraddash, Ilwrath,
 *  Utwig and Supox, Mycon), the Zoq-Fot-Pik's distress, the Shofixti's
 *  return, the Spathi's shield, the Yehat's rebellion.  EventHandler
 *  (gameev64.c) hands them the selectors it does not handle itself.
 *
 *  HYPER and SOLARSYS (GEV_LOAD) do not link this file: it is an
 *  overlay there (tools/mkgev.sh: gevh, gevs), loaded into the program's
 *  slot when one of these events falls due (gameev64.c rare), which
 *  leaves them room.  Everywhere else it is linked as it is.
 *
 *  Strict C89.
 */

#include "gstate64.h"
#include "data/stars64.h"

#ifndef SS_NO_EVENTS

#define SOL_X 1752
#define SOL_Y 1450

#define F(i) (&g_uqm.fleet[i])

static void black_urquan_genocide (void);
static void pkunk_mission (void);
static void thradd_mission (void);
static void ilwrath_mission (void);
static void utwig_supox_mission (void);
static void mycon_mission (void);

/* at the star (CurStarDescPtr->Index) in interplanetary */
static ph_u8
at_star (ph_u8 index)
{
    return (ph_u8) g_uqm.activity == IN_INTERPLANETARY
            && g_uqm.star_index == index;
}

void
gev_rare (ph_u8 selector)
{
    fleet64 *f;

    switch (selector)
    {
        case KOHR_AH_VICTORIOUS_EVENT:
            if (GET_GAME_STATE (UTWIG_SUPOX_MISSION))
            {
                AddEvent (RELATIVE_EVENT, 0, 0, 1, KOHR_AH_GENOCIDE_EVENT);
                break;
            }
            /* FALLTHROUGH */
        case KOHR_AH_GENOCIDE_EVENT:
            if (!GET_GAME_STATE (KOHR_AH_FRENZY) && at_star (SAMATRA_DEFINED))
                AddEvent (RELATIVE_EVENT, 0, 7, 0, KOHR_AH_GENOCIDE_EVENT);
            else
                black_urquan_genocide ();
            break;
        case ADVANCE_PKUNK_MISSION:
            pkunk_mission ();
            break;
        case ADVANCE_THRADD_MISSION:
            thradd_mission ();
            break;
        case ZOQFOT_DISTRESS_EVENT:
            if (at_star (ZOQFOT_DEFINED))
                AddEvent (RELATIVE_EVENT, 0, 7, 0, ZOQFOT_DISTRESS_EVENT);
            else
            {
                SET_GAME_STATE (ZOQFOT_DISTRESS, 1);
                AddEvent (RELATIVE_EVENT, 6, 0, 0, ZOQFOT_DEATH_EVENT);
            }
            break;
        case ZOQFOT_DEATH_EVENT:
            if (at_star (ZOQFOT_DEFINED))
                AddEvent (RELATIVE_EVENT, 0, 7, 0, ZOQFOT_DEATH_EVENT);
            else if (GET_GAME_STATE (ZOQFOT_DISTRESS))
            {
                f = F (ZOQFOTPIK_SHIP);
                f->actual_strength = 0;
                f->allied_state = DEAD_GUY;
                SET_GAME_STATE (ZOQFOT_DISTRESS, 2);
            }
            break;
        case SHOFIXTI_RETURN_EVENT:
            ActivateStarShip (SHOFIXTI_SHIP, SET_ALLIED);
            g_uqm.crew_cost -= 2;
            /* crew is not an issue anymore */
            SET_GAME_STATE (CREW_PURCHASED0, 0);
            SET_GAME_STATE (CREW_PURCHASED1, 0);
            break;
        case ADVANCE_UTWIG_SUPOX_MISSION:
            utwig_supox_mission ();
            break;
        case SPATHI_SHIELD_EVENT:
            if (at_star (SPATHI_DEFINED))
                AddEvent (RELATIVE_EVENT, 0, 7, 0, SPATHI_SHIELD_EVENT);
            else
            {
                f = F (SPATHI_SHIP);
                if (f->actual_strength)
                {
                    ActivateStarShip (SPATHI_SHIP, SET_NOT_ALLIED);
                    SET_GAME_STATE (SPATHI_SHIELDED_SELVES, 1);
                    f->actual_strength = 0;
                }
            }
            break;
        case ADVANCE_ILWRATH_MISSION:
            ilwrath_mission ();
            break;
        case ADVANCE_MYCON_MISSION:
            mycon_mission ();
            break;
        case ARILOU_UMGAH_CHECK:
            SET_GAME_STATE (ARILOU_CHECKED_UMGAH, 2);
            break;
        case YEHAT_REBEL_EVENT:
        {
            fleet64 *rebel = F (YEHAT_REBEL_SHIP);
            fleet64 *royal = F (YEHAT_SHIP);

            royal->actual_strength =
                    (ph_u16) ((ph_u32) royal->actual_strength * 2 / 3);
            rebel->actual_strength = royal->actual_strength;
            rebel->loc_x = 5150;
            rebel->loc_y = 0;
            ActivateStarShip (YEHAT_REBEL_SHIP, SPHERE_TRACKING);
            break;
        }
    }
}

/* a fleet loses `loss' over `days' days: UQM's
 *   growth = (BYTE)(-loss / days);
 *   growth_fract = (BYTE)(((loss % days) << 8) / days);
 * the shift overflows a 16-bit int for days > 128: unsigned here */
static void
loss_fract (fleet64 *f, ph_i16 loss, ph_u8 days)
{
    f->growth = (ph_u8) (-loss / (ph_i16) days);
    f->growth_fract = (ph_u8) (((ph_u16) (loss % (ph_i16) days) << 8)
            / days);
}

static void
black_urquan_genocide (void)
{
    ph_u8 i;
    ph_i32 best_dist;
    ph_i16 best_dx, best_dy;
    fleet64 *bu = F (BLACK_URQUAN_SHIP);
    fleet64 *f;

    best_dist = -1;
    best_dx = SOL_X - bu->loc_x;
    best_dy = SOL_Y - bu->loc_y;
    for (i = 0, f = g_uqm.fleet; i < NUM_AVAILABLE_RACES; ++i, ++f)
    {
        ph_i16 dx, dy;

        if (i == BLACK_URQUAN_SHIP || i == URQUAN_SHIP
                || f->actual_strength == INFINITE_RADIUS)
            continue;

        dx = f->loc_x - bu->loc_x;
        dy = f->loc_y - bu->loc_y;
        if (dx == 0 && dy == 0)
        {
            /* arrived at the victim's home world: cleanse it */
            f->allied_state = DEAD_GUY;
            f->actual_strength = 0;
        }
        else if (f->actual_strength)
        {
            ph_i32 dist;

            dist = (ph_i32) dx * dx + (ph_i32) dy * dy;
            if (best_dist < 0 || dist < best_dist || i == DRUUGE_SHIP)
            {
                best_dist = dist;
                best_dx = dx;
                best_dy = dy;

                if (i == DRUUGE_SHIP)
                    break;      /* UQM: hNextShip = 0 */
            }
        }
    }

    if (best_dist < 0 && best_dx == 0 && best_dy == 0)
    {
        /* all spheres of influence are gone - game over */
        g_uqm.activity &= ~IN_BATTLE;
        g_uqm.crew_enlisted = 0xFFFF;
        SET_GAME_STATE (KOHR_AH_KILLED_ALL, 1);
    }
    else
    {
        /* moving towards the next race to cleanse */
        ph_u16 speed;

        if (best_dist < 0)
            best_dist = (ph_i32) best_dx * best_dx
                    + (ph_i32) best_dy * best_dy;

        speed = square_root ((ph_u32) best_dist) / 158;
        if (speed == 0)
            speed = 1;
        else if (speed > 255)
            speed = 255;

        SET_GAME_STATE (KOHR_AH_FRENZY, 1);
        SET_GAME_STATE (KOHR_AH_VISITS, 0);
        SET_GAME_STATE (KOHR_AH_REASONS, 0);
        SET_GAME_STATE (KOHR_AH_PLEAD, 0);
        SET_GAME_STATE (KOHR_AH_INFO, 0);
        SET_GAME_STATE (URQUAN_VISITS, 0);
        SetRaceDest (BLACK_URQUAN_SHIP, bu->loc_x + best_dx,
                bu->loc_y + best_dy, (ph_u8) speed, KOHR_AH_GENOCIDE_EVENT);
    }
}

static void
pkunk_mission (void)
{
    fleet64 *f = F (PKUNK_SHIP);
    ph_u8 MissionState;

    if (!f->actual_strength)
        return;

    MissionState = GET_GAME_STATE (PKUNK_MISSION);
    if (f->days_left == 0 && MissionState)
    {
        if ((MissionState & 1)
                /* made it to Yehat space */
                || (f->loc_x == 4970 && f->loc_y == 400))
            f->actual_strength = 0;
        else if (f->loc_x == 502 && f->loc_y == 401
                && GET_GAME_STATE (PKUNK_ON_THE_MOVE))
        {
            SET_GAME_STATE (PKUNK_ON_THE_MOVE, 0);
            AddEvent (RELATIVE_EVENT, 3, 0, 0, ADVANCE_PKUNK_MISSION);
            return;
        }
    }

    if (f->actual_strength == 0)
    {
        SET_GAME_STATE (YEHAT_ABSORBED_PKUNK, 1);
        f->allied_state = DEAD_GUY;
        ActivateStarShip (YEHAT_SHIP, SPHERE_TRACKING);
    }
    else
    {
        ph_i16 x, y;

        if (!(MissionState & 1))
        {
            x = 4970;
            y = 400;
        }
        else
        {
            x = 502;
            y = 401;
        }
        SET_GAME_STATE (PKUNK_ON_THE_MOVE, 1);
        SET_GAME_STATE (PKUNK_SWITCH, 0);
        SetRaceDest (PKUNK_SHIP, x, y, (ph_u8) ((365 >> 1) - f->days_left),
                ADVANCE_PKUNK_MISSION);
    }
    SET_GAME_STATE (PKUNK_MISSION, MissionState + 1);
}

static void
thradd_mission (void)
{
    ph_u8 MissionState;
    fleet64 *f = F (THRADDASH_SHIP);

    MissionState = GET_GAME_STATE (THRADD_MISSION);
    if (f->actual_strength && MissionState < 3)
    {
        ph_i16 x, y;

        if (MissionState < 2)
        {   /* attacking */
            x = 4879;
            y = 7201;
        }
        else
        {   /* returning */
            x = 2535;
            y = 8358;
        }

        if (MissionState == 1)
        {   /* arrived at Kohr-Ah, engaging */
            loss_fract (f, (ph_i16) (f->actual_strength >> 1), 14);
            f->growth_err_term = 255 >> 1;
        }
        else if (MissionState != 0)
        {   /* stop losses */
            f->growth = 0;
            f->growth_fract = 0;
        }
        SetRaceDest (THRADDASH_SHIP, x, y, 14, ADVANCE_THRADD_MISSION);
    }
    ++MissionState;
    SET_GAME_STATE (THRADD_MISSION, MissionState);

    if (MissionState == 4 && GET_GAME_STATE (ILWRATH_FIGHT_THRADDASH))
    {   /* returned home - notify the Ilwrath */
        AddEvent (RELATIVE_EVENT, 0, 0, 0, ADVANCE_ILWRATH_MISSION);
    }
}

#define MADD_LENGTH 128

static void
ilwrath_mission (void)
{
    ph_u8 ThraddState;
    fleet64 *il = F (ILWRATH_SHIP);
    fleet64 *th = F (THRADDASH_SHIP);

    if (il->loc_x == ((2500 + 2535) >> 1) && il->loc_y == ((8070 + 8358) >> 1))
    {
        il->actual_strength = 0;
        th->actual_strength = 0;
        il->allied_state = DEAD_GUY;
        th->allied_state = DEAD_GUY;
    }
    else if (il->actual_strength)
    {
        if (!GET_GAME_STATE (ILWRATH_FIGHT_THRADDASH)
                && (il->dest_x != 2500 || il->dest_y != 8070))
        {
            SetRaceDest (ILWRATH_SHIP, 2500, 8070, 90,
                    ADVANCE_ILWRATH_MISSION);
        }
        else
        {
            if (il->days_left == 0)
            {   /* arrived for battle */
                SET_GAME_STATE (ILWRATH_FIGHT_THRADDASH, 1);
                SET_GAME_STATE (HELIX_UNPROTECTED, 1);
                loss_fract (il, (ph_i16) il->actual_strength, MADD_LENGTH);
                SetRaceDest (ILWRATH_SHIP, (2500 + 2535) >> 1,
                        (8070 + 8358) >> 1, MADD_LENGTH - 1,
                        ADVANCE_ILWRATH_MISSION);

                loss_fract (th, (ph_i16) th->actual_strength, MADD_LENGTH);
                SET_GAME_STATE (THRADD_VISITS, 0);
                if (th->allied_state == GOOD_GUY)
                    ActivateStarShip (THRADDASH_SHIP, SET_NOT_ALLIED);
            }

            ThraddState = GET_GAME_STATE (THRADD_MISSION);
            if (ThraddState == 0 || ThraddState > 3)
            {   /* never went to Kohr-Ah or returned */
                SetRaceDest (THRADDASH_SHIP, (2500 + 2535) >> 1,
                        (8070 + 8358) >> 1, (ph_u8) (il->days_left + 1),
                        0xFF);
            }
            else if (ThraddState < 3)
            {   /* recall on the double */
                SetRaceDest (THRADDASH_SHIP, 2535, 8358, 10,
                        ADVANCE_THRADD_MISSION);
                SET_GAME_STATE (THRADD_MISSION, 3);
            }
        }
    }
}

static void
utwig_supox_mission (void)
{
    ph_u8 MissionState;
    fleet64 *ut = F (UTWIG_SHIP);
    fleet64 *su = F (SUPOX_SHIP);

    MissionState = GET_GAME_STATE (UTWIG_SUPOX_MISSION);
    if (ut->actual_strength && MissionState < 5)
    {
        if (MissionState == 1)
        {
            ph_i16 strength_loss;

            AddEvent (RELATIVE_EVENT, 0, (160 >> 1), 0,
                    ADVANCE_UTWIG_SUPOX_MISSION);

            loss_fract (ut, (ph_i16) (ut->actual_strength >> 1), 160);
            ut->growth_err_term = 255 >> 1;

            strength_loss = (ph_i16) (su->actual_strength >> 1);
            if (strength_loss)
            {
                loss_fract (su, strength_loss, 160);
                su->growth_err_term = 255 >> 1;
            }

            SET_GAME_STATE (UTWIG_WAR_NEWS, 0);
            SET_GAME_STATE (SUPOX_WAR_NEWS, 0);
        }
        else if (MissionState == 2)
        {
            AddEvent (RELATIVE_EVENT, 0, (160 >> 1), 0,
                    ADVANCE_UTWIG_SUPOX_MISSION);
            ++MissionState;
        }
        else
        {
            ph_i16 ux, uy, sx, sy;

            if (MissionState == 0)
            {
                ux = 7208;
                uy = 7000;
                sx = 6479;
                sy = 7541;
            }
            else
            {
                ux = 8534;
                uy = 8797;
                sx = 7468;
                sy = 9246;
                ut->growth = 0;
                ut->growth_fract = 0;
                su->growth = 0;
                su->growth_fract = 0;

                SET_GAME_STATE (UTWIG_WAR_NEWS, 0);
                SET_GAME_STATE (SUPOX_WAR_NEWS, 0);
            }
            SET_GAME_STATE (UTWIG_VISITS, 0);
            SET_GAME_STATE (UTWIG_INFO, 0);
            SET_GAME_STATE (SUPOX_VISITS, 0);
            SET_GAME_STATE (SUPOX_INFO, 0);
            SetRaceDest (UTWIG_SHIP, ux, uy, 21, ADVANCE_UTWIG_SUPOX_MISSION);
            SetRaceDest (SUPOX_SHIP, sx, sy, 21, 0xFF);
        }
    }
    SET_GAME_STATE (UTWIG_SUPOX_MISSION, MissionState + 1);
}

static void
mycon_mission (void)
{
    fleet64 *f = F (MYCON_SHIP);

    if (!f->actual_strength)
        return;

    if (f->growth)
    {   /* head back */
        SET_GAME_STATE (MYCON_KNOW_AMBUSH, 1);
        SetRaceDest (MYCON_SHIP, 6392, 2200, 30, 0xFF);
        f->growth = 0;
        f->growth_fract = 0;
    }
    else if (f->loc_x != 6858 || f->loc_y != 577)
        SetRaceDest (MYCON_SHIP, 6858, 577, 30, ADVANCE_MYCON_MISSION);
                /* to Organon */
    else
    {   /* endure losses at Organon */
        AddEvent (RELATIVE_EVENT, 0, 14, 0, ADVANCE_MYCON_MISSION);
        loss_fract (f, (ph_i16) (f->actual_strength >> 1), 14);
        f->growth_err_term = 255 >> 1;
    }
}
#endif
