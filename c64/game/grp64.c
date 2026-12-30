/*
 *  grp64.c - the battle groups' store (grp64.h): grpinfo.c's
 *  GetGroupInfo, PutGroupInfo, FlushGroupInfo on the pool in the shared
 *  state, as UQM does them on its state files, statement for statement
 *  where the random numbers are drawn (CloneShipFragment names a
 *  captain) and where the defined file grows (its offsets are game
 *  states).  The solar system oracle (tools/sysoracle) holds it to UQM's.
 *
 *  UQM's file positions the port has no need of are left out: a group
 *  is found by its number; a group that left the system (GroupOffset 0)
 *  is GF_GONE.
 *
 *  Strict C89.
 */

#include <string.h>

#include "grp64.h"

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (push, "SSBSS")    /* ($CB00, prg.cfg) */
#endif
ph_u8 grp_b[GRP_FIELDS][MAX_BATTLE_GROUPS];
ph_u8 grp_race[MAX_BATTLE_GROUPS];
ph_u8 grp_n;
#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma bss-name (pop)
#endif

ph_u16 grp_pool_max;
ph_u8 grp_pool_lost;

/* the defined file's records (grpinfo.c): a header, a group's two bytes
 * and each ship (its race and SHIP_FRAGMENT's 16) */
#define FILE_HEADER 268
#define FILE_GROUP  2
#define FILE_SHIP   17

#define POOL g_uqm.grp_pool

/* --- the pool -------------------------------------------------------- */

/* where the list starts (after the headers) */
static ph_u8 *
list_at (void)
{
    return POOL + g_uqm.grp_used - g_uqm.grp_list_n * GRP_LIST_SIZE;
}

/* a group record's length */
static ph_u8
rec_len (const ph_u8 *r)
{
    ph_u8 n = (ph_u8) (r[1] & GF_SHIPS);

    return (ph_u8) (2 + (r[1] & GF_WIDE ? n : (n + 1) >> 1)
            + (r[1] & GF_CREW ? n : 0));
}

/* the header of offset, or 0 */
ph_u8 *
grp_header (ph_u16 offset)
{
    ph_u8 *h = POOL, *end = list_at ();
    ph_u8 g;

    while (h < end)
    {
        if ((ph_u16) (h[0] | h[1] << 8) == offset)
            return h;
        for (g = h[2], h += 4; g; --g)
            h += rec_len (h);
    }
    return 0;
}

/* group which (1..) of header h, or 0 */
ph_u8 *
grp_group (ph_u8 *h, ph_u8 which)
{
    ph_u8 *r;

    if (!which || which > h[2])
        return 0;
    for (r = h + 4; --which; )
        r += rec_len (r);
    return r;
}

/* the pool's bytes from at on moved by delta (the rest after it, the
 * list too); 0: no room */
static ph_u8
pool_move (ph_u8 *at, ph_i16 delta)
{
    ph_u16 tail = (ph_u16) (POOL + g_uqm.grp_used - at);

    if (delta > 0 && g_uqm.grp_used + delta > GRP_POOL)
    {
        ++grp_pool_lost;
        return 0;
    }
    memmove (at + delta, at, tail);
    g_uqm.grp_used = (ph_u16) (g_uqm.grp_used + delta);
    if (g_uqm.grp_used > grp_pool_max)
        grp_pool_max = g_uqm.grp_used;
    return 1;
}

/* the list (the file's group 0, or ip_group_q parked) dropped */
static void
list_drop (void)
{
    g_uqm.grp_used = (ph_u16) (list_at () - POOL);
    g_uqm.grp_list_n = 0;
    g_uqm.grp_list = 0;
}

/* InitGroupInfo (FALSE): the random file's header emptied, its star
 * none (the list goes with it); ORBIT: unused (C64FULLUQMPORT.md
 * section 5.6) */
#if !(defined (__CC65__) && defined (PRG_ORBIT))
void
grp_random_wipe (void)
{
    ph_u8 *h = grp_header (GROUPS_RANDOM), *r = h + 4;
    ph_u8 g;

    list_drop ();
    for (g = h[2]; g; --g)
        r += rec_len (r);
    memmove (h + 4, r, (ph_u16) (POOL + g_uqm.grp_used - r));
    g_uqm.grp_used = (ph_u16) (g_uqm.grp_used - (r - (h + 4)));
    h[2] = h[3] = 0;
    g_uqm.grp_star = 0xFFFF;
    g_uqm.grp_day = g_uqm.grp_month = 0;
    g_uqm.grp_year = 0;
}
#endif

/* --- the live list --------------------------------------------------- */

void
grp_set_w (ph_u8 w, ph_u8 i, ph_u16 v)
{
    grp_b[2 * w][i] = (ph_u8) v;
    grp_b[2 * w + 1][i] = (ph_u8) (v >> 8);
}

ph_u8
BuildGroup (ph_u8 race_id)
{
    ph_u8 k, i = grp_n;

    if (i == MAX_BATTLE_GROUPS)
        return 0xFF;
    ++grp_n;
    for (k = 0; k < GRP_FIELDS; ++k)
        grp_b[k][i] = 0;
    grp_race[i] = race_id;
    return i;
}

void
grp_remove (ph_u8 i)
{
    ph_u8 k, n = (ph_u8) (--grp_n - i);

    for (k = 0; k < GRP_FIELDS; ++k)
        memmove (&grp_b[k][i], &grp_b[k][i + 1], n);
    memmove (&grp_race[i], &grp_race[i + 1], n);
}

/* an explorer's revolutions round a planet: group_counter */
ph_u16
grp_revolutions (void)
{
    return (ph_u16) (((ph_u16) TFB_Random () % MAX_REVOLUTIONS)
            << FACING_SHIFT);
}

/* NotifyOthers (ipdisp.c) */
void
NotifyOthers (ph_u8 which_race, ph_u8 target_loc)
{
    ph_u8 i, t;

    for (i = 0; i < grp_n; ++i)
    {
        if (grp_race[i] != which_race)
            continue;
        if (target_loc == IPNL_INTERCEPT_PLAYER)
        {
            grp_task[i] &= (ph_u8) ~IGNORE_FLAGSHIP;
            /* (orbit_pos keeps the destination before the intercept) */
            grp_orbit_pos[i] = grp_dest_loc[i];
            grp_dest_loc[i] = IPNL_INTERCEPT_PLAYER;
        }
        else if (target_loc == IPNL_ALL_CLEAR)
        {
            t = (ph_u8) (grp_task[i] | IGNORE_FLAGSHIP);
            grp_task[i] = t;
            if (grp_dest_loc[i] == IPNL_INTERCEPT_PLAYER)
            {   /* back where it came from */
                grp_dest_loc[i] = grp_orbit_pos[i];
                grp_orbit_pos[i] = NORMALIZE_FACING (TFB_Random ());
            }
            if (!(t & REFORM_GROUP))
                grp_set_w (GRP_W_COUNTER, i,
                        (ph_u8) (t & ~IGNORE_FLAGSHIP) != EXPLORE ? 0
                        : grp_revolutions ());
        }
        else
        {
            grp_task[i] |= IGNORE_FLAGSHIP;
            grp_dest_loc[i] = target_loc;
        }
    }
}

/* the list's entries (WriteIpGroup / ReadIpGroup, the race first) */
static void
list_put (ph_u8 *p, ph_u8 i)
{
    ph_u8 k;

    *p++ = grp_race[i];
    for (k = 0; k < GRP_B_TASK; ++k)
        *p++ = grp_b[k][i];
    *p++ = (ph_u8) (grp_task[i] | grp_orbit_pos[i] << 4);
    *p = (ph_u8) (grp_id[i] | grp_in_system[i] << 7);
}

/* entry p appended to ip_group_q */
static void
list_get (const ph_u8 *p)
{
    ph_u8 k, i = BuildGroup (*p++);

    for (k = 0; k < GRP_B_TASK; ++k)
        grp_b[k][i] = *p++;
    grp_task[i] = (ph_u8) (*p & 0x0F);
    grp_orbit_pos[i] = (ph_u8) (*p++ >> 4);
    grp_id[i] = (ph_u8) (*p & 0x7F);
    grp_in_system[i] = (ph_u8) (*p >> 7);
}

/* ip_group_q written as the list (at the pool's end; no room: as far as
 * it went) */
static void
list_write (void)
{
    ph_u8 i, *p;

    list_drop ();
    for (i = 0; i < grp_n; ++i)
    {
        p = POOL + g_uqm.grp_used;
        if (!pool_move (p, GRP_LIST_SIZE))
            break;
        list_put (p, i);
        ++g_uqm.grp_list_n;
    }
}

void
grp_park (void)
{
    /* (empty with the file's list there: after PutGroupInfo (SAVE_IP)
     * and before GetGroupInfo (LOAD_IP), as around a conversation) */
    if (!grp_n && g_uqm.grp_list == GRP_LIST_FILE)
        return;
    list_write ();
    g_uqm.grp_list = GRP_LIST_PARKED;
}

void
grp_unpark (void)
{
    ph_u8 i;
    const ph_u8 *p;

    grp_n = 0;
    if (g_uqm.grp_list != GRP_LIST_PARKED)
        return;
    for (i = 0, p = list_at (); i < g_uqm.grp_list_n; ++i, p += GRP_LIST_SIZE)
        list_get (p);
    list_drop ();
}

/* --- FlushGroupInfo -------------------------------------------------- */

/* npc_built_ship_q written as group which of header h (a defined one:
 * at its place in the file, which grows as UQM's does); 0: no room */
static ph_u8
write_group (ph_u8 *h, ph_u8 which)
{
    ph_u8 n = g_sys.npc_n, i, flags = 0, len, *r;
    ph_u16 offset = (ph_u16) (h[0] | h[1] << 8), at;

    for (i = 0; i < n; ++i)
    {
        if ((ph_u8) (g_sys.npc_name[i] - NAME_OFFSET) >= NUM_CAPTAINS_NAMES)
            flags |= GF_WIDE;
        if (g_sys.npc_crew[i] != sys_crew_level (g_sys.npc_race[i]))
            flags |= GF_CREW;
    }
    len = (ph_u8) (2 + (flags & GF_WIDE ? n : (n + 1) >> 1)
            + (flags & GF_CREW ? n : 0));

    if (which > h[2])
    {   /* not there yet: added (gaps as gone groups) */
        if (offset != GROUPS_RANDOM)
        {
            if (!h[2])
                h[3] = n;           /* (the file's groups follow it) */
            g_uqm.grp_def_len = (ph_u16) (g_uqm.grp_def_len + FILE_GROUP
                    + FILE_SHIP * n);
        }
        r = h + 4;
        for (i = h[2]; i; --i)
            r += rec_len (r);
        while (h[2] < which - 1)
        {
            if (!pool_move (r, 2))
                return 0;
            r[0] = 0;
            r[1] = GF_GONE;
            r += 2;
            ++h[2];
        }
        if (!pool_move (r, len))
            return 0;
        ++h[2];
    }
    else
    {   /* in its place; a defined file grows if it was the last */
        r = grp_group (h, which);
        if (offset != GROUPS_RANDOM)
        {
            at = (ph_u16) (offset + FILE_HEADER
                    + (which - 1) * (FILE_GROUP + FILE_SHIP * h[3])
                    + FILE_GROUP + FILE_SHIP * n);
            if (at > g_uqm.grp_def_len)
                g_uqm.grp_def_len = at;
        }
        if (!pool_move (r + rec_len (r), (ph_i16) (len - rec_len (r))))
            return 0;
    }

    /* "the first ship in a group defines the alien race" */
    r[0] = n ? g_sys.npc_race[0] : 0;
    r[1] = (ph_u8) (n | flags);
    r += 2;
    if (flags & GF_WIDE)
        for (i = 0; i < n; ++i)
            *r++ = g_sys.npc_name[i];
    else
        for (i = 0; i < n; i += 2)
            *r++ = (ph_u8) ((g_sys.npc_name[i] - NAME_OFFSET)
                    | (i + 1 < n ? (g_sys.npc_name[i + 1] - NAME_OFFSET)
                    << 4 : 0));
    if (flags & GF_CREW)
        for (i = 0; i < n; ++i)
            *r++ = g_sys.npc_crew[i];
    return 1;
}

static void flush_group (ph_u16 offset, ph_u8 which);

/* FlushGroupInfo (GROUP_LIST): the random file's list */
static void
flush_list (void)
{
    ph_u8 i;
    ph_u8 *r;

    /* the groups that left the system first */
    for (i = 0; i < grp_n; )
        if (grp_in_system[i])
            ++i;
        else
        {
            ph_u8 id = grp_id[i];

            if (g_uqm.grp_ref)
                PutGroupInfo (g_uqm.grp_ref, id);
            else
                flush_group (GROUPS_RANDOM, id);
            /* (GroupOffset[group_id] = 0) */
            r = grp_group (grp_header (GROUPS_RANDOM), id);
            if (r)
                r[1] |= GF_GONE;
            grp_remove (i);
        }
    list_write ();
    g_uqm.grp_list = GRP_LIST_FILE;
}

/* FlushGroupInfo (a group): npc_built_ship_q */
static void
flush_group (ph_u16 offset, ph_u8 which)
{
    ph_u8 *h = grp_header (offset);

    if (h && !write_group (h, which))
        ++grp_pool_lost;
}

/* --- GetGroupInfo, PutGroupInfo -------------------------------------- */

/* (the group's ships: also from the flight, the encounter's: ss_meet;
 * the list's: as the program starts; the trip has no battles, SS_TRIP) */
#if defined (__CC65__) && defined (PRG_SOLARSYS) && defined (SS_TRIP)
#pragma code-name (push, "ENTCODE")
#endif
/* the ships of group which of header offset to npc_built_ship_q
 * (CloneShipFragment first, as UQM: a captain named, then overwritten) */
static void
read_ships (const ph_u8 *r)
{
    ph_u8 n = (ph_u8) (r[1] & GF_SHIPS), i, race = r[0];
    const ph_u8 *names = r + 2, *crew;

    crew = names + (r[1] & GF_WIDE ? n : (n + 1) >> 1);
    for (i = 0; i < n; ++i)
    {
        CloneShipFragment (race, 0);
        if (g_sys.npc_n != i + 1)
            continue;               /* (no room) */
        g_sys.npc_name[i] = r[1] & GF_WIDE ? names[i]
                : (ph_u8) ((i & 1 ? names[i >> 1] >> 4 : names[i >> 1] & 0x0F)
                + NAME_OFFSET);
        g_sys.npc_crew[i] = r[1] & GF_CREW ? crew[i] : sys_crew_level (race);
    }
}

ph_u8
grp_get (ph_u16 offset, ph_u8 which_group)
{
    ph_u8 *r, *h = grp_header (offset);

    if (!h)
        return 0;
    r = grp_group (h, which_group);
    if (!r || (r[1] & GF_GONE))
        return 0;                   /* not present */
    /* a group's ships: the encounter's; the list saved first */
    g_uqm.grp_last_enc = which_group;
    if (offset != GROUPS_RANDOM)
        PutGroupInfo (GROUPS_RANDOM, GROUP_LIST);
    else
        flush_list ();
    grp_n = 0;
    npc_reinit ();
    /* (the pool may have moved: found again) */
    read_ships (grp_group (grp_header (offset), which_group));
    return g_sys.npc_n != 0;
}
#if defined (__CC65__) && defined (PRG_SOLARSYS) && defined (SS_TRIP)
#pragma code-name (pop)
#endif

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (push, "ENTCODE")  /* run only as the program starts */
#endif
ph_u8
GetGroupInfo (ph_u16 offset, ph_u8 which_group)
{
    ph_u8 *h;

    if (which_group != GROUP_LIST)
        return grp_get (offset, which_group);
    h = grp_header (GROUPS_RANDOM);
    if (!h)
        return 0;

    {
        ph_u8 ships_left, last, i;
        const ph_u8 *p;

        if (g_uqm.grp_list != GRP_LIST_FILE)
            return 0;               /* (not present) */
        /* the last encountered group's ships, what is left of them */
        ships_left = g_sys.npc_n;
        last = g_uqm.grp_last_enc;
        if (last)
        {
            if (g_uqm.grp_ref)
                PutGroupInfo (g_uqm.grp_ref, last);
            else
                flush_group (GROUPS_RANDOM, last);
        }
        npc_reinit ();

        /* group 0 into ip_group_q */
        grp_n = 0;
        for (i = 0, p = list_at (); i < g_uqm.grp_list_n;
                ++i, p += GRP_LIST_SIZE)
        {
            list_get (p);
            if (grp_id[grp_n - 1] == last && !ships_left)
                --grp_n;            /* no ships left: removed */
        }
        return grp_n != 0;
    }
}

#if defined (__CC65__) && defined (PRG_SOLARSYS)
#pragma code-name (pop)
#endif

ph_u16
PutGroupInfo (ph_u16 offset, ph_u8 which_group)
{
    ph_u16 month, day, year;

    if (offset == GROUPS_ADD_NEW)
    {
        ph_u8 *h = list_at ();

        offset = g_uqm.grp_def_len;
        if (!pool_move (h, 4))
            return offset;          /* (no room: the groups are lost) */
        h[0] = (ph_u8) offset;
        h[1] = (ph_u8) (offset >> 8);
        h[2] = h[3] = 0;
        g_uqm.grp_def_len = (ph_u16) (g_uqm.grp_def_len + FILE_HEADER);
    }
    if (which_group == GROUP_SAVE_IP)
    {
        g_uqm.grp_last_enc = 0;
        which_group = GROUP_LIST;
    }

    /* the groups in this system are good for the next 7 days (the
     * random header's: the port keeps no date for the defined ones) */
    if (offset == GROUPS_RANDOM || which_group == GROUP_LIST)
    {
        month = 0;
        day = 7;
        year = 0;
        ValidateEvent (RELATIVE_EVENT, &month, &day, &year);
        g_uqm.grp_day = (ph_u8) day;
        g_uqm.grp_month = (ph_u8) month;
        g_uqm.grp_year = year;
        g_uqm.grp_star = g_sys.star_k;
    }

    if (which_group == GROUP_LIST)
        flush_list ();
    else
        flush_group (offset, which_group);
    return offset;
}

/* --- the system's end (gendefault.c, genshof.c uninitNpcs) ----------- */

void
grp_uninit_npcs (void)
{
    if (g_sys.star->index == SHOFIXTI_DEFINED && g_uqm.grp_ref
            && !GET_GAME_STATE (SHOFIXTI_RECRUITED) && !grp_n)
    {
        if (!GET_GAME_STATE (SHOFIXTI_KIA))
        {
            SET_GAME_STATE (SHOFIXTI_KIA, 1);
            SET_GAME_STATE (SHOFIXTI_VISITS, 0);
        }
        else if (GET_GAME_STATE (MAIDENS_ON_SHIP))
            SET_GAME_STATE (SHOFIXTI_BRO_KIA, 1);
    }
    PutGroupInfo (GROUPS_RANDOM, GROUP_SAVE_IP);
    npc_reinit ();
    grp_n = 0;
}

/* --- the oracle's record (the host's) ------------------------------ */

#ifndef __CC65__
/* a header's groups: their number, each one's race (0: no ships), its
 * ships | GF_GONE (gone: no more), each ship's name and crew */
static void
record_header (const ph_u8 *h, void (*put8) (unsigned v))
{
    ph_u8 g, i, n;
    const ph_u8 *r;

    put8 (h[2]);
    for (g = 0, r = h + 4; g < h[2]; ++g, r += rec_len (r))
    {
        if (r[1] & GF_GONE)
        {
            put8 (0);
            put8 (GF_GONE);
            continue;
        }
        n = (ph_u8) (r[1] & GF_SHIPS);
        put8 (n ? r[0] : 0);
        put8 (n);
        for (i = 0; i < n; ++i)
        {
            const ph_u8 *names = r + 2;
            const ph_u8 *crew = names + (r[1] & GF_WIDE ? n : (n + 1) >> 1);
            put8 (r[1] & GF_WIDE ? names[i]
                    : (ph_u8) ((i & 1 ? names[i >> 1] >> 4
                    : names[i >> 1] & 0x0F) + NAME_OFFSET));
            put8 (r[1] & GF_CREW ? crew[i] : sys_crew_level (r[0]));
        }
    }
}

/* ip_group_q's group i: race, counter, x, y (lo, hi), sys_loc,
 * dest_loc, task, orbit_pos, group_id, in_system */
static void
record_group (ph_u8 i, void (*put8) (unsigned v))
{
    ph_u8 k;

    put8 (grp_race[i]);
    for (k = 0; k < GRP_FIELDS; ++k)
        put8 (grp_b[k][i]);
}

void
grp_record_queue (void (*put8) (unsigned v))
{
    ph_u8 i;

    put8 (grp_n);
    for (i = 0; i < grp_n; ++i)
        record_group (i, put8);
}

void
grp_record (void (*put8) (unsigned v))
{
    ph_u8 i, n;
    const ph_u8 *p, *h;

    put8 (g_uqm.grp_ref);
    put8 (g_uqm.grp_ref >> 8);
    for (i = 0; i < 32; i += 8)
        put8 ((unsigned) (g_uqm.seed >> i));
    put8 (grp_n);
    for (i = 0; i < grp_n; ++i)
        record_group (i, put8);
    put8 (g_uqm.grp_star);
    put8 (g_uqm.grp_star >> 8);
    put8 (g_uqm.grp_day);
    put8 (g_uqm.grp_month);
    put8 (g_uqm.grp_year);
    put8 (g_uqm.grp_year >> 8);
    if (g_uqm.grp_list != GRP_LIST_FILE)
        put8 (0xFF);
    else
    {   /* (read through the live list's end) */
        put8 (g_uqm.grp_last_enc);
        put8 (g_uqm.grp_list_n);
        /* (each entry's bytes: race, COUNTER .. DEST_LOC, as
         * record_group's; then task | orbit_pos << 4, id | in_system << 7) */
        for (i = 0, p = list_at (); i < g_uqm.grp_list_n;
                ++i, p += GRP_LIST_SIZE)
        {
            for (n = 0; n < 1 + GRP_B_TASK; ++n)
                put8 (p[n]);
            put8 (p[n] & 0x0F);
            put8 (p[n] >> 4);
            put8 (p[n + 1] & 0x7F);
            put8 (p[n + 1] >> 7);
        }
    }
    record_header (POOL, put8);
    if (g_uqm.grp_ref && (h = grp_header (g_uqm.grp_ref)) != 0)
        record_header (h, put8);
    else
        put8 (0xFF);
    put8 (g_uqm.grp_def_len);
    put8 (g_uqm.grp_def_len >> 8);
}
#endif
