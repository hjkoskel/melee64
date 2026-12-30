/*
 *  clock64.c - the game clock and its event queue, UQM's clock.c.  The
 *  queue is an array kept sorted by date (UQM: a linked list from a
 *  table of NUM_EVENTS links); events of the same date keep the order
 *  they were added in.  See gstate64.h.
 *
 *  Strict C89.
 */

#include "gstate64.h"

/* ORB_GEV (ORBIT, the game's and the trip's): the clock and the events
 * are its file gevo (game/orbclk64.c, ORB_GEV_OVL), loaded when the
 * clock moves (main_orbit.c MoveGameClockDays); the program keeps
 * ValidateEvent (grp64.c's), the file has the rest */
#if defined (ORB_GEV) && !defined (ORB_GEV_OVL)
#define CK_VALIDATE_ONLY
#endif

static ph_u8
IsLeapYear (ph_u16 year)
{
    /*     every 4th year      but not 100s          yet still 400s */
    return (year & 3) == 0 && ((year % 100) != 0 || (year % 400) == 0);
}

/* month is 1-based: 1=Jan, 2=Feb, etc. */
static ph_u8
DaysInMonth (ph_u16 month, ph_u16 year)
{
    static const ph_u8 days_in_month[12] =
    {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
    };

    if (month == 2 && IsLeapYear (year))
        return 29;
    return days_in_month[month - 1];
}

#ifndef CK_VALIDATE_ONLY
static void
nextClockDay (void)
{
    ++g_uqm.day_index;
    if (g_uqm.day_index > DaysInMonth (g_uqm.month_index, g_uqm.year_index))
    {
        g_uqm.day_index = 1;
        ++g_uqm.month_index;
        if (g_uqm.month_index > 12)
        {
            g_uqm.month_index = 1;
            ++g_uqm.year_index;
        }
    }
    /* UQM updates the date on the screen: the programs do */
}

static void
processClockDayEvents (void)
{
    ev64 *e = g_uqm.events;
    ph_u8 func, i;

    while (g_uqm.n_events
            && g_uqm.day_index == e->day_index
            && g_uqm.month_index == e->month_index
            && g_uqm.year_index == e->year_index)
    {
        func = e->func_index;
        --g_uqm.n_events;
        for (i = 0; i < g_uqm.n_events; ++i)
            e[i] = e[i + 1];
        g_uqm.ev_held = 1;
        EventHandler (func);
        g_uqm.ev_held = 0;
    }
}

/* (C64FULLUQMPORT.md section 5.6: what a program never calls is left out
 * of it) */
#if defined (__CC65__) && defined (PRG_ORBIT)
#define CK_NO_RATE                      /* SetGameClockRate, GameClockTick */
#ifndef OR_RCHK
#define CK_NO_INIT
#endif
#endif
#if defined (__CC65__) && defined (PRG_HYPER)
#define CK_NO_MOVE                      /* MoveGameClockDays */
#endif

#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) && !defined (CK_NO_INIT)
void
InitGameClock (void)
{
    g_uqm.n_events = 0;
    g_uqm.ev_held = 0;
    g_uqm.month_index = 2;
    g_uqm.day_index = 17;
    g_uqm.year_index = START_YEAR;      /* Feb 17, START_YEAR */
    g_uqm.tick_count = 0;
    g_uqm.day_in_ticks = 0;
}
#endif

#ifndef CK_NO_RATE
void
SetGameClockRate (ph_u16 seconds_per_day)
{
    ph_i16 new_day_in_ticks, new_tick_count;

    new_day_in_ticks = (ph_i16) (seconds_per_day * CLOCK_BASE_FRAMERATE);
    if (g_uqm.day_in_ticks == 0)
        new_tick_count = new_day_in_ticks;
    else if (g_uqm.tick_count <= 0)
        new_tick_count = 0;
    else if ((new_tick_count = (ph_i16) ((ph_u32) g_uqm.tick_count
            * (ph_u32) new_day_in_ticks / (ph_u32) g_uqm.day_in_ticks)) == 0)
        new_tick_count = 1;
    g_uqm.day_in_ticks = new_day_in_ticks;
    g_uqm.tick_count = new_tick_count;
}
#endif

#endif /* CK_VALIDATE_ONLY */

#ifndef ORB_GEV_OVL
ph_u8
ValidateEvent (ph_u8 type, ph_u16 *pmonth_index, ph_u16 *pday_index,
        ph_u16 *pyear_index)
{
    ph_u16 month_index, day_index, year_index;

    month_index = *pmonth_index;
    day_index = *pday_index;
    year_index = *pyear_index;
    if (type == RELATIVE_EVENT)
    {
        month_index += g_uqm.month_index - 1;
        year_index += g_uqm.year_index + (month_index / 12);
        month_index = (month_index % 12) + 1;

        day_index += g_uqm.day_index;
        while (day_index > DaysInMonth (month_index, year_index))
        {
            day_index -= DaysInMonth (month_index, year_index);
            if (++month_index > 12)
            {
                month_index = 1;
                ++year_index;
            }
        }

        *pmonth_index = month_index;
        *pday_index = day_index;
        *pyear_index = year_index;
    }

    /* !(date < today) */
    return !(year_index < g_uqm.year_index
            || (year_index == g_uqm.year_index
            && (month_index < g_uqm.month_index
            || (month_index == g_uqm.month_index
            && day_index < g_uqm.day_index))));
}
#endif

#ifndef CK_VALIDATE_ONLY
ph_u8
AddEvent (ph_u8 type, ph_u16 month_index, ph_u16 day_index,
        ph_u16 year_index, ph_u8 func_index)
{
    ev64 *e;
    ph_u8 i, n;

    if (type == RELATIVE_EVENT
            && month_index == 0 && day_index == 0 && year_index == 0)
    {
        EventHandler (func_index);
        return 1;
    }
    if (!ValidateEvent (type, &month_index, &day_index, &year_index)
            || g_uqm.n_events + g_uqm.ev_held >= NUM_EVENTS)
        return 0;

    /* before the first event that comes later */
    n = g_uqm.n_events;
    e = g_uqm.events;
    for (i = 0; i < n; ++i, ++e)
    {
        if (year_index < e->year_index
                || (year_index == e->year_index
                && (month_index < e->month_index
                || (month_index == e->month_index
                && day_index < e->day_index))))
            break;
    }
    for (e = &g_uqm.events[n]; n > i; --n, --e)
        e[0] = e[-1];
    e->day_index = (ph_u8) day_index;
    e->month_index = (ph_u8) month_index;
    e->year_index = year_index;
    e->func_index = func_index;
    ++g_uqm.n_events;
    return 1;
}

#ifndef CK_NO_RATE
void
GameClockTick (void)
{
    --g_uqm.tick_count;
    if (g_uqm.tick_count <= 0)
    {   /* next day -- move the calendar */
        g_uqm.tick_count = g_uqm.day_in_ticks;
        /* nothing until the clock is inited */
        if (g_uqm.day_in_ticks > 0)
        {
            nextClockDay ();
            processClockDayEvents ();
        }
    }
}
#endif

#if (!defined (PRG_SOLARSYS) || defined (SS_RCHK)) && !defined (CK_NO_MOVE)
void
MoveGameClockDays (ph_u16 days)
{
    for ( ; days > 0; --days)
    {
        nextClockDay ();
        processClockDayEvents ();
    }
    g_uqm.tick_count = g_uqm.day_in_ticks;
}
#endif
#endif /* CK_VALIDATE_ONLY */
