/*
 *  evrun.c - the scenario interpreter of the event oracle (evside.h).
 *
 *  Strict C89.
 */

#include "evside.h"

static unsigned char rec[EV_REC_SIZE];

void
ev_run (const unsigned char *scen, void (*day) (const unsigned char *rec))
{
    unsigned int n;

    for (;;)
    {
        switch (*scen++)
        {
            case OP_NEW:
                side_new_game ();
                break;
            case OP_DAYS:
                n = scen[0] | (unsigned int) scen[1] << 8;
                scen += 2;
                for ( ; n; --n)
                {
                    side_day ();
                    side_record (rec);
                    day (rec);
                }
                break;
            case OP_ACT:
                side_act (*scen++);
                break;
            case OP_ACTIVITY:
                side_activity (*scen++);
                break;
            case OP_STAR:
                side_star (*scen++);
                break;
            default:
                return;
        }
    }
}
