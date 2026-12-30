/*
 *  worlds64.h - the worlds the lander took nodes on: UQM's starinfo.dat
 *  (state.c GetPlanetInfo, PutPlanetInfo: each world's
 *  ScanRetrieveMask), C64FULLUQMPORT.md §10.
 *
 *  UQM keeps every world's three masks (minerals, energy, life) in the
 *  game.  The port keeps a list: the recent worlds in RAM (g_wl, at
 *  RES_WORLDS below the resident block: it stays while the programs
 *  switch; ORBIT reads it, LANDER adds to it), and all of them in the
 *  saved game (game/save64.h): a save writes the list of the save the
 *  game came from (loaded from, or saved to last) with the RAM's merged
 *  in, and a load puts the newest that fit back in RAM.  While the game
 *  is played the save disk is not in the drive: a world that fell out
 *  of the RAM's list (the oldest go first) is not known again until
 *  that save is loaded... and then only if it is among the newest.
 *
 *  A list is entries one after the other, the oldest first:
 *    byte 0     the star (g_uqm.cur_star) bits 0-7
 *    byte 1     bit 0 the star's bit 8; bits 1-4 the planet
 *               (ip_planet - 1); bits 5-7 the orbit (in_orbit - 1: 0
 *               the planet, 1.. its moons)
 *    byte 2     which masks follow: bit i scan i's (WL_SCANS),
 *               no other bit
 *    then each of those masks, not 0, in 4 bytes (little-endian)
 *  A world with no node taken has no entry.  The first two bytes are
 *  the world's key (wl_key): a list has each key once.
 *
 *  Strict C89.
 */

#ifndef WORLDS64_H
#define WORLDS64_H

#include "gstate64.h"

#define WL_SCANS  3                 /* NUM_SCAN_TYPES (data/plan64.h)   */
#define WL_RAM    124               /* the RAM's list: its bytes        */
#define WL_ENTRY  15                /* an entry at most                 */
#define WL_GROW   256               /* what wl_merge adds at most:
                                     * every RAM entry (at least 7
                                     * bytes) grown to WL_ENTRY        */
#define WL_GONE   0x80              /* (wl_merge's mark, in byte 2)     */
#define WL_NO_SRC 0xFF

/* the recent worlds, and the save they came from */
typedef struct wl_state
{
    ph_u8 used;                     /* the list's bytes                */
    ph_u8 src;                      /* the slot of the save the game
                                     * came from (WL_NO_SRC: none)     */
    ph_u16 src_sum;                 /* that save's sum (SVH_SUM)       */
    ph_u8 list[WL_RAM];
} wl_state;

#ifdef __CC65__
#include "res64.h"
#define g_wl (*(wl_state *) RES_WORLDS)
#else
extern wl_state g_wl;               /* (game/gstate64.c)               */
#endif

/* (the entries' wl_size, wl_find, wl_masks, wl_make: game/worlds64.c;
 * the RAM's wl_key, wl_get, wl_put: game/wlplay64.c; the saves'
 * wl_check, wl_tail, wl_merge: game/wlsave64.c) */

/* a new game's: none (uqm_new_game) */
#define WL_CLEAR() (g_wl.used = 0, g_wl.src = WL_NO_SRC)

/* the key (2 bytes) of a world: star 1.., planet 1..16, orbit 1..8 */
void wl_key (ph_u8 *k, ph_u16 star, ph_u8 planet, ph_u8 orbit);
/* an entry's bytes */
ph_u8 wl_size (const ph_u8 *e);
/* the entry with key k in list l (n bytes), or 0 */
ph_u8 *wl_find (ph_u8 *l, ph_u16 n, const ph_u8 *k);
/* the entry's masks ORed into m[WL_SCANS] */
void wl_masks (const ph_u8 *e, ph_u32 *m);
/* the entry for key k with masks m to e (room for WL_ENTRY bytes): its
 * size; 0 (nothing written) if no mask has a bit */
ph_u8 wl_make (ph_u8 *e, const ph_u8 *k, const ph_u32 *m);
/* the world's masks from the RAM's list (0s if it has none) */
void wl_get (const ph_u8 *k, ph_u32 *m);
/* the world's masks to the RAM's list as its newest (no mask set:
 * nothing changes); the oldest dropped as it fills */
void wl_put (const ph_u8 *k, const ph_u32 *m);
/* 1 if list l (n bytes) is well formed: whole entries, byte 2 and the
 * masks as above */
ph_u8 wl_check (const ph_u8 *l, ph_u16 n);
/* where list l's (n bytes) last room bytes or less start: whole
 * entries, the newest */
ph_u16 wl_tail (const ph_u8 *l, ph_u16 n, ph_u16 room);
/* a saved list l (n bytes, room for n + WL_GROW) and the RAM's
 * merged, to l: the saved entries the RAM has not, then the RAM's,
 * each with its saved masks too (ORed); its bytes */
ph_u16 wl_merge (ph_u8 *l, ph_u16 n);

#endif /* WORLDS64_H */
