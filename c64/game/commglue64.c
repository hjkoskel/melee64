/*
 *  commglue64.c - the dialogue scripts' runtime (game/commshim/comm64.h,
 *  game/commrt64.h): UQM's commglue.c (phrases, responses), comm.c's
 *  HailAlien loop, and the parts of build.c and sis.c the scripts call
 *  (the escorts, the SIS's gauges).  The COMM program's and the
 *  walker's (tools/commwalk.c) alike.
 *
 *  C89; built with game/commshim on the include path.
 */

#include <stdarg.h>
#include "commrt64.h"
#include "sis64.h"

#define FLEET64_CREW
#undef FLEET64_DATA_H
#include "data/fleet64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

LOCDATA CommData;
#ifdef __CC65__
/* (COMM's low RAM, $0200-: main_comm.c zeroes it) */
#pragma bss-name (push, "LOWBSS")
#endif
UNICODE shared_phrase_buf[SHARED_PHRASE_BUF];
#ifdef __CC65__
#pragma bss-name (pop)
#endif
BOOLEAN comm_instant_victory;
ph_u8 comm_glob_flags;

/* GLOBAL (ElementWorth) (InitGameStructures: they never change) */
const ph_u8 comm_element_worth[NUM_ELEMENT_CATEGORIES] =
{
    1, 2, 3, 4, 5, 6, 8, 25
};

ph_u8 comm_n_resp;
COUNT comm_say_index;               /* (commrt64.h) */
#ifdef __CC65__
#pragma bss-name (push, "LOWBSS")
#endif
RESPONSE_REF comm_resp_ref[COMM_MAX_RESPONSES];
RESPONSE_FUNC comm_resp_func[COMM_MAX_RESPONSES];
UNICODE *comm_resp_str[COMM_MAX_RESPONSES];

/* DISABLE_PHRASE: UQM empties the phrase in its loaded table */
static ph_u8 phrase_off[COMM_MAX_PHRASES / 8];
#ifdef __CC65__
#pragma bss-name (pop)
#endif

ph_u8 comm_enabled (int p)
{
    if (p < 1 || p > COMM_MAX_PHRASES)
        return 0;
    --p;
    return (ph_u8) !(phrase_off[p >> 3] & (1 << (p & 7)));
}

void comm_disable (int p)
{
    if (p < 1 || p > COMM_MAX_PHRASES)
        return;
    --p;
    phrase_off[p >> 3] |= (ph_u8) (1 << (p & 7));
}

/* --- phrases --------------------------------------------------------- */

static void say_alliance (int index)
{
    ph_u8 i = GET_GAME_STATE (NEW_ALLIANCE_NAME);

    strcpy (shared_phrase_buf, comm_text ((COUNT) (index + i)));
    if (i == 3)
        strcat (shared_phrase_buf, CS_CommanderName);
}

void NPCPhrase_cb (int index, TFB_TrackCB cb)
{
    if (cb != NULL)
        cb ();
    switch (index)
    {
        case GLOBAL_PLAYER_NAME:
            comm_say (CS_CommanderName, 1);
            break;
        case GLOBAL_SHIP_NAME:
            comm_say (CS_ShipName, 1);
            break;
        case 0:
            break;
        default:
            if (index < 0)
            {   /* one of the alliance's names (no clip: it joins) */
                {
                    static char buf[ALLIANCE_NAME_BUFSIZE];

                    say_alliance (index - GLOBAL_ALLIANCE_NAME);
                    strcpy (buf, shared_phrase_buf);
                    comm_say (buf, 1);
                }
            }
            else
            {
                comm_say_index = (COUNT) index;
                comm_say (comm_text ((COUNT) index),
                        comm_joins ((COUNT) index));
            }
            break;
    }
}

void NPCPhrase_splice (int index)
{
    if (index > 0)
    {
        comm_say_index = (COUNT) index;
        comm_say (comm_text ((COUNT) index), comm_joins ((COUNT) index));
    }
}

/* (fmt: NULL, "%d", or "%0Nd": slyland.c's "%03d") */
void NPCNumber (int number, const char *fmt)
{
    static char buf[13];
    ph_u8 i = sizeof buf - 1, width = 1;
    unsigned long n = number < 0 ? 0ul - (unsigned long) number
            : (unsigned long) number;

    if (fmt != NULL && fmt[1] == '0')
        width = (ph_u8) (fmt[2] - '0');
    buf[i] = '\0';
    do
    {
        buf[--i] = (char) ('0' + (ph_u8) (n % 10));
        n /= 10;
        if (width)
            --width;
    } while (n || width);
    if (number < 0)
        buf[--i] = '-';
    comm_say (buf + i, 1);
}

void GetAllianceName (UNICODE *buf, RESPONSE_REF name_1)
{
    ph_u8 i = GET_GAME_STATE (NEW_ALLIANCE_NAME);

    strcpy (buf, comm_text ((COUNT) (name_1 + i)));
    if (i == 3)
    {
        strcat (buf, CS_CommanderName);
        strcat (buf, comm_text ((COUNT) (name_1 + i + 1)));
    }
}

void construct_response (UNICODE *buf, int R, ...)
{
    UNICODE *name;
    va_list vlist;

    va_start (vlist, R);
    do
    {
        strcpy (buf, comm_text ((COUNT) R));
        buf += strlen (buf);
        name = va_arg (vlist, UNICODE *);
        if (name)
        {
            strcpy (buf, name);
            buf += strlen (buf);
            R = va_arg (vlist, int);
            if ((RESPONSE_REF) R == (RESPONSE_REF) -1)
                name = 0;
        }
    } while (name);
    va_end (vlist);
    *buf = '\0';
}

void DoResponsePhrase (RESPONSE_REF R, RESPONSE_FUNC response_func,
        UNICODE *ConstructStr)
{
    ph_u8 n = comm_n_resp;

    if ((g_uqm.activity & CHECK_ABORT) || n >= COMM_MAX_RESPONSES)
        return;
    comm_resp_ref[n] = R;
    comm_resp_func[n] = response_func;
    comm_resp_str[n] = ConstructStr;
    comm_n_resp = (ph_u8) (n + 1);
}

void AlienTalkSegue (COUNT wait_track)
{
    (void) wait_track;
    comm_segue ();
}

StatMsgMode SetStatusMessageMode (StatMsgMode m)
{
    (void) m;
    return SMM_UNDEFINED;
}

void EnableTalkingAnim (BOOLEAN enable)
{
    (void) enable;
}

void XFormColorMap (COLORMAP map, TimeCount t)
{
    (void) t;
    comm_colormap (COLORMAP_INDEX (map));
}

/* --- the conversation (comm.c) --------------------------------------- */

static void start (LOCDATA *loc)
{
    memcpy (&CommData, loc, sizeof CommData);
    memset (phrase_off, 0, sizeof phrase_off);
    comm_n_resp = 0;
}

void comm_hail (LOCDATA *loc)
{
    ph_u8 i;
    RESPONSE_REF ref;
    RESPONSE_FUNC f;

    start (loc);
    CommData.init_encounter_func ();
    for (;;)
    {
        comm_segue ();              /* (DoCommunication: talking first) */
        if (comm_n_resp == 0 || (g_uqm.activity & CHECK_ABORT))
            break;
        i = comm_choose ();
        ref = comm_resp_ref[i];
        f = comm_resp_func[i];
        comm_n_resp = 0;
        f (ref);
    }
    if (!(g_uqm.activity & (CHECK_ABORT | CHECK_LOAD)))
        CommData.post_encounter_func ();
    CommData.uninit_encounter_func ();
}

void comm_no_hail (LOCDATA *loc)
{
    start (loc);
    if (!(g_uqm.activity & (CHECK_ABORT | CHECK_LOAD)))
        CommData.post_encounter_func ();
    CommData.uninit_encounter_func ();
}

/* --- the escorts (build.c) ------------------------------------------- */

COUNT comm_activate (ph_u8 which_ship, ph_i16 state)
{
    ph_u8 i, j, name;
    COUNT total;

    if (which_ship >= NUM_AVAILABLE_RACES)
        return 0;
    switch (state)
    {
        case ESCORT_WORTH:
            total = 0;
            for (i = 0; i < g_uqm.n_escorts; ++i)
                total += sis_ship_cost[ESC_RACE (i)] * 100u;
            return total;
        case ESCORTING_FLAGSHIP:
            for (i = 0; i < g_uqm.n_escorts; ++i)
                if (ESC_RACE (i) == which_ship)
                    return 1;
            return 0;
        case REMOVE_BUILT:
            for (i = j = 0; i < g_uqm.n_escorts; ++i)
                if (ESC_RACE (i) != which_ship)
                {
                    g_uqm.escort_race[j] = g_uqm.escort_race[i];
                    g_uqm.escort_crew[j] = g_uqm.escort_crew[i];
                    ++j;
                }
            g_uqm.n_escorts = j;
            return 1;
        default:
            if (state <= 0)
                return (COUNT) (ActivateStarShip) (which_ship, state);
            /* add state escorts (CloneShipFragment: the captain is named
             * first, even when there is no room) */
            for (i = 0; i < (ph_u8) state; ++i)
            {
                name = esc_name_captain (which_ship);
                if (g_uqm.n_escorts >= MAX_BUILT_SHIPS)
                    break;
                esc_set (g_uqm.n_escorts, which_ship,
                        fleet_crew[which_ship][0], name);
                ++g_uqm.n_escorts;
            }
            return i;
    }
}

void SetEscortCrewComplement (COUNT which_ship, COUNT crew_level,
        BYTE captain)
{
    ph_u8 i;

    for (i = 0; i < g_uqm.n_escorts; ++i)
        if (ESC_RACE (i) == which_ship
                && ESC_CREW (i) == fleet_crew[which_ship][0])
        {
            esc_set (i, (ph_u8) which_ship, (ph_u8) crew_level, captain);
            return;
        }
}

/* --- the SIS (sis.c) ------------------------------------------------- */

void comm_sis_get (SIS_STATE *s)
{
    s->CrewEnlisted = g_uqm.crew_enlisted;
    s->FuelOnBoard = g_uqm.fuel;
    s->ResUnits = g_uqm.res_units;
    s->NumLanders = g_uqm.landers;
    memcpy (s->DriveSlots, g_uqm.drive_slots, NUM_DRIVE_SLOTS);
    memcpy (s->JetSlots, g_uqm.jet_slots, NUM_JET_SLOTS);
    memcpy (s->ModuleSlots, g_uqm.module_slots, NUM_MODULE_SLOTS);
    memcpy (s->ElementAmounts, g_uqm.elements, sizeof s->ElementAmounts);
    s->TotalElementMass = g_uqm.element_mass;
    s->TotalBioMass = g_uqm.bio_mass;
}

void comm_sis_put (const SIS_STATE *s)
{
    g_uqm.crew_enlisted = s->CrewEnlisted;
    g_uqm.fuel = s->FuelOnBoard;
    g_uqm.res_units = s->ResUnits;
    g_uqm.landers = s->NumLanders;
    memcpy (g_uqm.drive_slots, s->DriveSlots, NUM_DRIVE_SLOTS);
    memcpy (g_uqm.jet_slots, s->JetSlots, NUM_JET_SLOTS);
    memcpy (g_uqm.module_slots, s->ModuleSlots, NUM_MODULE_SLOTS);
    memcpy (g_uqm.elements, s->ElementAmounts, sizeof s->ElementAmounts);
    g_uqm.element_mass = s->TotalElementMass;
    g_uqm.bio_mass = s->TotalBioMass;
}
