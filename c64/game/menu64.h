/*
 *  menu64.h - MELEE64 setup flow (replaces UQM's SuperMelee team editor,
 *  per melee64port.md section 4):
 *
 *    MODE   HUMAN vs HUMAN / HUMAN vs CPU / CPU vs CPU (demo);
 *           left / right: battle music on / off
 *    FLEET  per human side: add ships (Super Melee cost) up to a fixed
 *           point pool and MENU_MAX_FLEET ships, or RAND: a random fleet;
 *           CPU sides get a random fleet within the same pool
 *    START  press fire to launch the battle; up / down: CPU level
 *           (ai64.h ratings STANDARD / GOOD / AWESOME) when a side is CPU
 *
 *  Pure logic (no I/O): unit-tested on the host by test_menu.c.
 *
 *  Strict C89.
 */

#ifndef MENU64_H
#define MENU64_H

#include "battle64.h"

#define MENU_BUDGET 100     /* points per side */
#define MENU_MAX_FLEET 7    /* ships per side (the battle takes 14:
                             * B64_MAX_FLEET, a campaign's)          */

typedef enum
{
    MENU_MODE = 0,
    MENU_FLEET,
    MENU_START
} b64_menu_screen;

typedef enum
{
    MODE_HVH = 0,
    MODE_HVC,
    MODE_CVC
} b64_menu_mode;

typedef enum
{
    MENU_UP = 0,
    MENU_DOWN,
    MENU_LEFT,          /* remove last ship / go back */
    MENU_FIRE,
    MENU_RIGHT          /* fleet screen: the other column */
} b64_menu_event;

typedef struct b64_menu
{
    b64_menu_screen screen;
    b64_menu_mode   mode;
    ph_u8 side;                       /* fleet being edited          */
    ph_u8 cursor;
    ph_u8 fleet[2][MENU_MAX_FLEET];
    ph_u8 count[2];
    ph_u16 seed;
    ph_u8 music;                      /* battle music on (1) / off   */
    ph_u8 level;                      /* CPU rating (b64_ai_rating)  */
    ph_u8 rands;                      /* RAND presses (redraw check) */
} b64_menu;

#define MENU_LEVELS 3                 /* STANDARD, GOOD, AWESOME     */

#define MENU_DONE_ROW B64_NUM_SHIPS   /* cursor row of "DONE" */
#define MENU_RAND_ROW (B64_NUM_SHIPS + 1) /* "RAND", beside DONE: a random
                                         * fleet (then the cursor on DONE) */
/* fleet screen: two columns, ships 0..12 and 13..24 + DONE, RAND */
#define MENU_COL_ROWS 13

void b64_menu_init (b64_menu *m, ph_u16 seed);
b64_menu_screen b64_menu_event_do (b64_menu *m, b64_menu_event ev);

int b64_menu_is_cpu (const b64_menu *m, int side);
ph_u8 b64_menu_fleet_value (const b64_menu *m, int side);
const char *b64_menu_mode_name (int mode);
/* Fill a CPU fleet at random within the budget. */
void b64_menu_random_fleet (b64_menu *m, int side);

#endif /* MENU64_H */
