/*
 *  evport.c - the port side of the event oracle (evside.h):
 *  game/gstate64.c, game/clock64.c and game/gameev64.c.  Host and C64
 *  (evc64.c).
 *
 *  Strict C89.
 */

#include "game/gstate64.h"

#include <string.h>

#include "evside.h"

/* evside.h's sizes are the port's */
typedef char ev_chk_races[1 / !(EV_RACES - NUM_AVAILABLE_RACES)];
typedef char ev_chk_events[1 / !(EV_EVENTS - NUM_EVENTS)];
typedef char ev_chk_state[1 / !(EV_STATE_BYTES - GAME_STATE_BYTES)];

void
side_new_game (void)
{
    uqm_new_game ();
}

void
side_day (void)
{
#ifdef EV_TIMING
    ev_time_begin ();
#endif
    MoveGameClockDays (1);
#ifdef EV_TIMING
    ev_time_end ();
#endif
}

void
side_act (unsigned char act)
{
    ph_u8 i;

#include "evact.inc"
}

void
side_activity (unsigned char activity)
{
    g_uqm.activity = (g_uqm.activity & 0xFF00u) | activity;
}

void
side_star (unsigned char index)
{
    g_uqm.star_index = index;
}

static unsigned char *
put16 (unsigned char *p, ph_u16 v)
{
    p[0] = (unsigned char) v;
    p[1] = (unsigned char) (v >> 8);
    return p + 2;
}

void
side_record (unsigned char *rec)
{
    unsigned char *p = rec;
    const ev64 *e;
    const fleet64 *f;
    ph_u8 k;

    memset (rec, 0, EV_REC_SIZE);
    *p++ = g_uqm.day_index;
    *p++ = g_uqm.month_index;
    p = put16 (p, g_uqm.year_index);
    p = put16 (p, (ph_u16) g_uqm.tick_count);
    p = put16 (p, (ph_u16) g_uqm.day_in_ticks);

    *p++ = g_uqm.n_events;
    for (k = 0, e = g_uqm.events; k < g_uqm.n_events; ++k, ++e)
    {
        *p++ = e->day_index;
        *p++ = e->month_index;
        p = put16 (p, e->year_index);
        *p++ = e->func_index;
    }

    p = rec + EV_REC_FLEETS;
    for (k = 0, f = g_uqm.fleet; k < NUM_AVAILABLE_RACES; ++k, ++f)
    {
        p = put16 (p, f->actual_strength);
        p = put16 (p, f->known_strength);
        p = put16 (p, (ph_u16) f->loc_x);
        p = put16 (p, (ph_u16) f->loc_y);
        p = put16 (p, (ph_u16) f->known_x);
        p = put16 (p, (ph_u16) f->known_y);
        p = put16 (p, (ph_u16) f->dest_x);
        p = put16 (p, (ph_u16) f->dest_y);
        *p++ = f->allied_state;
        *p++ = f->days_left;
        *p++ = f->growth;
        *p++ = f->growth_fract;
        *p++ = f->growth_err_term;
        *p++ = f->func_index;
    }

    memcpy (rec + EV_REC_STATE, g_uqm.state, EV_STATE_BYTES);

    p = rec + EV_REC_MISC;
    p = put16 (p, g_uqm.activity);
    *p++ = g_uqm.star_index;
    *p++ = g_uqm.crew_cost;
    p = put16 (p, g_uqm.crew_enlisted);
    *p = g_uqm.hyper_checks;
}
