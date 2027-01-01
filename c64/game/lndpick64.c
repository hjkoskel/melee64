/*
 *  lndpick64.c - the special worlds' pickups on the surface (lander64.h
 *  lnd_pick_energy, lnd_pick_life): UQM's generators' pickupEnergy and
 *  pickupLife (planets/generate/gen*.c), chosen by the star
 *  (g_uqm.star_index: gendef.c's getGenerateFunctions) and the world
 *  (lnd_w.planet, moon: matchWorld).
 *
 *  Their reports (GenerateDefault_landerReport, its Cycle: the world's
 *  DiscoveryString, lnd_w.disc and disc_index) are queued (lnd.rep_*):
 *  COMM shows them after the landing (C64FULLUQMPORT.md §10).
 *  SetLanderTakeoff is lnd.in_transit; KillLanderCrewSeq takes the crew
 *  at once (UQM: one each 1/20 s).
 *
 *  Strict C89.
 */

#include "lander64.h"
#include "gstate64.h"
#include "data/stars64.h"
#include "data/finds64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

#define NUM_EVIL_ONES 32            /* genspa.c                        */

static ph_u8
at (ph_u8 planet, ph_u8 moon)
{
    return lnd_w.planet == planet && lnd_w.moon == moon;
}

static void
queue (void)
{
    if (lnd.rep_n < LND_REPORTS)
    {
        lnd.rep_disc[lnd.rep_n] = lnd_w.disc;
        lnd.rep_index[lnd.rep_n++] = lnd_w.disc_index;
    }
}

/* GenerateDefault_landerReport: given once */
static void
report (void)
{
    if (!lnd_w.disc)
        return;
    queue ();
    lnd_w.disc = 0;
}

/* GenerateDefault_landerReportCycle: the next one, until they wrap */
static void
report_cycle (void)
{
    if (!lnd_w.disc)
        return;
    queue ();
    if (++lnd_w.disc_index >= lnd_w.disc_n)
        lnd_w.disc = 0;
}

/* the report, SetLanderTakeoff */
static void
report_off (void)
{
    report ();
    lnd.in_transit = 1;
}

/* a game state bit field and its value, in a word: its first bit, its
 * width - 1 (<< 11), the value (<< 13: 0 or 1) */
#define F(n, v) ((ph_u16) ((n) | ((END_##n) - (n)) << 11 | (v) << 13))
#define P MATCH_PLANET

static void
set_fields (const ph_u16 *f, ph_u8 n)
{
    ph_u16 s;

    for (; n && *f; --n, ++f)       /* (0: the list's end) */
    {
        s = (ph_u16) (*f & 0x7FF);
        setGameState (s, (ph_u16) (s + (*f >> 11 & 3)), (ph_u8) (*f >> 13));
    }
}

/* the devices (energy nodes) the generators give: the star, the world;
 * TAKE: their report, the take-off, the states, the node taken; RUIN:
 * ruins with a device in them (gendru.c, genpku.c, gensup.c,
 * genwreck.c): the reports' cycle, and the first time (the first state
 * not set) the take-off and the states, the node left */
#define TAKE 0
#define RUIN 1
#define MAX_F 5
typedef struct device
{
    ph_u8 star, planet, moon, kind, sym;
    ph_u16 f[MAX_F];
} device;

static const device devices[] =
{
    { SOL_DEFINED, 2, 1, TAKE, LND_FIND_MOONBASE,
      { F (MOONBASE_DESTROYED, 1), F (MOONBASE_ON_SHIP, 1) } },
    { BURVIXESE_DEFINED, 0, 0, TAKE, LND_FIND_BURVIXCASTER,
      { F (BURVIXESE_BROADCASTERS, 1), F (BURV_BROADCASTERS_ON_SHIP, 1) } },
    { SUN_DEVICE_DEFINED, 0, P, TAKE, LND_FIND_SUNDEVICE,
      { F (SUN_DEVICE, 1), F (SUN_DEVICE_ON_SHIP, 1), F (MYCON_VISITS, 0) } },
    { EGG_CASE0_DEFINED, 0, P, TAKE, LND_FIND_EGGCASE,
      { F (EGG_CASE0_ON_SHIP, 1) } },
    { EGG_CASE1_DEFINED, 0, P, TAKE, LND_FIND_EGGCASE,
      { F (EGG_CASE1_ON_SHIP, 1) } },
    { EGG_CASE2_DEFINED, 0, P, TAKE, LND_FIND_EGGCASE,
      { F (EGG_CASE2_ON_SHIP, 1) } },
    { TAALO_PROTECTOR_DEFINED, 1, 2, TAKE, LND_FIND_TAALODEVICE,
      { F (TAALO_PROTECTOR, 1), F (TAALO_PROTECTOR_ON_SHIP, 1) } },
    { AQUA_HELIX_DEFINED, 0, P, TAKE, LND_FIND_AQUAHELIX,
      { F (HELIX_VISITS, 0), F (AQUA_HELIX, 1), F (AQUA_HELIX_ON_SHIP, 1),
        F (HELIX_UNPROTECTED, 1) } },
    { BOMB_DEFINED, 5, 1, TAKE, LND_FIND_UTWIGBOMB,
      { F (UTWIG_BOMB, 1), F (UTWIG_BOMB_ON_SHIP, 1), F (DRUUGE_MANNER, 1),
        F (DRUUGE_VISITS, 0), F (DRUUGE_HOME_VISITS, 0) } },
    { MAIDENS_DEFINED, 0, P, TAKE, LND_FIND_MAIDENS,
      { F (SHOFIXTI_MAIDENS, 1), F (MAIDENS_ON_SHIP, 1) } },
    { SPATHI_DEFINED, 0, 0, TAKE, LND_FIND_UMGAHCASTER,
      { F (UMGAH_BROADCASTERS, 1), F (UMGAH_BROADCASTERS_ON_SHIP, 1) } },
    { DRUUGE_DEFINED, 0, P, RUIN, LND_FIND_RUINS,
      { F (ROSY_SPHERE, 1), F (ROSY_SPHERE_ON_SHIP, 1) } },
    { PKUNK_DEFINED, 0, P, RUIN, LND_FIND_RUINS,
      { F (CLEAR_SPINDLE, 1), F (CLEAR_SPINDLE_ON_SHIP, 1) } },
    { SUPOX_DEFINED, 0, P, RUIN, LND_FIND_RUINS,
      { F (ULTRON_CONDITION, 1) } },
    { URQUAN_WRECK_DEFINED, 6, P, RUIN, LND_FIND_URQUANWRECK,
      { F (PORTAL_KEY, 1), F (PORTAL_KEY_ON_SHIP, 1) } },
};
#define N_DEVICES (sizeof devices / sizeof devices[0])

/* the standard ruins (the first planet's): a report cycle */
static const ph_u8 ruins[] =
{
    BURVIXESE_DEFINED, ILWRATH_DEFINED, TALKING_PET_DEFINED, YEHAT_DEFINED,
    ZOQFOT_DEFINED, ORZ_DEFINED, THRADD_DEFINED, UTWIG_DEFINED, VUX_DEFINED
};

ph_u8
lnd_pick_energy (ph_u8 k)
{
    ph_u8 i, star = g_uqm.star_index;
    const device *d;
    ph_u32 bit;
    ph_u16 s;

    for (i = 0, d = devices; i < N_DEVICES; ++i, ++d)
    {
        if (d->star != star || !at (d->planet, d->moon))
            continue;
        if (d->kind == TAKE)
            report ();
        else
        {
            report_cycle ();
            s = (ph_u16) (d->f[0] & 0x7FF);
            if (getGameState (s, (ph_u16) (s + (d->f[0] >> 11 & 3))))
                return 0;
        }
        lnd.in_transit = 1;
        set_fields (d->f, MAX_F);
        return (ph_u8) (d->kind == TAKE);
    }
    if (at (0, P))
        for (i = 0; i < sizeof ruins; ++i)
            if (ruins[i] == star)
            {
                report_cycle ();
                return 0;
            }
    if (star == SOL_DEFINED && at (8, P))
    {
        /* Fwiffo's fragments: KillLanderCrewSeq (8) */
        for (i = 0; i < 8 && lnd.crew; ++i)
            lnd_crew_hurt (LANDER_INJURED);
        if (!lnd.crew)
            return 0;
        SET_GAME_STATE (FOUND_PLUTO_SPATHI, 1);
        report_off ();
    }
    else if (star == ANDROSYNTH_DEFINED && at (1, P))
    {
        /* each ruin once: its bit 16 up */
        bit = (ph_u32) 1 << (LND_NUM (&lnd_w.node[k]) + 16);
        if (lnd.taken[ENERGY_SCAN] & bit)
            return 0;
        lnd.taken[ENERGY_SCAN] |= bit;
        SET_GAME_STATE (PLANETARY_CHANGE, 1);
        report_cycle ();
    }
    else if (star == SHIP_VAULT_DEFINED && at (0, 0))
    {
        if (GET_GAME_STATE (SHIP_VAULT_UNLOCKED))
            report_cycle ();
        else if (GET_GAME_STATE (SYREEN_SHUTTLE_ON_SHIP))
        {
            report_cycle ();
            lnd.in_transit = 1;
            SET_GAME_STATE (SHIP_VAULT_UNLOCKED, 1);
            SET_GAME_STATE (SYREEN_SHUTTLE_ON_SHIP, 0);
            SET_GAME_STATE (SYREEN_HOME_VISITS, 0);
        }
        else
        {
            report ();
            SET_GAME_STATE (KNOW_SYREEN_VAULT, 1);
        }
    }
    return 0;
}

/* the world's symbol for its energy nodes (lnddraw64.c ld_begin): UQM's
 * picture, the generator's PlanetSideFrame[1] (the C64: the start's
 * code, prg.cfg ENTCODE) */
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma code-name (push, "ENTCODE")
#endif
ph_u8
lnd_find_sym (void)
{
    ph_u8 i, star = g_uqm.star_index;
    const device *d;

    for (i = 0, d = devices; i < N_DEVICES; ++i, ++d)
        if (d->star == star && at (d->planet, d->moon))
            return d->sym;
    if (star == SOL_DEFINED && at (8, P))
        return LND_FIND_FWIFFO;
    if (star == SHIP_VAULT_DEFINED && at (0, 0))
        return LND_FIND_SYREENVAULT;
    if (star == ANDROSYNTH_DEFINED && at (1, P))
        return LND_FIND_RUINS;
    if (at (0, P))
        for (i = 0; i < sizeof ruins; ++i)
            if (ruins[i] == star)
                return LND_FIND_RUINS;
    return LND_FIND_OTHER;
}
#if defined (__CC65__) && defined (PRG_LANDER)
#pragma code-name (pop)
#endif

ph_u8
lnd_pick_life (ph_u8 k)
{
    ph_u32 b;
    ph_u8 n;

    if (!at (0, MATCH_PLANET))
        return 1;
    if (g_uqm.star_index == SPATHI_DEFINED)
    {
        /* the Evil Ones */
        SET_GAME_STATE (SPATHI_CREATURES_EXAMINED, 1);
        for (n = 0, b = lnd.taken[BIOLOGICAL_SCAN]; b; b >>= 1)
            n += (ph_u8) (b & 1);
        if (n + 1 == NUM_EVIL_ONES)
            SET_GAME_STATE (SPATHI_CREATURES_ELIMINATED, 1);
    }
    else if (g_uqm.star_index == VUX_BEAST_DEFINED
            && LND_NUM (&lnd_w.node[k]) == 0)
    {
        /* Zex's beauty */
        report_off ();
        SET_GAME_STATE (VUX_BEAST, 1);
        SET_GAME_STATE (VUX_BEAST_ON_SHIP, 1);
    }
    return 1;
}
