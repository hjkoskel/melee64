/*
 *  input_host.c - scripted input for host builds/tests.
 *
 *  in_push(port, state) queues states; in_joy(port) pops one per call
 *  (0 when the queue is empty).
 *
 *  Strict C89.
 */

#include "input64.h"

#define QLEN 256

static unsigned char g_q[2][QLEN];
static unsigned int g_head[2], g_tail[2];

void in_init (void)
{
    g_head[0] = g_head[1] = g_tail[0] = g_tail[1] = 0;
}

void in_push (unsigned char port, unsigned char state)
{
    unsigned int p = port == 1 ? 0u : 1u;
    if (g_tail[p] - g_head[p] < QLEN)
        g_q[p][g_tail[p]++ % QLEN] = state;
}

unsigned char in_joy (unsigned char port)
{
    unsigned int p = port == 1 ? 0u : 1u;
    if (g_head[p] == g_tail[p])
        return 0;
    return g_q[p][g_head[p]++ % QLEN];
}

/* no keyboard on the host: tests drive the menu with in_push */
unsigned char in_keys (void)
{
    return 0;
}

/* no RUN/STOP on the host */
unsigned char in_stop (void)
{
    return 0;
}
