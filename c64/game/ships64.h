/*
 *  ships64.h - MELEE64 ship table.
 *
 *  One row per playable ship.  Every number is taken from the race's
 *  source file under ../uqm/src/uqm/ships/<race>/<race>.c (#defines
 *  MAX_CREW, MAX_ENERGY, ENERGY_REGENERATION, ENERGY_WAIT, MAX_THRUST,
 *  THRUST_INCREMENT, TURN_WAIT, THRUST_WAIT, WEAPON_WAIT, SPECIAL_WAIT,
 *  WEAPON/SPECIAL_ENERGY_COST, SHIP_MASS, Super Melee cost, and the
 *  weapon's speed/life/damage/hits/offset).  Distances and speeds are in
 *  UQM world units (1 UQM display pixel = 4 world units).
 *
 *  All 25 SuperMelee races.  Each one's weapon and special are race
 *  code (game/races/, the hooks in race64.h), which the C64 loads from
 *  disk into a code slot when the ship enters (melee64port.md section
 *  11).  The weapon columns describe the main projectile, for the
 *  computer player's reach and the race code.
 *
 *  Strict C89.
 */

#ifndef SHIPS64_H
#define SHIPS64_H

/* b64_ship_desc.flags: generic physics the engine applies */
#define DF_INERTIALESS 0x01   /* UQM arilou_preprocess: full speed while
                               * thrusting, else stopped; no gravity
                               * (battle64.c b64_inertialess) */

typedef struct b64_ship_desc
{
    const char   *name;
    unsigned char cost;           /* Super Melee cost                 */
    unsigned char max_crew;
    unsigned char max_energy;
    signed char   energy_regen;
    unsigned char energy_wait;
    unsigned char max_thrust;
    unsigned char thrust_inc;
    unsigned char turn_wait;
    unsigned char thrust_wait;
    unsigned char weapon_wait;
    unsigned char special_wait;
    unsigned char weapon_cost;
    unsigned char special_cost;
    unsigned char mass;

    /* main weapon (race code and the AI's reach) */
    unsigned char w_speed;        /* world units / frame             */
    unsigned char w_life;         /* frames                          */
    unsigned char w_damage;
    unsigned char w_hits;
    unsigned char w_offset;       /* spawn offset, UQM display px    */
    unsigned char w_track;        /* homing turn wait (0 = none)     */
    unsigned char w_range;        /* reach for the AI, UQM display px
                                   * (0: speed * life / 4)           */
    unsigned char flags;          /* DF_*                            */
} b64_ship_desc;

#define B64_NUM_SHIPS 25        /* SuperMelee's                    */
#define B64_FLAGSHIP  25        /* the campaign's flagship, its build
                                 * from b64_sis (races/flagship.c)   */
#define B64_SAMATRA   26        /* the Sa-Matra (races/samatra.c),
                                 * the campaign's last battle        */
#define B64_NUM_TYPES 27        /* the table's rows                */
/* the rows a program keeps (b64_ship_get, r64_short_names): SuperMelee's
 * MELEE program never names the Sa-Matra, and MELEE64's disks are full */
#ifdef PRG_MELEE
#define B64_ROWS      B64_SAMATRA
#else
#define B64_ROWS      B64_NUM_TYPES
#endif

const b64_ship_desc *b64_ship_get (int index);
int b64_ship_count (void);

#endif /* SHIPS64_H */
