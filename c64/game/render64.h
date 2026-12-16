/*
 *  render64.h - MELEE64 video output (VIC-II, PAL), through display.h.
 *
 *  Memory map (VIC bank 3, $C000-$FFFF; nothing here is in the cc65
 *  program area, which ends at $C000 - see melee64.cfg):
 *
 *    $C000-$C3FF  screen A (+ sprite pointers at $C3F8)
 *    $C400-$C7FF  screen B (+ sprite pointers at $C7F8)
 *    $C800-$CFFF  charset: 0-82 static (font64.h), 96-255 dynamic
 *    $D000-$D7FF  ship sprites: the 16 facings of the ship in code slot 0
 *                 ($D000) and slot 1 ($D400), RAM under the I/O area,
 *                 loaded from disk (race64.c, r64_load_ship)
 *    $D800-$DA3F  explosion sprites
 *    $DA40-$DF7F  asteroid sprites (21 rotation frames, hardware sprites
 *                 2-6; ships are sprites 0-1)
 *    $E000-$F77F  race code slots 0 and 1 (race64.h), RAM under the
 *                 KERNAL ROM, which is banked out (except while loading)
 *    $F780-$FFF9  HIBSS: big render tables (melee64.cfg)
 *
 *  Battle display: 32x25-cell playfield (256x200 px) + 8-column status
 *  panel on the right (like UQM's 256-px space + 64-px status panel).
 *  Ships and asteroids are hardware sprites; shots, fighters, sparks and
 *  laser beams are drawn as "soft sprites" into dynamic characters.
 *  Screens A/B are double-buffered (flip in the vertical blank), so the
 *  soft-sprite layer never tears.
 *
 *  Strict C89.
 */

#ifndef RENDER64_H
#define RENDER64_H

#include "battle64.h"

#define R64_SCREEN_A   0xC000
#define R64_SCREEN_B   0xC400
#define R64_CHARSET    0xC800
#define R64_SPRITES    0xD000
/* the loading screen's "LOADING" row (render64.c r64_load_ship; the
 * battle's "READY - PRESS FIRE" goes there: game64.c ready_wait) */
#define R64_LOAD_TEXT_ROW 16

/* colours */
#define C_BLACK 0
#define C_WHITE 1
#define C_RED 2
#define C_CYAN 3
#define C_PURPLE 4
#define C_GREEN 5
#define C_BLUE 6
#define C_YELLOW 7
#define C_ORANGE 8
#define C_BROWN 9
#define C_LTRED 10
#define C_DGREY 11
#define C_GREY 12
#define C_LTGREEN 13
#define C_LTBLUE 14
#define C_LGREY 15

void r64_init (void);

/* --- text screens (menus): always screen A, no sprites --------------- */
void r64_text_mode (void);
/* ship type's name in at most 8 characters */
const char *r64_short_name (ph_u8 type);
/* zero-RLE unpack of n bytes to VIC bank 3 RAM (also under the I/O) */
void r64_unpack (const ph_u8 *z, ph_u16 dst, ph_u16 n);
/* race64.c race_loader: ship type's sprites (and code) into a slot */
void r64_load_ship (ph_u8 slot, ph_u8 type);
void r64_clear (void);
void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color);
void r64_print_centered (ph_u8 cy, const char *s, ph_u8 color);
void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 width, ph_u8 color);

/* --- battle -------------------------------------------------------- */
void r64_battle_begin (const b64_battle *b);
/* Draw the battle state into the hidden buffer. */
void r64_battle_draw (const b64_battle *b);
/* Show the buffer drawn last (call in the vertical blank). */
void r64_battle_flip (void);
void r64_battle_end (void);

#endif /* RENDER64_H */
