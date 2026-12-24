/*
 *  save64.h - saved games (C64FULLUQMPORT.md §7.14): the file's format,
 *  its check and the slot list's records.  UQM's save.c and load.c
 *  write each structure field by field; the port's state is one block
 *  (uqm_game, game/gstate64.h), so a save is that block as the C64
 *  keeps it, after a header:
 *
 *    "uqmsave.N" (N = 0 .. SV_SLOTS - 1), a PRG file:
 *      2 bytes   the load address (any: it is loaded to a given one)
 *      SV_HDR    the header (SVH_*): "US", SV_VERSION, the program to
 *                go on in (PRG_ID_HYPER, _SOLARSYS, _ORBIT, or _COMM at
 *                the starbase), the block's size, its Fletcher-16 sum
 *      SV_GAME_SIZE  uqm_game's bytes (cc65's layout: no padding,
 *                little-endian; game/save64f.h lists its fields)
 *    "uqmsaves", the slot list, a PRG file:
 *      2 bytes   the load address
 *      3 bytes   "UI", SV_VERSION
 *      SV_SLOTS records of SV_REC bytes (SVR_*): used, the date, where,
 *                the RU, the star's name
 *
 *  The C64 writes the block from the resident state as it is and reads
 *  it back the same way; the host (test_save) converts its own struct
 *  to and from the format (sv_pack, sv_unpack).
 *
 *  Strict C89.
 */

#ifndef SAVE64_H
#define SAVE64_H

#include "gstate64.h"

#define SV_SLOTS     6
#define SV_VERSION   1
#define SV_GAME_SIZE 2329           /* cc65's sizeof (uqm_game): save64.c
                                     * checks it on the C64            */
/* the header */
#define SVH_MAGIC0   0              /* 'U' (ASCII)                     */
#define SVH_MAGIC1   1              /* 'S'                             */
#define SVH_VERSION  2
#define SVH_PRG      3              /* the program to go on in          */
#define SVH_SIZE     4              /* SV_GAME_SIZE (word)              */
#define SVH_SUM      6              /* sv_sum of the block (word)       */
#define SV_HDR       8
#define SV_FILE      (2 + SV_HDR + SV_GAME_SIZE)
/* the slot list's records */
#define SVR_USED     0              /* 1: a game is saved there          */
#define SVR_DAY      1
#define SVR_MONTH    2              /* 1..12                             */
#define SVR_YEAR     3              /* word                             */
#define SVR_WHERE    5              /* SV_AT_*                          */
#define SVR_RU       6              /* long                             */
#define SVR_NAME     10             /* the star's name (ASCII; NUL-padded,
                                     * none after SV_NAME_LEN)          */
#define SV_NAME_LEN  22
#define SV_REC       32
#define SV_INDEX_HDR 3
#define SV_INDEX     (2 + SV_INDEX_HDR + SV_SLOTS * SV_REC)
/* where the game was saved */
#define SV_AT_HYPER    0
#define SV_AT_QUASI    1
#define SV_AT_SYSTEM   2
#define SV_AT_STARBASE 3

/* sv_check's answers */
#define SV_OK          0
#define SV_BAD_MAGIC   1            /* not a saved game                 */
#define SV_BAD_VERSION 2            /* another version's, or size       */
#define SV_BAD_SUM     3            /* damaged                          */
#define SV_BAD_PRG     4            /* nowhere to go on                 */

/* Fletcher-16 of n bytes (the two sums mod 255: low, high) */
ph_u16 sv_sum (const ph_u8 *p, ph_u16 n);
/* the header (SV_HDR bytes) of the block game, to go on in prg */
void sv_header (ph_u8 *h, ph_u8 prg, const ph_u8 *game);
/* is it a good save: SV_OK, or what is wrong */
ph_u8 sv_check (const ph_u8 *h, const ph_u8 *game);
/* the slot list's record (SV_REC bytes) of g_uqm, saved to go on in
 * prg */
void sv_record (ph_u8 *rec, ph_u8 prg);

#ifndef __CC65__
/* the host's uqm_game to and from the format (SV_GAME_SIZE bytes) */
void sv_pack (const uqm_game *g, ph_u8 *out);
void sv_unpack (uqm_game *g, const ph_u8 *in);
/* every field random (rnd: 32 random bits a call) */
void sv_fuzz (uqm_game *g, ph_u32 (*rnd) (void));
/* the fields' offsets in the format, in save64f.h's order (SV_GAME,
 * then each nested list's first element's); their number (out: room
 * for SV_MAX_FIELDS) */
#define SV_MAX_FIELDS 160
ph_u16 sv_offsets (ph_u16 *out);
#endif

#endif /* SAVE64_H */
