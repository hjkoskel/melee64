/*
 *  test_save.c - saved games (game/save64.c, C64FULLUQMPORT.md §7.14) on
 *  the host:
 *
 *    test_save [n]           n fuzzed games (default 1000): every field
 *                            random, written in the C64's format, read
 *                            back, written again: the same state, the
 *                            same bytes; packed (sv_zpack) and back; the
 *                            header's check finds a flipped bit, a wrong
 *                            magic, version or program.  Then real games
 *                            (a new game, days passed) the same way (the
 *                            largest packed: its blocks), and their slot
 *                            list records; the packing's edges.
 *    test_save --offsets svoff.s
 *                            the format's offsets against cc65's layout
 *                            (tools/svoff.c compiled with cc65 -S)
 *    test_save -w SCENARIO save.prg index.prg
 *                            a saved game for the C64's checks
 *                            (tools/vicesave.py), and a slot list with
 *                            it in slot 0.  SCENARIO: hyper (hyperspace
 *                            next to Sol, devices, cargo, escorts)
 *    test_save --check save.prg
 *                            is it a good save; its summary
 *
 *  C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/save64.h"
#include "game/worlds64.h"
#include "game/res64.h"
#include "game/hyper64.h"
#include "data/fleet64.h"
#include "data/stars64.h"

res_state g_res;

static ph_u32 seed = 0x2468ACE1uL;
static int bad;

static ph_u32 rnd (void)
{
    seed ^= (seed << 13) & 0xFFFFFFFFuL;
    seed ^= seed >> 17;
    seed ^= (seed << 5) & 0xFFFFFFFFuL;
    return seed;
}

static void fail (const char *what, long i)
{
    if (bad++ < 20)
        printf ("test_save: game %ld: %s\n", i, what);
}

static uqm_game g1, g2;
static ph_u8 a[SV_GAME_SIZE], b[SV_GAME_SIZE], h[SV_HDR];
static ph_u8 file[2 + SV_FILE_MAX + WL_GROW];
static ph_u16 packed_max, lists;

/* a worlds' list of random entries (game/worlds64.h), at most room
 * bytes */
static ph_u16 rand_list (ph_u8 *l, ph_u16 room)
{
    ph_u16 n = 0, want = (ph_u16) (rnd () % (room + 1u));
    ph_u8 k[2], e[WL_ENTRY], s;
    ph_u32 m[WL_SCANS];
    int j;

    for (;;)
    {
        wl_key (k, (ph_u16) (1 + rnd () % 502), (ph_u8) (1 + rnd () % 16),
                (ph_u8) (1 + rnd () % 8));
        for (j = 0; j < WL_SCANS; ++j)
            m[j] = rnd () % 3 ? 0 : (rnd () | 1) << (rnd () % 32);
        if ((s = wl_make (e, k, m)) == 0)
            continue;
        if (n + s > want)
            return n;
        memcpy (l + n, e, s);
        n = (ph_u16) (n + s);
    }
}

/* the block packed and unpacked: the same; the file read (sv_load) the
 * same; its stored size */
static ph_u16 pack_trip (const ph_u8 *blk, ph_u8 prg, long i)
{
    static ph_u8 c[SV_GAME_SIZE];
    ph_u16 n = sv_zpack (blk, file + SV_HDR);

    if (n > SV_GAME_SIZE)
        fail ("packed: over the block's size", i);
    if (!sv_zunpack (file + SV_HDR, n, c) || memcmp (blk, c, SV_GAME_SIZE))
        fail ("packed and unpacked: other bytes", i);
    sv_header (file, prg, blk, n);
    /* the worlds' list after it: none, or random ones */
    {
        static ph_u8 l[SV_FILE_MAX];
        ph_u8 *t = file + SV_HDR + n, *got;
        ph_u16 ln = rnd () % 4 ? rand_list (l, SV_LIST_ROOM (n)) : 0, k;

        memcpy (t + SV_LIST_HDR, l, ln);
        sv_list_header (t, l, ln);
        if (!wl_check (l, ln))
            fail ("wl_check: a good list refused", i);
        memset (c, 0xA5, sizeof c);
        if (sv_load (file, c) != SV_OK || memcmp (blk, c, SV_GAME_SIZE))
            fail ("sv_load: not the game", i);
        got = sv_list (file, &k);
        if (!got || k != ln || memcmp (got, l, ln))
            fail ("sv_list: not the list", i);
        lists += ln != 0;
        if (ln)
        {
            /* a byte of the list changed: refused */
            k = (ph_u16) (rnd () % ln);
            t[SV_LIST_HDR + k] ^= (ph_u8) (1 << (rnd () & 7));
            if (sv_load (file, c) == SV_OK)
                fail ("a damaged list taken", i);
            memcpy (t + SV_LIST_HDR, l, ln);
        }
        /* its size over the room */
        k = (ph_u16) (SV_LIST_ROOM (n) + 1);
        t[0] = (ph_u8) k;
        t[1] = (ph_u8) (k >> 8);
        if (sv_load (file, c) == SV_OK)
            fail ("a list over the room taken", i);
        sv_list_header (t, l, ln);
    }
    if (n < SV_GAME_SIZE && n > 0)
    {
        /* one stored byte changed: refused */
        file[SV_HDR + n / 2] ^= 0x10;
        if (sv_load (file, c) == SV_OK)
            fail ("a damaged packed block taken", i);
        file[SV_HDR + n / 2] ^= 0x10;
    }
    return n;
}

/* the packing's edges: all zero, runs at 255 and over, single zeros,
 * no zeros (as it is), the size limit */
/* the names' ends zero, as every good block has them (sv_check) */
static void names_end (ph_u8 *blk)
{
    blk[SV_SHIP_NAME + SIS_NAME_SIZE - 1] = 0;
    blk[SV_CAPTAIN_NAME + SIS_NAME_SIZE - 1] = 0;
}

static void pack_edges (void)
{
    static ph_u8 blk[SV_GAME_SIZE];
    ph_u16 i, n;

    memset (blk, 0, sizeof blk);
    n = pack_trip (blk, PRG_ID_HYPER, -1);
    if (n != 2 * ((SV_GAME_SIZE + 254) / 255))
        fail ("all zero: not runs of 255", -1);
    for (i = 0; i < SV_GAME_SIZE; ++i)
        blk[i] = (ph_u8) (i % 511 == 0 || i % 256 == 7 ? 9 : 0);
    names_end (blk);
    pack_trip (blk, PRG_ID_HYPER, -2);
    for (i = 0; i < SV_GAME_SIZE; ++i)
        blk[i] = (ph_u8) (i & 1 ? 0 : i | 1);
    names_end (blk);
    if (pack_trip (blk, PRG_ID_HYPER, -3) != SV_GAME_SIZE)
        fail ("single zeros: not as it is", -3);
    for (i = 0; i < SV_GAME_SIZE; ++i)
        blk[i] = (ph_u8) (i | 1);
    names_end (blk);
    if (pack_trip (blk, PRG_ID_HYPER, -4) != SV_GAME_SIZE)
        fail ("no zeros: not as it is", -4);
    /* the limit: packed one byte short of the block, and at it (the
     * names' two single zeros cost a byte each) */
    for (i = 0; i < SV_GAME_SIZE; ++i)
        blk[i] = (ph_u8) (i | 1);
    names_end (blk);
    blk[0] = blk[1] = blk[2] = blk[3] = 0;
    blk[4] = 0;                     /* 5 zeros: 2 bytes */
    if (pack_trip (blk, PRG_ID_HYPER, -5) != SV_GAME_SIZE - 1)
        fail ("five zeros: not one byte less", -5);
    blk[4] = 5;                     /* 4 zeros: 2 bytes, no smaller */
    if (pack_trip (blk, PRG_ID_HYPER, -6) != SV_GAME_SIZE)
        fail ("four zeros: not as it is", -6);
    /* a zero run of length 0, and one past the block: refused */
    file[SV_HDR] = 0;
    file[SV_HDR + 1] = 0;
    if (sv_zunpack (file + SV_HDR, 2, blk))
        fail ("a run of 0 taken", -7);
    for (i = 0; i < 20; ++i)
    {
        file[SV_HDR + 2 * i] = 0;
        file[SV_HDR + 2 * i + 1] = 255;
    }
    if (sv_zunpack (file + SV_HDR, 40, blk))
        fail ("runs past the block taken", -8);
}

/* lists not well formed: refused (wl_check) */
static void list_edges (void)
{
    static const ph_u8 good[] = { 1, 0, 1, 1, 0, 0, 0,
                                  2, 0x22, 6, 0, 1, 0, 0, 0, 0, 0, 8 };
    ph_u8 l[sizeof good];
    ph_u16 n;

    if (!wl_check (good, sizeof good) || !wl_check (good, 0))
        fail ("wl_check: a good list refused", -10);
    for (n = 1; n < sizeof good; ++n)
        if (n != 7 && wl_check (good, n))
            fail ("wl_check: a cut list taken", -11);
    memcpy (l, good, sizeof l);
    l[2] = 0;                       /* no mask */
    if (wl_check (l, 3) || wl_check (l, sizeof l))
        fail ("wl_check: an entry with no mask taken", -12);
    memcpy (l, good, sizeof l);
    l[2] = 0x09;                    /* another bit */
    if (wl_check (l, sizeof l))
        fail ("wl_check: byte 2's other bits taken", -13);
    memcpy (l, good, sizeof l);
    l[3] = 0;                       /* a mask of 0 */
    if (wl_check (l, sizeof l))
        fail ("wl_check: a mask of 0 taken", -14);
}

/* g1 to the format and back: the same; its header checked */
static void round_trip (long i)
{
    ph_u16 k;
    ph_u8 m;

    sv_pack (&g1, a);
    sv_unpack (&g2, a);
    if (memcmp (&g1, &g2, sizeof g1))
        fail ("read back: another state", i);
    sv_pack (&g2, b);
    if (memcmp (a, b, sizeof a))
        fail ("written again: other bytes", i);
    k = pack_trip (a, PRG_ID_HYPER, i);
    if (k > packed_max && i >= 0 && g1.seed == g_uqm.seed)
        packed_max = k;
    sv_header (h, PRG_ID_HYPER, a, SV_GAME_SIZE);
    if (sv_check (h, a) != SV_OK)
        fail ("a good save refused", i);
    /* a bit flipped anywhere: found */
    k = (ph_u16) (rnd () % SV_GAME_SIZE);
    m = (ph_u8) (1u << (rnd () & 7));
    a[k] ^= m;
    if (sv_check (h, a) != SV_BAD_SUM)
        fail ("a flipped bit not found", i);
    a[k] ^= m;
    h[SVH_MAGIC1] ^= 1;
    if (sv_check (h, a) != SV_BAD_MAGIC)
        fail ("a wrong magic not found", i);
    h[SVH_MAGIC1] ^= 1;
    ++h[SVH_VERSION];
    if (sv_check (h, a) != SV_BAD_VERSION)
        fail ("a wrong version not found", i);
    --h[SVH_VERSION];
    h[SVH_PRG] = PRG_ID_BATTLE;
    if (sv_check (h, a) != SV_BAD_PRG)
        fail ("a wrong program not found", i);
    h[SVH_PRG] = PRG_ID_HYPER;
}

static int fuzz (long n)
{
    long i;
    ph_u8 rec[SV_REC];
    static const ph_u8 prgs[3] = { PRG_ID_SOLARSYS, PRG_ID_COMM,
            PRG_ID_HYPER };

    for (i = 0; i < n; ++i)
    {
        sv_fuzz (&g1, rnd);
        round_trip (i);
    }
    /* real games */
    for (i = 0; i < 40; ++i)
    {
        uqm_new_game ();
        g_uqm.seed = rnd ();
        MoveGameClockDays ((ph_u16) (rnd () % 1500));
        g_uqm.res_units = rnd () % 100000uL;
        strcpy (g_uqm.star_name, "Sol");    /* (HYPER's uqm_set_star) */
        g1 = g_uqm;
        round_trip (n + i);
        sv_record (rec, prgs[i % 3]);
        if (rec[SVR_USED] != 1 || rec[SVR_DAY] != g_uqm.day_index
                || rec[SVR_MONTH] != g_uqm.month_index
                || (rec[SVR_YEAR] | rec[SVR_YEAR + 1] << 8)
                    != g_uqm.year_index
                || ((ph_u32) rec[SVR_RU] | (ph_u32) rec[SVR_RU + 1] << 8
                    | (ph_u32) rec[SVR_RU + 2] << 16
                    | (ph_u32) rec[SVR_RU + 3] << 24) != g_uqm.res_units)
            fail ("the slot list's record", n + i);
        if (rec[SVR_WHERE] != (i % 3 == 0 ? SV_AT_SYSTEM
                : i % 3 == 1 ? SV_AT_STARBASE : SV_AT_HYPER))
            fail ("the record's place", n + i);
        if (i % 3 == 0 && strcmp ((char *) rec + SVR_NAME, "Sol"))
            fail ("the record's star", n + i);
    }
    pack_edges ();
    list_edges ();
    printf ("test_save: %ld fuzzed games, 40 real ones (packed: at most %u"
            " bytes, %u blocks), %u with worlds; %d failures\n", n,
            (unsigned) packed_max,
            (unsigned) ((2 + SV_HDR + SV_LIST_HDR + packed_max + 253) / 254),
            (unsigned) lists, bad);
    return bad != 0;
}

/* the .s's .word values, in order */
static int offsets (const char *path)
{
    FILE *f = fopen (path, "r");
    char line[200], *p;
    static ph_u16 want[SV_MAX_FIELDS + 8];
    ph_u16 n_want, n = 0;
    unsigned v;

    if (!f)
    {
        perror (path);
        return 1;
    }
    n_want = sv_offsets (want);
    while (fgets (line, sizeof line, f))
    {
        p = strstr (line, ".word");
        if (!p)
            continue;
        if (sscanf (p + 5, " $%x", &v) != 1)
            continue;
        if (n < n_want && want[n] != v)
            printf ("test_save: offset %u: cc65 %u, the format %u\n", n, v,
                    want[n]), ++bad;
        ++n;
    }
    fclose (f);
    if (n != n_want)
        printf ("test_save: cc65 %u values, the format %u\n", n, n_want),
            ++bad;
    printf ("test_save: %u offsets and sizes against cc65's: %d differ\n",
            n_want, bad);
    return bad != 0;
}

static void put_file (const char *path, const ph_u8 *p, size_t n)
{
    FILE *f = fopen (path, "wb");

    if (!f || fwrite (p, 1, n, f) != n)
    {
        perror (path);
        exit (1);
    }
    fclose (f);
}

/* hyperspace next to Sol, as the flagship appears out of the system */
static void scenario_hyper (void)
{
    uqm_new_game ();
    g_uqm.activity = IN_HYPERSPACE;
    g_uqm.log_x = UNIVERSE_TO_LOGX (SOL_X + 40);
    g_uqm.log_y = UNIVERSE_TO_LOGY (SOL_Y + 30);
    g_uqm.cur_star = CUR_NONE;
    g_uqm.hyper_entry = HYPER_APPEAR;
    g_uqm.ship_facing = 1;
    g_uqm.comm = COMM_MENU;
    g_uqm.fuel = 40 * FUEL_TANK_SCALE;
    g_uqm.res_units = 4321;
    g_uqm.elements[0] = 12;
    g_uqm.elements[3] = 7;
    g_uqm.elements[7] = 2;
    g_uqm.element_mass = 21;
    g_uqm.bio_mass = 9;
    SET_GAME_STATE (PORTAL_SPAWNER_ON_SHIP, 1);
    SET_GAME_STATE (TALKING_PET_ON_SHIP, 1);
    SET_GAME_STATE (UMGAH_BROADCASTERS_ON_SHIP, 1);
    SET_GAME_STATE (SUN_DEVICE_ON_SHIP, 1);
    SET_GAME_STATE (ROSY_SPHERE_ON_SHIP, 1);
    SET_GAME_STATE (ULTRON_CONDITION, 1);
    SET_GAME_STATE (ARTIFACT_2_ON_SHIP, 1);
    if (g_uqm.n_escorts < 2)
    {
        esc_set (g_uqm.n_escorts, SPATHI_SHIP, 10, 6);
        ++g_uqm.n_escorts;
    }
}

/* the scenario's worlds' list (game/worlds64.h), the oldest first */
static ph_u8 sc_list[SV_FILE_MAX];
static ph_u16 sc_n;

/* the lander's nodes taken on a world: one more in the list */
static void land (ph_u16 star, ph_u8 planet, ph_u8 orbit, ph_u32 minerals,
        ph_u32 energy, ph_u32 life)
{
    ph_u8 k[2];
    ph_u32 m[WL_SCANS];

    m[0] = minerals;
    m[1] = energy;
    m[2] = life;
    wl_key (k, star, planet, orbit);
    sc_n = (ph_u16) (sc_n + wl_make (sc_list + sc_n, k, m));
}

/* twenty worlds landed on, more than the RAM's list keeps (a load puts
 * the newest in it: tools/vicesave.py) */
static void hyper_worlds (void)
{
    ph_u16 i;

    for (i = 0; i < 20; ++i)
        land ((ph_u16) (1 + i * 25), (ph_u8) (1 + i % 7), (ph_u8) (1 + i % 3),
                (ph_u32) 0x11 << (i % 8), i % 5 ? 0 : 1uL << i,
                i % 3 ? 0 : 3uL << (31 - i));
}

/* the Sa-Matra's system (tools/vicesam.py), the Chmmr's bomb aboard:
 * its fifth planet, whose moon it is (sysspec64.c sam_moons) */
static void scenario_samatra (void)
{
    ph_u16 i;

    scenario_hyper ();
    for (i = 0; star_table[i].index != SAMATRA_DEFINED; ++i)
        ;
    g_uqm.cur_star = (ph_u16) (i + 1);
    uqm_set_star (g_uqm.cur_star);
    g_uqm.activity = IN_INTERPLANETARY;
    g_uqm.ip_planet = 5;
    g_uqm.in_orbit = 0;
    SET_GAME_STATE (CHMMR_BOMB_STATE, 3);
}

/* Sol's system, at its edge, as the flagship comes in from hyperspace
 * (tools/vicegev.py) */
static void scenario_sol (void)
{
    ph_u16 i;

    scenario_hyper ();
    for (i = 0; star_table[i].index != SOL_DEFINED; ++i)
        ;
    g_uqm.cur_star = (ph_u16) (i + 1);
    uqm_set_star (g_uqm.cur_star);
    g_uqm.activity = IN_INTERPLANETARY;
    g_uqm.ip_planet = 0;
    g_uqm.in_orbit = 0;
    /* worlds landed on: Mercury's minerals, the Moon's (Earth's second
     * moon, after the starbase), Mars's, Pluto's energy node */
    land (g_uqm.cur_star, 1, 1, 0x0000002DuL, 0, 0);
    land (g_uqm.cur_star, 3, 3, 0x00000011uL, 0, 0);
    land (g_uqm.cur_star, 4, 1, 0x00000100uL, 0, 0);
    land (g_uqm.cur_star, 9, 1, 0, 1, 0);
}

static int write_scenario (const char *what, const char *save,
        const char *index)
{
    static ph_u8 ix[SV_INDEX];
    ph_u8 prg = PRG_ID_HYPER;
    ph_u16 n;

    if (!strcmp (what, "samatra"))
    {
        scenario_samatra ();
        prg = PRG_ID_SOLARSYS;
    }
    else if (!strcmp (what, "sol"))
    {
        scenario_sol ();
        prg = PRG_ID_SOLARSYS;
    }
    else if (!strcmp (what, "hyper"))
    {
        scenario_hyper ();
        hyper_worlds ();
    }
    else
    {
        fprintf (stderr, "test_save: no scenario %s\n", what);
        return 1;
    }
    file[0] = 0x00;
    file[1] = 0xE0;
    sv_pack (&g_uqm, a);
    n = sv_zpack (a, file + 2 + SV_HDR);
    sv_header (file + 2, prg, a, n);
    /* the worlds */
    memcpy (file + 2 + SV_HDR + n + SV_LIST_HDR, sc_list, sc_n);
    sv_list_header (file + 2 + SV_HDR + n, sc_list, sc_n);
    n = (ph_u16) (n + SV_LIST_HDR + sc_n);
    put_file (save, file, (size_t) (2 + SV_HDR + n));
    memset (ix, 0, sizeof ix);
    ix[0] = 0x00;
    ix[1] = 0xE0;
    ix[2] = 0x55;
    ix[3] = 0x49;
    ix[4] = SV_VERSION;
    sv_record (ix + 2 + SV_INDEX_HDR, prg);
    put_file (index, ix, sizeof ix);
    printf ("test_save: %s: %s (%u bytes), %s\n", what, save,
            (unsigned) (2 + SV_HDR + n), index);
    return 0;
}

static int check_file (const char *path)
{
    FILE *f = fopen (path, "rb");
    size_t n;
    ph_u8 r;
    ph_u16 s, ln, worlds = 0, k;
    const ph_u8 *l;

    if (!f)
    {
        perror (path);
        return 1;
    }
    n = fread (file, 1, sizeof file, f);
    fclose (f);
    s = (ph_u16) (file[2 + SVH_SIZE] | file[2 + SVH_SIZE + 1] << 8);
    ln = 0;
    if (n >= 2u + SV_HDR + SV_LIST_HDR + s && s <= SV_GAME_SIZE)
        ln = (ph_u16) (file[2 + SV_HDR + s] | file[3 + SV_HDR + s] << 8);
    if (n > SV_FILE_MAX || n < 2u + SV_HDR + SV_LIST_HDR + s
            || s > SV_GAME_SIZE
            || n != 2u + SV_HDR + SV_LIST_HDR + s + ln)
    {
        printf ("test_save: %s: %lu bytes, not its header's\n", path,
                (unsigned long) n);
        return 1;
    }
    r = sv_load (file + 2, a);
    sv_unpack (&g_uqm, a);
    if (r == SV_OK && (l = sv_list (file + 2, &ln)) != 0)
        for (k = 0; k < ln; k = (ph_u16) (k + wl_size (l + k)))
            ++worlds;
    printf ("test_save: %s: %s; %u.%u.%u, program %u, RU %lu, fuel %lu, "
            "crew %u, %u worlds\n", path, r == SV_OK ? "good" : "BAD",
            g_uqm.day_index, g_uqm.month_index, g_uqm.year_index,
            file[2 + SVH_PRG], (unsigned long) g_uqm.res_units,
            (unsigned long) g_uqm.fuel, g_uqm.crew_enlisted,
            (unsigned) worlds);
    return r != SV_OK;
}

int main (int argc, char **argv)
{
    if (argc == 3 && !strcmp (argv[1], "--offsets"))
        return offsets (argv[2]);
    if (argc == 5 && !strcmp (argv[1], "-w"))
        return write_scenario (argv[2], argv[3], argv[4]);
    if (argc == 3 && !strcmp (argv[1], "--check"))
        return check_file (argv[2]);
    return fuzz (argc > 1 ? atol (argv[1]) : 1000);
}
