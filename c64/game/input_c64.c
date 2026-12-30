/*
 *  input_c64.c - CIA #1 joystick ports.
 *
 *    port 2: $DC00 (PA) bits 0-4, port 1: $DC01 (PB) bits 0-4, active low
 *    bit 0 up, 1 down, 2 left, 3 right, 4 fire
 *
 *  The KERNAL keyboard scan is disabled (irq_c64.s does not call it), and
 *  PA is left driving $FF so no keyboard column is selected: pressed keys
 *  can then not show up as phantom port-1 input.
 *
 *  Strict C89.
 */

#include "input64.h"

#define CIA1_PA   (*(volatile unsigned char *) 0xDC00)
#define CIA1_PB   (*(volatile unsigned char *) 0xDC01)
#define CIA1_DDRA (*(volatile unsigned char *) 0xDC02)
#define CIA1_DDRB (*(volatile unsigned char *) 0xDC03)

void in_init (void)
{
    CIA1_DDRA = 0xFF;      /* PA output (keyboard columns), all high */
    CIA1_PA = 0xFF;
    CIA1_DDRB = 0x00;      /* PB input (keyboard rows / port 1) */
}

/* No optimizing here: cc65's optimizer does not honour "volatile", and
 * turned "CIA1_PA = 0xFF; v = CIA1_PA;" into using the $FF just stored,
 * so port 2 always read "nothing pressed" (it even drops inline asm). */
#pragma optimize (push, off)
unsigned char in_joy (unsigned char port)
{
    unsigned char v;
    if (port == 1)
        v = CIA1_PB;
    else
    {
        CIA1_PA = 0xFF;             /* no keyboard column selected */
        v = CIA1_PA;
    }
    return (unsigned char) (~v & 0x1F);
}
#pragma optimize (pop)

/* (UQM64's programs: unused, C64FULLUQMPORT.md section 5.6) */
#if !defined (PRG_LANDER) && !defined (PRG_ORBIT) && !defined (PRG_HYPER) \
        && !defined (PRG_SOLARSYS) && !defined (UQM_CAMP)
void in_push (unsigned char port, unsigned char state)
{
    (void) port;
    (void) state;
}
#endif
