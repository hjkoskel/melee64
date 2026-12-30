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
 *                the starbase), the stored block's size, the block's
 *                Fletcher-16 sum
 *      the block: uqm_game's SV_GAME_SIZE bytes (cc65's layout: no
 *                padding, little-endian; game/save64f.h lists its
 *                fields), stored packed (sv_zpack: its zero runs; most
 *                of a game's bytes are 0), or as it is (SV_GAME_SIZE
 *                bytes stored) if it would not be smaller
 *      SV_LIST_HDR the worlds' list's size (word) and its sv_sum (word)
 *      the list: the worlds the lander took nodes on, the oldest first
 *                (game/worlds64.h: the RAM's newest and the older ones
 *                of the save the game came from), as many as fit in
 *                SV_FILE_MAX bytes (the oldest dropped)
 *    "uqmsaves", the slot list, a PRG file:
 *      2 bytes   the load address
 *      3 bytes   "UI", SV_VERSION
 *      SV_SLOTS records of SV_REC bytes (SVR_*): used, the date, where,
 *                the RU, the star's name
 *
 *  The C64 packs the block from the resident state as it is and reads
 *  it back the same way; the host (test_save) converts its own struct
 *  to and from the format (sv_pack, sv_unpack).  (Version 1, 2026-12:
 *  the block as it is, 10 blocks a game; version 2 packed, a new game's
 *  is 3: six fit on the game's disk, C64FULLUQMPORT.md section 7.16;
 *  version 3 the names, a NUL in each name's last byte; version 4 the
 *  worlds' list after the block, instead of one world's in it.)
 *
 *  Strict C89.
 */

#ifndef SAVE64_H
#define SAVE64_H

#include "gstate64.h"

#define SV_SLOTS     6
#define SV_VERSION   4
#define SV_GAME_SIZE 2313           /* cc65's sizeof (uqm_game): save64.c
                                     * checks it on the C64            */
/* the header */
#define SVH_MAGIC0   0              /* 'U' (ASCII)                     */
#define SVH_MAGIC1   1              /* 'S'                             */
#define SVH_VERSION  2
#define SVH_PRG      3              /* the program to go on in          */
#define SVH_SIZE     4              /* the stored block's size (word):
                                     * SV_GAME_SIZE as it is, less
                                     * packed                          */
#define SVH_SUM      6              /* sv_sum of the block (word)       */
/* the names, last in the block (gstate64.h; test_save checks cc65's
 * layout) */
#define SV_SHIP_NAME    (SV_GAME_SIZE - 2 * SIS_NAME_SIZE)
#define SV_CAPTAIN_NAME (SV_GAME_SIZE - SIS_NAME_SIZE)
#define SV_HDR       8
#define SV_LIST_HDR  4
/* a file at most: with no world, with its worlds (the C64 reads a save
 * to $E000 and merges the RAM's worlds into its list there,
 * WL_GROW bytes more: game/menuovl64.c) */
#define SV_FILE      (2 + SV_HDR + SV_GAME_SIZE + SV_LIST_HDR)
#define SV_FILE_MAX  5104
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
/* the header (SV_HDR bytes) of the block game, to go on in prg,
 * stored in stored bytes (sv_zpack's) */
void sv_header (ph_u8 *h, ph_u8 prg, const ph_u8 *game, ph_u16 stored);
/* is it a good save (game: the block unpacked): SV_OK, or what is
 * wrong */
ph_u8 sv_check (const ph_u8 *h, const ph_u8 *game);
/* the block game packed to out (room for SV_GAME_SIZE bytes): zero
 * runs as 0 and their length (1 .. 255), other bytes as they are; its
 * size, less than SV_GAME_SIZE, or SV_GAME_SIZE with the block copied
 * as it is (it would not be smaller) */
ph_u16 sv_zpack (const ph_u8 *game, ph_u8 *out);
/* the stored block (n bytes, sv_zpack's) to game's SV_GAME_SIZE bytes:
 * 1, or 0 if it does not come out at that size */
ph_u8 sv_zunpack (const ph_u8 *in, ph_u16 n, ph_u8 *game);
/* a saved game read: its header h, the stored block after it, unpacked
 * to game (SV_GAME_SIZE bytes) and checked, its worlds' list too:
 * SV_OK, or what is wrong */
ph_u8 sv_load (const ph_u8 *h, ph_u8 *game);
/* the worlds' list after the stored block of the saved game with
 * header h, its size to *n: 0 if it is not well formed (size, sum,
 * entries) */
ph_u8 *sv_list (ph_u8 *h, ph_u16 *n);
/* the list's header (SV_LIST_HDR bytes) for list l of n bytes */
void sv_list_header (ph_u8 *t, const ph_u8 *l, ph_u16 n);
/* the room for a list after a stored block of n bytes: its bytes at
 * most */
#define SV_LIST_ROOM(n) (SV_FILE_MAX - (2 + SV_HDR + SV_LIST_HDR) - (n))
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
