/*
 *  elemcol64.h - the element categories' colours (COMMON .. EXOTIC), the
 *  same in the cargo menu (game/menuovl64.c), ORBIT's scan
 *  (game/orbr64.c) and on the lander's surface (game/lnddraw64.c): from
 *  the colour RAM's first eight, all a multicolour character's own
 *  colour can be.  UQM's cargo_color (gameopt.c) nearest: common blue,
 *  corrosive red, base metal white, noble gas cyan, rare earth green,
 *  precious yellow, radioactive yellow (UQM's orange, not among the
 *  eight), exotic purple.  No other header needed (the C64's colour
 *  numbers: text64.h's C_*).
 *
 *  Strict C89.
 */

#ifndef ELEMCOL64_H
#define ELEMCOL64_H

#define ELEMENT_COLOR_LIST 6, 2, 1, 3, 5, 7, 7, 4
#define ELEMENT_COLORS { ELEMENT_COLOR_LIST }

#endif
