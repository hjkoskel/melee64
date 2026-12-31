/*
 *  smtest64.c - the starmap's render check: the same renders on the host
 *  (test_starmap.c) and on the C64 (main_starmap.c, SM_RCHK), each
 *  hashed (bm_hash) by the caller.  A new game with every sphere known,
 *  each zoom level on Sol, the cursor moved, the search by name (a
 *  star found, a cluster's third, none, undone), then 2159 after the
 *  Kohr-Ah won.
 *
 *  Strict C89.
 */

#include <string.h>

#include "starmap64.h"
#include "smtest64.h"
#include "data/stars64.h"

/* the search's text is ASCII (cc65 would make the literals PETSCII) */
#ifdef __CC65__
#include <ascii_charmap.h>
#endif

/* text typed, then "next" pressed nexts times (main_starmap.c search) */
static void
search (const char *text, ph_u8 nexts)
{
    strcpy (ss_text, text);
    ss_match (1);
    while (nexts--)
        ss_match (0);
    if (ss_star () >= 0)
        sm_goto_star (ss_star ());
    sm_draw_search (1);
}

void
sm_selftest (void (*rendered) (ph_u8 n, const char *name))
{
    static const char *const zname[SM_MAX_ZOOM + 1] =
    {
        "new_zoom0", "new_zoom1", "new_zoom2", "new_zoom3", "new_zoom4"
    };
    ph_u8 i, z, n = 0;
    ph_u16 k;
    ph_i16 ox, oy;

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

    /* the search, at zoom 4: the map drawn again around the star */
    ox = sm_cux;
    oy = sm_cuy;
    search ("alpha cen", 0);
    rendered (n++, "search_alpha_cen");
    search ("cen", 2);
    rendered (n++, "search_cen_next2");
    search ("alpac", 0);            /* no match: every star tried */
    rendered (n++, "search_none");
    sm_goto (ox, oy);
    sm_draw_search (0);
    rendered (n++, "search_undone");
    while (sm_zoom_by (-1))
        ;

    /* to May 2159: the Kohr-Ah won in February */
    MoveGameClockDays (1550);
    sm_enter ();
    sm_draw ();
    rendered (n++, "y2159_zoom0");
    sm_zoom_by (1);
    rendered (n++, "y2159_zoom1");

    /* the autopilot's path: from the ship to a star far off (zoom 1),
     * then from a system's star (Sol) at zoom 2 */
    g_uqm.autopilot_x = (ph_i16) star_table[300].x;
    g_uqm.autopilot_y = (ph_i16) star_table[300].y;
    sm_draw ();
    rendered (n++, "autopilot");
    g_uqm.activity = IN_INTERPLANETARY;
    for (k = 0; k < NUM_STARS; ++k)
        if (star_table[k].x == 1752 && star_table[k].y == 1450)  /* Sol */
            g_uqm.cur_star = (ph_u16) (k + 1);
    sm_zoom_by (1);
    rendered (n, "autopilot_system");
}
