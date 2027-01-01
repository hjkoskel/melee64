/*
 *  gameev64.c - the game events, UQM's gameev.c: the dispatcher, the
 *  Arilou portal, the races' daily growth and moves, the Slylandro's
 *  numbers; the rarer ones (the missions the story sets off, the
 *  Kohr-Ah genocide, ...) are gameevr64.c's.  See gstate64.h.
 *
 *  UQM computes in 32-bit int; cc65's int is 16 bits, so the products
 *  that need more are written with unsigned or long operands
 *  (loss_fract).  tools/evoracle checks the results on the host and on
 *  the C64 against UQM's own.
 *
 *  Strict C89.
 */

#include "gstate64.h"
#include "data/stars64.h"

#define F(i) (&g_uqm.fleet[i])


#ifndef SS_NO_EVENTS
static void arilou_entrance_event (void);
static void arilou_exit_event (void);
static void check_race_growth (void);

#ifdef GEV_LOAD
/* the rare events (gameevr64.c) are a file here, loaded into gev_slot
 * when one falls due (the program's gev_load); gev_in: 0 not there, else
 * there (the program redraws its screen, which the load took) */
extern ph_u8 gev_slot[];
ph_u8 gev_in;

static void
rare (ph_u8 selector)
{
    if (!gev_in)
        gev_load ();
    ((void (*) (ph_u8)) gev_slot) (selector);
}
#elif defined (__CC65__) && defined (OR_RCHK)
/* (ORBIT's check, orbit_t: it moves no clock, so no rare event falls
 * due; gameevr64.c is left out for orbtopo's RAM, make vice-orbit
 * compares with the host's) */
#define rare(s) ((void) (s))
#else
#define rare gev_rare
#endif
#endif

/* (SOLARSYS: a new game's; ORBIT: its check's) */
#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) \
        && !(defined (__CC65__) && defined (PRG_ORBIT) && !defined (OR_RCHK))
void
AddInitialGameEvents (void)
{
    AddEvent (RELATIVE_EVENT, 0, 1, 0, HYPERSPACE_ENCOUNTER_EVENT);
    AddEvent (ABSOLUTE_EVENT, 3, 17, START_YEAR, ARILOU_ENTRANCE_EVENT);
    AddEvent (RELATIVE_EVENT, 0, 0, YEARS_TO_KOHRAH_VICTORY,
            KOHR_AH_VICTORIOUS_EVENT);
    AddEvent (RELATIVE_EVENT, 0, 0, 0, SLYLANDRO_RAMP_UP);
}
#endif

#ifdef SS_NO_EVENTS
/* the flight's check (solarsys_t, test_solarsys): the events come and
 * do nothing (vice-ev checks them on the C64; the check's program has
 * no room for them) */
void
EventHandler (ph_u8 selector)
{
    (void) selector;
}
#else

void
EventHandler (ph_u8 selector)
{
    switch (selector)
    {
        case ARILOU_ENTRANCE_EVENT:
            arilou_entrance_event ();
            break;
        case ARILOU_EXIT_EVENT:
            arilou_exit_event ();
            break;
        case HYPERSPACE_ENCOUNTER_EVENT:
            check_race_growth ();
            if ((ph_u8) g_uqm.activity == IN_HYPERSPACE
                    && GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1)
                ++g_uqm.hyper_checks;   /* check_hyperspace_encounter */
            AddEvent (RELATIVE_EVENT, 0, 1, 0, HYPERSPACE_ENCOUNTER_EVENT);
            break;
        case SLYLANDRO_RAMP_UP:
            if (!GET_GAME_STATE (DESTRUCT_CODE_ON_SHIP))
            {
                ph_u8 ramp_factor = GET_GAME_STATE (SLYLANDRO_MULTIPLIER);

                if (++ramp_factor <= 4)
                {
                    SET_GAME_STATE (SLYLANDRO_MULTIPLIER, ramp_factor);
                    AddEvent (RELATIVE_EVENT, 0, 182, 0, SLYLANDRO_RAMP_UP);
                }
            }
            break;
        case SLYLANDRO_RAMP_DOWN:
        {
            ph_u8 ramp_factor = GET_GAME_STATE (SLYLANDRO_MULTIPLIER);

            if (--ramp_factor)
                AddEvent (RELATIVE_EVENT, 0, 23, 0, SLYLANDRO_RAMP_DOWN);
            SET_GAME_STATE (SLYLANDRO_MULTIPLIER, ramp_factor);
            break;
        }
        default:                    /* the rarer ones (gameevr64.c) */
            rare (selector);
            break;
    }
}

void
SetRaceDest (ph_u8 which_race, ph_i16 x, ph_i16 y, ph_u8 days_left,
        ph_u8 func_index)
{
    fleet64 *f = F (which_race);

    f->dest_x = x;
    f->dest_y = y;
    f->days_left = days_left;
    f->func_index = func_index;
}


static void
arilou_entrance_event (void)
{
    SET_GAME_STATE (ARILOU_SPACE, OPENING);
    AddEvent (RELATIVE_EVENT, 0, 3, 0, ARILOU_EXIT_EVENT);
}

static void
arilou_exit_event (void)
{
    ph_u16 month_index, year_index;

    year_index = g_uqm.year_index;
    if ((month_index = g_uqm.month_index % 12) == 0)
        ++year_index;
    ++month_index;

    SET_GAME_STATE (ARILOU_SPACE, CLOSING);
    AddEvent (ABSOLUTE_EVENT, month_index, 17, year_index,
            ARILOU_ENTRANCE_EVENT);
}

static void
check_race_growth (void)
{
    ph_u8 i;
    fleet64 *f;

    for (i = 0, f = g_uqm.fleet; i < NUM_AVAILABLE_RACES; ++i, ++f)
    {
        ph_i16 delta_strength;

        if (!f->actual_strength || f->actual_strength == INFINITE_RADIUS)
            continue;

        delta_strength = (ph_s8) f->growth;
        if (f->growth_err_term <= f->growth_fract)
        {
            if (delta_strength <= 0)
                --delta_strength;
            else
                ++delta_strength;
        }
        f->growth_err_term -= f->growth_fract;

        delta_strength += (ph_i16) f->actual_strength;
        if (delta_strength <= 0)
        {
            delta_strength = 0;
            f->allied_state = DEAD_GUY;
        }
        else if (delta_strength > MAX_FLEET_STRENGTH)
            delta_strength = MAX_FLEET_STRENGTH;

        f->actual_strength = (ph_u16) delta_strength;
        if (f->actual_strength && f->days_left)
        {
            f->loc_x += (f->dest_x - f->loc_x) / (ph_i16) f->days_left;
            f->loc_y += (f->dest_y - f->loc_y) / (ph_i16) f->days_left;

            if (--f->days_left == 0 && f->func_index != 0xFF)
                EventHandler (f->func_index);
        }
    }
}

#endif
