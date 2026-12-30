/*
 *  sysgen64.h - generating a solar system (C64FULLUQMPORT.md section
 *  7.6): UQM's planets/orbits.c (FillOrbits), calc.c
 *  (DoPlanetaryAnalysis), surface.c (the scan nodes),
 *  generate/gendefault.c and the special systems' generators
 *  (generate/gen*.c, gendef.c) as the port runs them:
 *
 *    sysgen64.c   the default generator and what they all use
 *    sysspec64.c  the special systems
 *
 *  The names are UQM's where the meaning is: UQM's SOLARSYS_STATE is
 *  g_sys (one system at a time), a PLANET_DESC a sys_desc, SYSTEM_INFO
 *  with its PLANET_INFO a sys_info.  The functions take no
 *  solarSys: it is always g_sys.
 *
 *  A conversation (UQM's InitCommunication, which returns when it and
 *  its battle are over) is another program on the C64: the generator
 *  asks for it (InitCommunication sets g_sys.comm) and returns; when it
 *  is over (its ships destroyed or not: npc_built_ship_q), the caller
 *  calls the system's after () hook, which goes on where UQM's code
 *  goes on after InitCommunication: where, the generator said in
 *  g_sys.resume.  sys_enter_orbit ... sys_comm_over are that loop.
 *
 *  Strict C89.
 */
#ifndef SYSGEN64_H
#define SYSGEN64_H

#include "gstate64.h"
#include "data/stars64.h"
#include "data/plan64.h"

/* the planet data's reads (PLAN64_IO: from under the I/O, game/plan64.c):
 * planet type i's type byte, plan_dist[c][i], disc_count[i], and plan_get:
 * type i's plan64 copied to *d (d returned) */
#if defined (__CC65__) && defined (PLAN64_IO)
ph_u8 __fastcall__ io_byte (const void *p);
void io_copy (void *d, const void *s, ph_u8 n);
#define PLAN_TYPE(i) io_byte (&plan_frame[i].type)
#define PLAN_DIST(c, i) io_byte (&plan_dist[c][i])
#define DISC_VISITS(i) io_byte (&disc_count[i])
#define plan_get(d, i) (io_copy ((d), &plan_frame[i], sizeof (plan64)), (d))
#else
#define PLAN_TYPE(i) (plan_frame[i].type)
#define PLAN_DIST(c, i) (plan_dist[c][i])
#define DISC_VISITS(i) (disc_count[i])
#define plan_get(d, i) (&plan_frame[i])
#endif

typedef struct sys_desc         /* PLANET_DESC                          */
{
    ph_u32 rand_seed;
    ph_u8 data_index;           /* the world type, | PLANET_SHIELDED,
                                 * or HIERARCHY_STARBASE, SA_MATRA     */
    ph_u8 NumPlanets;           /* moons (a planet), planets (the sun) */
    ph_i16 radius;              /* of the orbit                        */
    ph_i16 x, y;                /* location                            */
    struct sys_desc *prev;      /* pPrevDesc: the sun or the planet    */
} sys_desc;

typedef struct sys_info         /* SYSTEM_INFO and its PLANET_INFO      */
{
    ph_i16 AxialTilt;
    ph_u16 Tectonics;
    ph_u16 Weather;
    ph_u16 PlanetDensity;
    ph_u16 PlanetRadius;
    ph_u16 SurfaceGravity;
    ph_i16 SurfaceTemperature;
    ph_u16 RotationPeriod;
    ph_u16 AtmoDensity;
    ph_i16 LifeChance;
    ph_u16 PlanetToSunDist;
    const plan64 *plan;         /* PlanDataPtr                         */
#if defined (__CC65__) && defined (PLAN64_IO)
    plan64 plan_copy;           /* (it, from under the I/O)            */
#endif
    ph_u32 ScanSeed[NUM_SCAN_TYPES];
    ph_u32 ScanRetrieveMask[NUM_SCAN_TYPES];
    ph_u8 CurPt_x, CurPt_y;     /* the node being generated            */
    ph_u16 CurDensity;
    ph_u16 CurType;
    ph_u8 disc, disc_index;     /* DiscoveryString: DISC_*, its index  */
    ph_u8 StarSize;
    ph_u8 StarIntensity;
    ph_u16 StarEnergy;
} sys_info;

/* the node generators' "how many": whichNode (COUNT) ~0 */
#define SYS_COUNT 0xFF

typedef struct sys_funcs        /* GenerateFunctions (no NPCs yet)      */
{
    void (*planets) (void);
    void (*moons) (sys_desc *planet);
    void (*name) (sys_desc *world);
    void (*orbital) (sys_desc *world);
    ph_u8 (*minerals) (sys_desc *world, ph_u8 which);
    ph_u8 (*energy) (sys_desc *world, ph_u8 which);
    ph_u8 (*life) (sys_desc *world, ph_u8 which);
    void (*after) (sys_desc *world);    /* a conversation is over      */
} sys_funcs;

#define SYS_NPC_MAX 16          /* MAX_SHIPS_PER_SIDE + 2 (Orz: 14)    */

typedef struct sys_state        /* SOLARSYS_STATE                       */
{
    sys_desc sun;               /* SunDesc[0]                          */
    sys_desc planet[MAX_PLANETS];
    sys_desc moon[MAX_MOONS];
    sys_info info;              /* SysInfo                             */
    const sys_funcs *gen;       /* genFuncs                            */
    const star64 *star;         /* CurStarDescPtr                      */
    ph_u16 star_k;              /* its star_table index                */
    /* entering a world's orbit */
    ph_u32 retrieved[NUM_SCAN_TYPES];   /* GetPlanetInfo: nodes taken  */
    ph_u8 orbit;                /* LoadPlanet () was called            */
    ph_u8 comm;                 /* the conversation asked for, or 0xFF */
    ph_u8 resume;               /* where after () goes on: the system's */
    ph_u8 shown, shown_index;   /* a report shown at once (DISC_*)     */
    /* npc_built_ship_q: the ships of the conversation or the encounter
     * (CloneShipFragment): race, INFINITE_FLEET, crew, captain's name */
    ph_u8 npc_n;
    ph_u8 npc_race[SYS_NPC_MAX];
    ph_u8 npc_infinite[SYS_NPC_MAX];
    ph_u8 npc_crew[SYS_NPC_MAX];
    ph_u8 npc_name[SYS_NPC_MAX];
    /* the encounter (encount.c) */
    ph_u8 enc_group;            /* EncounterGroup                      */
    ph_s8 enc_race;             /* EncounterRace                       */
} sys_state;

extern sys_state g_sys;

#define SYS_NO_COMM 0xFF
/* g_uqm.comm_resume: after the conversation, this orbit again (UQM's
 * "fake load": Fwiffo's, main_orbit.c) */
#define SYS_RESUME_ORBIT 0xFF

/* --- the walk (solarsys.c) --------------------------------------------- */

/* star_table[k], and the RAINBOW_DEFINED stars before it; STARS64_CUR
 * (SOLARSYS: no star table): the current star's, g_uqm.star (k is
 * g_uqm.cur_star - 1) */
#ifdef STARS64_CUR
#define STAR_REC(k) (&g_uqm.star)
#define STAR_RAINBOW(k) (g_uqm.star_rainbow)
#else
#define STAR_REC(k) (&star_table[k])
#define STAR_RAINBOW(k) star_rainbow_before (k)
#endif

/* LoadSolarSys's generating part: star_table[k]'s planets */
void sys_load (ph_u16 k);
#if defined (__CC65__) && defined (PRG_ORBIT)
void spec_forget (void);            /* (sysspec64.c: its slot taken) */
#endif
/* GenerateMoons: the planet's moons (g_sys.moon) */
void sys_moons (sys_desc *planet);
/* (SS_FLIGHT, SOLARSYS: the orbit's parts are left out, the ORBIT
 * program's: from here, the nodes, and the generators' orbit hooks,
 * null) */
/* EnterPlanetOrbit's generating part (generateOrbital) with
 * g_sys.info cleared but for the nodes taken (g_sys.retrieved); then g_sys.orbit, or a conversation (g_sys.comm):
 * when it is over, sys_comm_over */
void sys_enter_orbit (sys_desc *world);
void sys_comm_over (sys_desc *world);
/* back in orbit after the conversation (the COMM program): all of
 * sys_enter_orbit but the generator's orbital (); then g_sys.resume and
 * the ships left, and sys_comm_over */
void sys_orbit_again (sys_desc *world);

/* --- what the generators use ------------------------------------------- */

ph_u32 TFB_SeedRandom (ph_u32 new_seed);

/* UQM's planet / moon tests (solarsys.c) */
#define worldIsPlanet(w) ((w)->prev == &g_sys.sun)
#define worldIsMoon(w) ((w)->prev != &g_sys.sun)
ph_u8 planetIndex (const sys_desc *world);
#define moonIndex(w) ((ph_u8) ((w) - g_sys.moon))
ph_u8 matchWorld (const sys_desc *world, ph_u8 planetI, ph_u8 moonI);

void FillOrbits (ph_u8 NumPlanets, sys_desc *pBaseDesc, ph_u8 TypesDefined);
ph_u32 DoPlanetaryAnalysis (sys_info *si, sys_desc *world);
ph_u32 GenerateMineralDeposits (ph_u8 *which);
ph_u32 GenerateLifeForms (ph_u8 *which);
void GenerateRandomLocation (void);
ph_u32 GenerateRandomNodes (ph_u8 scan, ph_u8 numNodes, ph_u8 type,
        ph_u8 *which);

/* gendefault.c */
void GenerateDefault_generatePlanets (void);
void GenerateDefault_generateMoons (sys_desc *planet);
void GenerateDefault_generateName (sys_desc *world);
void GenerateDefault_generateOrbital (sys_desc *world);
ph_u8 GenerateDefault_generateMinerals (sys_desc *world, ph_u8 which);
ph_u8 GenerateDefault_generateEnergy (sys_desc *world, ph_u8 which);
ph_u8 GenerateDefault_generateLife (sys_desc *world, ph_u8 which);
ph_u8 GenerateDefault_generateArtifact (ph_u8 which);
ph_u8 GenerateDefault_generateRuins (ph_u8 which);
void sys_after_none (sys_desc *world);
extern const sys_funcs generateDefaultFunctions;

/* the orbit is reached (LoadPlanet): g_sys.orbit, and the scan nodes
 * (GeneratePlanetSide) through sys_side_hook if the program set it
 * (ORBIT, the checks: game/side64.c's side_generate) */
void sys_load_planet (void);
extern void (*sys_side_hook) (sys_desc *world);
/* the nodes as the shared generators make them (CalcMineralDeposits,
 * CalcLifeForms, GenerateRandomNodes: node i in g_sys.info's CurPt_x ..
 * CurDensity, as generating "which" i leaves it), if set: side64.c
 * takes all of a scan's nodes in one pass instead of the generator
 * again for each */
extern void (*sys_node_hook) (ph_u8 i);
#define LoadPlanet() sys_load_planet ()
/* InitCommunication: asked for, the generator returns */
#define InitCommunication(c) (g_sys.comm = (c))
/* the lander's discovery report (LoadStringTable, SetAbsStringTableIndex) */
#define sys_disc(d, i) (g_sys.info.disc = (d), g_sys.info.disc_index = (i))
/* DoDiscoveryReport: shown at once */
#define DoDiscoveryReport() (g_sys.shown = g_sys.info.disc, \
        g_sys.shown_index = g_sys.info.disc_index)
/* CloneShipFragment (race, &GLOBAL (npc_built_ship_q), crew): the
 * captain named (NameCaptain: the random numbers), crew 0 the race's
 * (its fleet's crew_level, sys_crew_level) */
void CloneShipFragment (ph_u8 race, ph_u16 crew_level);
ph_u8 sys_crew_level (ph_u8 race);
#define npc_ships() (g_sys.npc_n)           /* GetHeadLink (npc_q)   */
#define npc_reinit() (g_sys.npc_n = 0)      /* ReinitQueue (npc_q)   */
/* the end of a conversation in the homeworlds' way: back to the
 * system unless aborted */
void sys_comm_end (void);
/* the IP groups (game/grp64.h): PutGroupInfo (GROUPS_RANDOM,
 * GROUP_SAVE_IP), GetGroupInfo (GROUPS_RANDOM, GROUP_LOAD_IP),
 * ReinitQueue (&GLOBAL (ip_group_q)); NotifyOthers (ipdisp.c:
 * game/grp64.c) */
ph_u8 GetGroupInfo (ph_u16 offset, ph_u8 which_group);
ph_u16 PutGroupInfo (ph_u16 offset, ph_u8 which_group);
extern ph_u8 grp_n;
#ifndef IPNL_ALL_CLEAR              /* (grp64.h too) */
#define IPNL_INTERCEPT_PLAYER 0
#define IPNL_ALL_CLEAR        0xFF
#endif
#ifdef SYS_NO_GROUPS
#define NotifyOthers(race, target) ((void) 0)
/* (the C64's generator oracle, tools/sysoracle/systest64.c: no room for
 * game/grp64.c; the groups change no world, make syscheck-nogrp) */
#define sys_groups_save() ((void) 0)
#define sys_groups_load() ((void) 0)
#define sys_groups_reinit() ((void) 0)
#else
void NotifyOthers (ph_u8 which_race, ph_u8 target_loc);
#define sys_groups_save() ((void) PutGroupInfo (0, 0xFF))
#define sys_groups_load() ((void) GetGroupInfo (0, 0))
#define sys_groups_reinit() (grp_n = 0)
#endif

/* gendef.c */
const sys_funcs *getGenerateFunctions (ph_u8 index);

/* UQM's byte macros (libs/compiler.h) */
#ifdef __CC65__
#define MAKE_DWORD(lo, hi) (((ph_u32) (ph_i16) (hi) << 16) | (ph_u16) (lo))
#else
/* the host's ph_u32 may be wider than UQM's DWORD */
#define MAKE_DWORD(lo, hi) ((((ph_u32) (ph_i16) (hi) << 16) | (ph_u16) (lo)) \
        & 0xFFFFFFFFuL)
#endif
#define LOWORD(x) ((ph_u16) (x))
#define LOBYTE(x) ((ph_u8) (x))
#define HIBYTE(x) ((ph_u8) ((ph_u16) (x) >> 8))
#define LONIBBLE(x) ((ph_u8) ((x) & 0x0F))
#define HINIBBLE(x) ((ph_u8) ((ph_u8) (x) >> 4))
#define MAKE_WORD(lo, hi) ((ph_u16) ((ph_u16) (ph_u8) (hi) << 8) | (ph_u8) (lo))
#define CalcFromBase(b, v) ((ph_u16) (b) + ((ph_u16) TFB_Random () % (v)))
#define CalcGravity(d, r) ((ph_u16) ((ph_u32) (d) * (r) / 100))
#define UNSCALE_RADIUS(r) ((r) >> 6)
#define SINE(a, m) ph_sine ((ph_u8) (a), (m))
#define COSINE(a, m) ph_cosine ((a), (m))
#define ARCTAN(x, y) ph_arctan ((x), (y))

#endif
