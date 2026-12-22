/*
 *  hyrender64.h - hyperspace on the screen (C64FULLUQMPORT.md §7.3): the
 *  view of game/hyper64.c's state.
 *
 *  The screen: text mode with multicolour characters, VIC bank 3:
 *    $C000  the screen (sprite pointers at $C3F8)
 *    $C800  the characters: 0 blank, 1..64 a dot each (the starfield:
 *           1 + y * 8 + x), 65 the panel's paper, the panel's font
 *           (HR_FONT, 3x5), the radar's two sets of 7x7 (HR_RADAR_A,
 *           HR_RADAR_B: drawn in the one not shown)
 *    $D000  the sprites (data/hyper64.h, copied under the I/O)
 *  The playfield is the left 30 columns (240 x 200 pixels, UQM's pixels
 *  at 7/8): hires characters, the background $D021 the space's colour
 *  (red in hyperspace, green in QuasiSpace).  The panel, the right 10
 *  columns, is multicolour characters of only "10" ($D023, paper) and
 *  "11" (ink: the cell's colour), so the stars' sprites, behind the
 *  characters, pass under it; the radar's paper is "01" ($D022), its
 *  encounters "00" (the background).
 *
 *  Sprites, not multiplexed: 0 the flagship (hires, expanded, in the
 *  middle of the playfield), 1..7 the stars, portals and globes on the
 *  screen (multicolour: $D025 black, $D026 white, the sprite's colour
 *  the star's).
 *
 *  The host build draws into arrays (hr_mem) that test_hyper.c turns
 *  into pictures; the C64 build into the VIC's memory, the registers
 *  from a shadow (hr_commit, at the frame's start in the lower border).
 *
 *  Strict C89.
 */

#ifndef HYRENDER64_H
#define HYRENDER64_H

#include "hyper64.h"

#define HR_COLS 40
#define HR_ROWS 25
#define HR_PLAY_COLS 30
#define HR_PLAY_W (HR_PLAY_COLS * 8)
#define HR_PLAY_H 200

/* the characters */
#define HR_DOT     1
#define HR_PAPER   65
#define HR_FONT    66
#define HR_RADAR_A 114
#define HR_RADAR_B 163             /* to 211; 212..255: hyper.cfg CERAM */
#define HR_RADAR_W 7                /* cells */
#define HR_RADAR_H 7
#define HR_RADAR_COL 31
#define HR_RADAR_ROW 17

/* the sprites' blocks in the bank: frames 0..63 in blocks 64..127
 * ($D000, under the I/O), 64..71 in blocks 16..23 ($C400) */
#define HR_SPR_BLOCK  64
#define HR_SPR_BLOCK2 16
#define HR_BLOCK(f) ((ph_u8) ((f) < 64 ? HR_SPR_BLOCK + (f) \
        : HR_SPR_BLOCK2 - 64 + (f)))

/* the colours */
#define HR_BG_HYPER  2              /* red   */
#define HR_BG_QUASI  5              /* green */
#define HR_PAPER_COL 11             /* $D023: dark grey   */
#define HR_RADAR_PAPER 0            /* $D022: black       */
#define HR_SPR_MC1   0              /* $D025: black       */
#define HR_SPR_MC2   1              /* $D026: white       */

/* the VIC registers the view sets (xy: as $D000.., x, y of each) */
typedef struct hr_vic
{
    ph_u8 xy[16], msb, on, ptr[8], col[8], expx, expy, mc, prio;
    ph_u8 bg;                       /* $D021 */
} hr_vic;

extern hr_vic hr_shadow;

#ifndef __CC65__
/* the host's memory for the screen, the characters, the colour RAM and
 * the sprites (frame f, in block HR_BLOCK (f), at hr_sprmem + f * 64) */
extern ph_u8 hr_screen[1024], hr_chars[2048], hr_color[1000];
extern const ph_u8 *hr_sprmem;
#endif

/* The sprites' data and the font into the VIC's bank: once (on the C64
 * from the hyspr file at $E000, which is then overwritten; the host's
 * hr_init calls it). */
void hr_setup (void);

/* Set the screen up (the characters, the panel). */
void hr_init (void);

/* The view of this frame's state (after hy_step), into the screen and
 * the shadow.  events: hy_step's. */
void hr_frame (ph_u8 events);

/* The shadow into the VIC (C64; at the frame's start). */
void hr_commit (void);

/* Three lines of text in the panel (NULL: none), e.g. what the stubs
 * do. */
void hr_message (const char *l1, const char *l2, const char *l3);

/* Off: the screen blank, no sprites (before the program is left). */
void hr_off (void);

/* A hash of the screen, its colours, the radar and the shadow. */
ph_u16 hr_hash (void);

#endif /* HYRENDER64_H */
