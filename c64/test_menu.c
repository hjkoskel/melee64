/*
 *  test_menu.c - unit tests for game/menu64 (setup flow logic).
 *
 *  Strict C89.
 */

#include "game/menu64.h"

#include <stdio.h>

static int g_fail = 0;

#define CHECK(cond, msg) do { if (!(cond)) { \
    printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); ++g_fail; } } while (0)

int main (void)
{
    b64_menu m;
    int i;

    /* HvC: one human fleet, CPU fleet generated */
    b64_menu_init (&m, 7);
    CHECK (m.screen == MENU_MODE && m.cursor == MODE_HVC, "starts on HvC");
    CHECK (m.music == 1, "music on at first");
    b64_menu_event_do (&m, MENU_LEFT);
    CHECK (m.music == 0 && m.screen == MENU_MODE, "left: music off");
    b64_menu_event_do (&m, MENU_RIGHT);
    CHECK (m.music == 1 && m.cursor == MODE_HVC, "right: music on");
    b64_menu_event_do (&m, MENU_FIRE);
    CHECK (m.screen == MENU_FLEET && m.side == 0, "fleet for P1");
    b64_menu_event_do (&m, MENU_FIRE);                  /* Earthling 11 */
    for (i = 0; i < 7; ++i)
        b64_menu_event_do (&m, MENU_DOWN);              /* Ur-Quan */
    b64_menu_event_do (&m, MENU_FIRE);                  /* 41 */
    b64_menu_event_do (&m, MENU_FIRE);                  /* 71 */
    b64_menu_event_do (&m, MENU_FIRE);                  /* 101 > 100: refused */
    CHECK (m.count[0] == 3 && b64_menu_fleet_value (&m, 0) == 71, "budget");
    b64_menu_event_do (&m, MENU_LEFT);                  /* remove last */
    CHECK (m.count[0] == 2, "remove");
    b64_menu_event_do (&m, MENU_RIGHT);                 /* column 2 */
    for (i = 0; i < 5; ++i)
        b64_menu_event_do (&m, MENU_DOWN);              /* DONE */
    CHECK (m.cursor == MENU_DONE_ROW, "done row");
    b64_menu_event_do (&m, MENU_FIRE);
    CHECK (m.screen == MENU_START, "start after P1 (CPU P2)");
    CHECK (m.count[1] >= 1 && b64_menu_fleet_value (&m, 1) <= MENU_BUDGET,
            "cpu fleet within budget");
    CHECK (b64_menu_is_cpu (&m, 1) && !b64_menu_is_cpu (&m, 0), "cpu side");
    CHECK (m.level == 1, "cpu level GOOD at first");
    b64_menu_event_do (&m, MENU_UP);
    CHECK (m.level == 2 && m.screen == MENU_START, "up: AWESOME");
    b64_menu_event_do (&m, MENU_UP);
    CHECK (m.level == 0, "up wraps: STANDARD");
    b64_menu_event_do (&m, MENU_DOWN);
    CHECK (m.level == 1, "down: next too, GOOD");

    /* HvH: both humans pick, DONE with an empty fleet is refused */
    b64_menu_init (&m, 9);
    b64_menu_event_do (&m, MENU_UP);
    CHECK (m.cursor == MODE_HVH, "cursor HvH");
    b64_menu_event_do (&m, MENU_FIRE);
    b64_menu_event_do (&m, MENU_UP);                    /* wrap to RAND */
    CHECK (m.cursor == MENU_RAND_ROW, "up wraps to RAND");
    b64_menu_event_do (&m, MENU_UP);                    /* DONE */
    CHECK (m.cursor == MENU_DONE_ROW, "DONE above RAND");
    b64_menu_event_do (&m, MENU_FIRE);
    CHECK (m.screen == MENU_FLEET && m.side == 0, "empty fleet refused");
    b64_menu_event_do (&m, MENU_RIGHT);                 /* DONE -> RAND */
    CHECK (m.cursor == MENU_RAND_ROW, "right: DONE to RAND");
    b64_menu_event_do (&m, MENU_RIGHT);
    CHECK (m.cursor == MENU_DONE_ROW, "right: RAND to DONE");
    b64_menu_event_do (&m, MENU_DOWN);
    b64_menu_event_do (&m, MENU_DOWN);                  /* wraps: Earthling */
    CHECK (m.cursor == 0, "down from RAND wraps");
    b64_menu_event_do (&m, MENU_FIRE);
    b64_menu_event_do (&m, MENU_UP);
    b64_menu_event_do (&m, MENU_UP);
    b64_menu_event_do (&m, MENU_FIRE);                  /* DONE */
    CHECK (m.screen == MENU_FLEET && m.side == 1, "fleet for P2");
    /* RAND: a random fleet within the budget, the cursor on DONE */
    b64_menu_event_do (&m, MENU_UP);                    /* RAND */
    b64_menu_event_do (&m, MENU_FIRE);
    CHECK (m.screen == MENU_FLEET && m.side == 1, "RAND stays on the screen");
    CHECK (m.count[1] >= 1 && m.count[1] <= MENU_MAX_FLEET
            && b64_menu_fleet_value (&m, 1) <= MENU_BUDGET, "RAND fleet");
    CHECK (m.cursor == MENU_DONE_ROW, "RAND: cursor on DONE");
    CHECK (m.rands == 1, "RAND counted (the screen redraws the fleet)");
    for (i = 0; i < 20; ++i)                            /* again and again */
    {
        b64_menu_event_do (&m, MENU_DOWN);
        b64_menu_event_do (&m, MENU_FIRE);
        CHECK (m.count[1] >= 1 && b64_menu_fleet_value (&m, 1) <= MENU_BUDGET,
                "RAND again");
    }
    for (i = 0; i < MENU_MAX_FLEET; ++i)
        b64_menu_event_do (&m, MENU_LEFT);              /* remove them all */
    CHECK (m.count[1] == 0 && m.screen == MENU_FLEET, "RAND ships removable");
    b64_menu_event_do (&m, MENU_LEFT);                  /* empty: back */
    CHECK (m.screen == MENU_MODE, "back to mode");

    /* CvC goes straight to start */
    b64_menu_init (&m, 11);
    b64_menu_event_do (&m, MENU_DOWN);
    b64_menu_event_do (&m, MENU_FIRE);
    CHECK (m.screen == MENU_START && m.count[0] && m.count[1], "cvc fleets");

    if (g_fail)
    {
        printf ("menu64: %d FAILED\n", g_fail);
        return 1;
    }
    printf ("menu64: all tests passed\n");
    return 0;
}
