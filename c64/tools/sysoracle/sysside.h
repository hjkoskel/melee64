/*
 *  sysside.h - the solar system oracle (C64FULLUQMPORT.md §7.6, §9,
 *  "sysoracle"): every star's system as UQM generates it, against the
 *  port.  A "side" generates; sysrun.c prints and checks:
 *
 *    sysuqm.c   UQM's own planets/orbits.c, calc.c, surface.c and
 *               generate/ (the oracle, host only)
 *    sysport.c  the port (game/sysgen64.c; host and C64)
 *
 *  The game state is a new game's, or a scenario's of the event oracle
 *  (tools/evoracle) at its end: both sides make it themselves (evuqm.c,
 *  evport.c), which make evcheck shows to be the same.
 *
 *  A star's record (bytes, words little-endian):
 *    the number of planets, then each planet (sorted by orbit, as UQM):
 *      type (data_index), radius (2), location x, y (2 each), moons,
 *      the outer view's temperature (2: LoadSolarSys's analysis),
 *      its world record; then its moons (after GenerateMoons):
 *        type, radius (2), location x, y (2 each), its world record
 *  A world's record (entering its orbit: generateOrbital):
 *    the conversations started, in order: count, each its CONVERSATION
 *    whether the orbit was reached (LoadPlanet): 0 or 1
 *    the lander's discovery report: SYS_STR_* (0 none), its index
 *    a report shown at once (DoDiscoveryReport): the same
 *    in orbit: the analysis: surface temperature, density, radius,
 *      gravity, rotation, tilt, tectonics, weather, atmosphere, life
 *      chance, distance to the sun (2 each); then the nodes: minerals:
 *      count, each x, y, type, density (2); energy: count, each x, y;
 *      bio: count, each x, y, type
 *    EncounterGroup, LOBYTE (EncounterRace); FuelOnBoard, the SIS's
 *    log_x, log_y (4 each); the number of encounters, the first one's
 *    race, Index, origin x, y, radius, star_pt x, y (2 each), log_x,
 *    log_y (4 each; not its crew: the oracle has no ships); the CRC-16
 *    (2) of the event oracle's record (evside.h: the game state, the
 *    fleets, CurrentActivity, the clock)
 *  Each world starts from the same game state, fleets and activity
 *  (restored after it); the clock, the fuel, the encounters go on (the
 *  hypnotized captain's 15 lost days: the Umgah's).
 *
 *  A conversation is "played" one of two ways (the side's sys_mode):
 *  SYS_KILLED, the ships it brought (npc_built_ship_q) are destroyed in
 *  it; SYS_SURVIVED, they are all still there after it.
 *
 *  Plain C89 types only: this is included next to UQM's headers.
 */

#ifndef SYSSIDE_H
#define SYSSIDE_H

#define SYS_STARS   502             /* NUM_SOLAR_SYSTEMS */
#ifdef __CC65__
#define SYS_REC_MAX 4096
#else
#define SYS_REC_MAX 32768           /* (with the IP groups) */
#endif

/* the discovery reports (lander strings, istrtab.h) */
enum
{
    SYS_STR_NONE,
    SYS_STR_ANDROSYNTH_RUINS,
    SYS_STR_AQUA,
    SYS_STR_BEAST,
    SYS_STR_BOMB,
    SYS_STR_BURV_BCS,
    SYS_STR_BURV_RUINS,
    SYS_STR_CHMMR_BASE,
    SYS_STR_DRUUGE_RUINS,
    SYS_STR_EGG_CASE,
    SYS_STR_MAIDENS,
    SYS_STR_MOONBASE,
    SYS_STR_PKUNK_RUINS,
    SYS_STR_RUINS,
    SYS_STR_SPAPLUTO,
    SYS_STR_SUN_DEVICE,
    SYS_STR_SUPOX_RUINS,
    SYS_STR_TAALO_DEVICE,
    SYS_STR_UMGAH_BCS,
    SYS_STR_VAULT,
    SYS_STR_WRECK,
    SYS_STR_COUNT
};

#define SYS_KILLED   0
#define SYS_SURVIVED 1
extern unsigned char sys_mode;

/* -g: the IP groups' records too (the host's sides) */
extern unsigned char sys_groups;

/* -p: each orbit's scan nodes too (GeneratePlanetSide, at each
 * LoadPlanet: how many times it ran, the last one's nodes in the
 * display list's order, scan << 5 | node, x, y, type, size, then the
 * random seed after); the host's sides */
extern unsigned char sys_side;

/* fuzzing (sysrun.c -r): after the scenario, the game state bytes and
 * the fleets as these bytes say (the side applies them:
 *   SYS_FUZZ_STATE bytes: the game state (GameState) as is
 *   one per race: allied_state = b % 3; if b & 4, actual_strength 0)
 * and each world's ScanRetrieveMask (the nodes taken from it) as
 * sys_world_masks () says, 0 without -r */
#define SYS_FUZZ_STATE 155          /* GAME_STATE_BYTES */
#define SYS_FUZZ_BYTES (SYS_FUZZ_STATE + 24)
void sys_fuzz_state (const unsigned char *b);
void sys_world_masks (unsigned star, unsigned planet, unsigned moon,
        unsigned long masks[3]);

/* the side: star k (0 .. SYS_STARS - 1, the star map's order) into rec,
 * its length returned */
unsigned sys_star (unsigned k, unsigned char *rec);

#endif
