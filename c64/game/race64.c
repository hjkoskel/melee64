/*
 *  race64.c - code slots for race code (see race64.h).
 *
 *  Two slots, one per ship in play.  A slot holds one race's sprites
 *  (16 facings in VIC bank 3) and its code (C64: from disk).  Ships of
 *  the same race share a slot.
 *
 *  Strict C89.
 */

#include "race64.h"

#include <stddef.h>

const b64_race_ops *g_race_ops[2];
ph_u8 race_loaded;
b64_sis g_sis;

/* race (ship type) whose sprites / code each slot holds, 0xFF = none */
static ph_u8 g_slot_type[2] = { 0xFF, 0xFF };
/* slot of each side's ship in play */
ph_u8 g_side_slot[2];

/* the loader: fills slot `slot` with ship `type` (render64.c sets it;
 * none in the simulation-only tests) */
void (*race_loader) (ph_u8 slot, ph_u8 type);

#ifndef __CC65__
/* host: all race code linked in (ships64.c order) */
extern const b64_race_ops race_earthling, race_spathi, race_arilou,
       race_yehat, race_shofixti, race_ilwrath, race_mycon, race_urquan,
       race_androsynth, race_chenjesu, race_chmmr,
       race_druuge, race_kohrah, race_melnorme, race_mmrnmhrm, race_orz,
       race_pkunk, race_slylandro, race_supox, race_syreen, race_thraddash,
       race_umgah, race_utwig, race_vux, race_zoqfotpik, race_flagship,
       race_samatra;
static const b64_race_ops *const g_race_tab[B64_NUM_TYPES] =
{
    &race_earthling, &race_spathi, &race_arilou, &race_yehat,
    &race_shofixti, &race_ilwrath, &race_mycon, &race_urquan,
    &race_androsynth, &race_chenjesu, &race_chmmr, &race_druuge,
    &race_kohrah, &race_melnorme, &race_mmrnmhrm, &race_orz, &race_pkunk,
    &race_slylandro, &race_supox, &race_syreen, &race_thraddash,
    &race_umgah, &race_utwig, &race_vux, &race_zoqfotpik, &race_flagship,
    &race_samatra
};
#endif

#ifndef __CC65__
const b64_race_ops *race_ops_of (ph_u8 type)
{
    return g_race_tab[type];
}
#endif

void race_reset (void)
{
    g_race_ops[0] = g_race_ops[1] = NULL;
}

void race_bind (ph_u8 side, ph_u8 type)
{
    ph_u8 other = (ph_u8) (side ^ 1), slot;
    const b64_ship *o = B64_SHIP (&g_battle, other);

    /* the other side's slot is in use while its ship is in play (until
     * its explosion ends: race64.h) */
    if (o->active && g_slot_type[g_side_slot[other]] != 0xFF)
    {
        slot = g_side_slot[other];
        if (g_slot_type[slot] != type)
            slot ^= 1;
    }
    else if (g_slot_type[1] == type)
        slot = 1;
    else
        slot = 0;
    if (g_slot_type[slot] != type)
    {
        g_slot_type[slot] = type;
        if (race_loader != NULL)
            race_loader (slot, type);
    }
    g_side_slot[side] = slot;

#ifdef __CC65__
        g_race_ops[side] = (const b64_race_ops *)
                (slot ? RACE_SLOT1 : RACE_SLOT0);
#else
        g_race_ops[side] = g_race_tab[type];
#endif
}

/* sprite blocks (render64.h): slot k's facings at $D000 + k * $400, the
 * second form at the slot's code + RACE_ALT_OFFSET */
ph_u8 race_sprite_block (ph_u8 side)
{
    ph_u8 slot = g_side_slot[side];
    if (g_battle.xs[side].form)
        return (ph_u8) (((slot ? RACE_SLOT1 : RACE_SLOT0) + RACE_ALT_OFFSET
                - 0xC000) >> 6);
    return (ph_u8) (64 + (slot << 4));
}

/* ---------------------------------------------------------------------- */
/*  calling the hooks                                                       */
/* ---------------------------------------------------------------------- */

ph_u8 race_side;

void race_enter (ph_u8 side)
{
    const b64_race_ops *o = g_race_ops[side];
    if (o->enter != NULL)
        o->enter (side);
}

/* the race's preprocess hook, and Melnorme confusion: the ship turns and
 * thrusts at random (UQM melnorme.c confuse_preprocess) */
ph_u8 race_pre (ph_u8 in)
{
    ph_u8 side = race_side;
    const b64_race_ops *o = g_race_ops[side];
    b64_xship *x = &g_battle.xs[side];
    if (x->confuse)
    {
        /* UQM confuse_preprocess: a forced turn, no special, 400 frames */
        if (g_battle.frame & 1)
            --x->confuse;
        in = (ph_u8) ((in & ~(B64_LEFT | B64_RIGHT | B64_SPECIAL))
                | x->confuse_dir);
    }
    if (o != NULL && o->pre != NULL)
        in = o->pre (side, in);
    return in;
}

ph_u8 race_fire (ph_u8 side)
{
    return g_race_ops[side]->fire (side);
}

ph_u8 race_special (ph_u8 side)
{
    return g_race_ops[side]->special (side);
}

void race_post (ph_u8 side)
{
    const b64_race_ops *o = g_race_ops[side];
    if (o->post != NULL)
        o->post (side);
}

#ifdef __CC65__                         /* math_c64.s wp_race */
typedef char r64_chk_tick[1 / !(offsetof (b64_race_ops, tick) - 12)];
#else
void race_tick (b64_element *e)
{
    const b64_race_ops *o = g_race_ops[e->side];
    if (o != NULL && o->tick != NULL)
        o->tick (e);
}
#endif

ph_u8 race_hit (b64_element *w, b64_element *t)
{
    const b64_race_ops *o;
    if (w->flags & EF_RACE)
    {
        o = g_race_ops[w->side];
        if (o != NULL && o->hit != NULL && o->hit (w, t))
            return 1;
    }
    if (t->type >= EL_WEAPON && (t->flags & EF_RACE))
    {
        o = g_race_ops[t->side];
        if (o != NULL && o->hit != NULL && o->hit (t, w))
            return 1;
    }
    return 0;
}

ph_u8 race_damage (ph_u8 dmg)
{
    const b64_race_ops *o = g_race_ops[race_side];
    return o->damage != NULL ? o->damage (race_side, dmg) : dmg;
}

ph_u8 race_dying (void)
{
    const b64_race_ops *o = g_race_ops[race_side];
    return (ph_u8) (o->dying != NULL && o->dying (race_side));
}

void race_gone (ph_u8 side)
{
    ph_u8 i;
    for (i = 0; i < B64_MAX_ELEMENTS; ++i)
    {
        b64_element *e = B64_EL (&g_battle, i);
        if (e->type != EL_FREE && e->side == side && (e->flags & EF_RACE))
            e->type = EL_FREE;
    }
}

#ifndef __CC65__
/* the host has no digitized sounds (C64: digi_c64.s) */
void dig_extra (ph_u8 side)
{
    (void) side;
}
#endif
