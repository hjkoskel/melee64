/*
 *  menu64.c - MELEE64 setup flow (see menu64.h).
 *
 *  Strict C89.
 */

#include "menu64.h"

#include <string.h>

static const char *const g_mode_names[3] =
{
    "HUMAN VS HUMAN",
    "HUMAN VS CPU",
    "CPU VS CPU (DEMO)"
};

const char *b64_menu_mode_name (int mode)
{
    if (mode < 0 || mode >= 3)
        return "";
    return g_mode_names[mode];
}

static ph_u16 menu_rand (b64_menu *m)
{
    ph_u16 s = m->seed;
    s ^= (ph_u16) (s << 7);
    s ^= (ph_u16) (s >> 9);
    s ^= (ph_u16) (s << 8);
    m->seed = s;
    return s;
}

void b64_menu_init (b64_menu *m, ph_u16 seed)
{
    memset (m, 0, sizeof (*m));
    m->screen = MENU_MODE;
    m->mode = MODE_HVC;
    m->cursor = MODE_HVC;
    m->seed = seed ? seed : 0x1234;
    m->music = 1;
    m->level = 1;                     /* AI_GOOD (ai64.h) */
}

int b64_menu_is_cpu (const b64_menu *m, int side)
{
    return m->mode == MODE_CVC || (m->mode == MODE_HVC && side == 1);
}

ph_u8 b64_menu_fleet_value (const b64_menu *m, int side)
{
    ph_u8 i, v = 0;
    for (i = 0; i < m->count[side]; ++i)
        v = (ph_u8) (v + b64_ship_get (m->fleet[side][i])->cost);
    return v;
}

void b64_menu_random_fleet (b64_menu *m, int side)
{
    ph_u8 tries;
    m->count[side] = 0;
    for (tries = 0; tries < 40 && m->count[side] < MENU_MAX_FLEET; ++tries)
    {
        ph_u8 t = (ph_u8) (menu_rand (m) % B64_NUM_SHIPS);
        if (b64_menu_fleet_value (m, side) + b64_ship_get (t)->cost
                <= MENU_BUDGET)
            m->fleet[side][m->count[side]++] = t;
    }
    if (m->count[side] == 0)
        m->fleet[side][m->count[side]++] = 4;   /* cheapest: Shofixti */
}

/* advance from the fleet screen of `m->side` to the next human side or
 * to START (CPU fleets are generated on the way) */
static void next_fleet (b64_menu *m, int from)
{
    int s;
    for (s = from; s < 2; ++s)
    {
        if (b64_menu_is_cpu (m, s))
            b64_menu_random_fleet (m, s);
        else
        {
            m->side = (ph_u8) s;
            m->cursor = 0;
            m->screen = MENU_FLEET;
            return;
        }
    }
    m->screen = MENU_START;
}

b64_menu_screen b64_menu_event_do (b64_menu *m, b64_menu_event ev)
{
    switch (m->screen)
    {
    case MENU_MODE:
        if (ev == MENU_UP)
            m->cursor = (ph_u8) (m->cursor ? m->cursor - 1 : 2);
        else if (ev == MENU_DOWN)
            m->cursor = (ph_u8) (m->cursor == 2 ? 0 : m->cursor + 1);
        else if (ev == MENU_LEFT || ev == MENU_RIGHT)
            m->music = (ph_u8) !m->music;
        else if (ev == MENU_FIRE)
        {
            m->mode = (b64_menu_mode) m->cursor;
            m->count[0] = m->count[1] = 0;
            next_fleet (m, 0);
        }
        break;

    case MENU_FLEET:
        if (ev <= MENU_DOWN || ev == MENU_RIGHT)
        {
            ph_u8 c = m->cursor;            /* (one copy: smaller in cc65) */
            if (ev == MENU_UP)
                c = (ph_u8) (c ? c - 1 : MENU_RAND_ROW);
            else if (ev == MENU_DOWN)
                c = (ph_u8) (c == MENU_RAND_ROW ? 0 : c + 1);
            else if (c >= MENU_DONE_ROW)    /* right: DONE <-> RAND */
                c = (ph_u8) ((MENU_DONE_ROW + MENU_RAND_ROW) - c);
            else if (c < MENU_COL_ROWS)     /* right: the other column */
                c += MENU_COL_ROWS;
            else
                c -= MENU_COL_ROWS;
            m->cursor = c;
        }
        else if (ev == MENU_LEFT)
        {
            if (m->count[m->side])
                --m->count[m->side];
            else
            {
                m->screen = MENU_MODE;
                m->cursor = (ph_u8) m->mode;
            }
        }
        else if (ev == MENU_FIRE)
        {
            if (m->cursor == MENU_DONE_ROW)
            {
                if (m->count[m->side])
                    next_fleet (m, m->side + 1);
            }
            else if (m->cursor == MENU_RAND_ROW)
            {
                b64_menu_random_fleet (m, m->side);
                m->cursor = MENU_DONE_ROW;
                ++m->rands;
            }
            else if (m->count[m->side] < MENU_MAX_FLEET
                    && b64_menu_fleet_value (m, m->side)
                       + b64_ship_get (m->cursor)->cost <= MENU_BUDGET)
                m->fleet[m->side][m->count[m->side]++] = m->cursor;
        }
        break;

    case MENU_START:
        if (ev <= MENU_DOWN)            /* up / down: next CPU level */
        {
            if (++m->level == MENU_LEVELS)
                m->level = 0;
        }
        else if (ev == MENU_LEFT)
        {
            m->screen = MENU_MODE;
            m->cursor = (ph_u8) m->mode;
        }
        break;
    }
    return m->screen;
}
