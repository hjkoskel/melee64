/*
 *  input64.h - input seam for MELEE64.
 *
 *    input_host.c - scripted input queue for PC development / tests
 *    input_c64.c  - CIA #1 joystick ports (port 1 = $DC01, port 2 = $DC00)
 *    keys_c64.s   - the keyboard (menu)
 *
 *  Strict C89.
 */

#ifndef INPUT64_H
#define INPUT64_H

#define IN_UP     0x01
#define IN_DOWN   0x02
#define IN_LEFT   0x04
#define IN_RIGHT  0x08
#define IN_FIRE   0x10

void in_init (void);

/* Joystick state of port 1 or 2 (bitmask of IN_*). */
unsigned char in_joy (unsigned char port);

/* The keyboard, for the menu only: cursor keys (SHIFT: up / left),
 * RETURN or SPACE as IN_* bits; 0 while joystick port 1 is in use (it
 * shares the keyboard lines).  C64: keys_c64.s; host: always 0. */
unsigned char in_keys (void);

/* RUN/STOP held: 1 (a battle goes back to the menu; game64.c).  C64:
 * keys_c64.s; host: always 0. */
unsigned char in_stop (void);

/* Host only: queue a state for in_joy(port) (consumed one per read). */
void in_push (unsigned char port, unsigned char state);

#endif /* INPUT64_H */
