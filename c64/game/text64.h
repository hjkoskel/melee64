/*
 *  text64.h - text on the 40-column character screen: VIC bank 3
 *  ($C000-$FFFF), screen A at $C000 (B at $C400), the font in the
 *  character set at $C800 (data/font64.h).  Every mode program uses it
 *  (text64.c; C64: text_c64.s).
 *
 *  Strict C89.
 */

#ifndef TEXT64_H
#define TEXT64_H

#include "physics64.h"
#include "ships64.h"

#define R64_SCREEN_A   0xC000
#define R64_SCREEN_B   0xC400
#define R64_CHARSET    0xC800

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

/* VIC bank 3, black, hires characters, sprites off, the font */
void r64_text_init (void);
/* text screen: screen A cleared, no sprites, display on */
void r64_text_mode (void);
void r64_clear (void);
/* s at (cx, cy) of a screen (up to column 39) with its colour */
void r64_put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
        ph_u8 color);
/* the whole screen and colour RAM */
void r64_fill_screen (ph_u16 screen, ph_u8 code, ph_u8 color);
/* on screen A */
void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color);
void r64_print_centered (ph_u8 cy, const char *s, ph_u8 color);
/* n right-aligned in width (at most 5) columns */
void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 width, ph_u8 color);

/* ship type's name in at most 8 characters */
extern const char *const r64_short_names[B64_NUM_TYPES];
const char *r64_short_name (ph_u8 type);

#endif /* TEXT64_H */
