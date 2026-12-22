/*
 *  smtest64.c - the starmap's render check: the same renders on the host
 *  (test_starmap.c) and on the C64 (main_starmap.c, SM_RCHK), each
 *  hashed (bm_hash) by the caller.  A new game with every sphere known,
 *  each zoom level on Sol, the cursor moved, then 2159 after the
 *  Kohr-Ah won.
 *
 *  Strict C89.
 */

#include "starmap64.h"
#include "smtest64.h"

void
sm_selftest (void (*rendered) (ph_u8 n, const char *name))
{
    static const char *const zname[SM_MAX_ZOOM + 1] =
    {
        "new_zoom0", "new_zoom1", "new_zoom2", "new_zoom3", "new_zoom4"
    };
    ph_u8 i, z, n = 0;

    uqm_new_game ();
    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        ActivateStarShip (i, SPHERE_TRACKING);
    sm_enter ();
    sm_draw ();
    for (z = 0; z <= SM_MAX_ZOOM; ++z)
    {
        rendered (n++, zname[z]);
        if (z < SM_MAX_ZOOM)
            sm_zoom_by (1);
    }

    /* the cursor: 40 pixels right and 30 down at zoom 4 */
    for (i = 0; i < 40; ++i)
        sm_move_cursor (1, 0);
    for (i = 0; i < 30; ++i)
        sm_move_cursor (0, 1);
    sm_draw ();
    rendered (n++, "moved");
    while (sm_zoom_by (-1))
        ;

    /* to May 2159: the Kohr-Ah won in February */
    MoveGameClockDays (1550);
    sm_enter ();
    sm_draw ();
    rendered (n++, "y2159_zoom0");
    sm_zoom_by (1);
    rendered (n, "y2159_zoom1");
}
