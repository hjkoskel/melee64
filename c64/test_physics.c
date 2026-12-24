/*
 *  test_physics.c - unit tests for game/physics64 (UQM math port) and a
 *  few battle64 rules.  Expected values were derived by hand from the UQM
 *  sources (trans.c, velocity.c, ship.c), not from this implementation.
 *
 *  Strict C89.
 */

#include "game/physics64.h"
#include "game/battle64.h"

#include <stdio.h>

/* the races' draw hooks (race64.h) draw nowhere in this test */
#include "game/race64.h"
ph_i16 race_ldx, race_ldy;
void race_plot (ph_u8 x, ph_i16 y, const ph_u8 *m, ph_u8 n, ph_u8 c)
{ (void) x; (void) y; (void) m; (void) n; (void) c; }
const b64_line *race_line_from (const b64_element *e, ph_u8 c)
{ (void) e; (void) c; return NULL; }
void rk_line (const b64_line *l) { (void) l; }
/* the Sa-Matra's background (races/samatra.c): nowhere either */
ph_u8 g_dyn_n, g_bgchar[32 * 25], g_bgcol[32 * 25];
void (*r64_bg_hook) (void);
void disp_poke (unsigned short addr, unsigned char val)
{ (void) addr; (void) val; }

static int g_fail = 0;

#define CHECK(cond, msg) do { if (!(cond)) { \
    printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); ++g_fail; } } while (0)

static void test_trig (void)
{
    /* UQM: angle 0 = up (-y), 16 = right (+x), 32 = down, 48 = left */
    CHECK (ph_sine (0, 100) == -100 && ph_cosine (0, 100) == 0, "angle 0 up");
    CHECK (ph_cosine (16, 100) == 100 && ph_sine (16, 100) == 0, "angle 16 right");
    CHECK (ph_sine (32, 100) == 100, "angle 32 down");
    CHECK (ph_cosine (48, 100) == -100, "angle 48 left");

    CHECK (ph_arctan (0, 0) == FULL_CIRCLE, "arctan(0,0)");
    CHECK (ph_arctan (0, -10) == 0, "arctan up");
    CHECK (ph_arctan (10, 0) == 16, "arctan right");
    CHECK (ph_arctan (0, 10) == 32, "arctan down");
    CHECK (ph_arctan (-10, 0) == 48, "arctan left");
    CHECK (ph_arctan (10, -10) == 8, "arctan up-right");
    CHECK (ph_arctan (-10, 10) == 40, "arctan down-left");
    /* hand-traced: dx=3, dy=-7 -> v1<v2 -> atantab[(3*32+3)/7=14] = 4 */
    CHECK (ph_arctan (3, -7) == 4, "arctan (3,-7)");

    CHECK (ph_square_root (0) == 0, "sqrt 0");
    CHECK (ph_square_root (1) == 1, "sqrt 1");
    CHECK (ph_square_root (99) == 9, "sqrt 99");
    CHECK (ph_square_root (100000000UL) == 10000, "sqrt 1e8");

    CHECK (FACING_TO_ANGLE (4) == 16, "facing 4 = right");
    CHECK (ANGLE_TO_FACING (17) == 4 && ANGLE_TO_FACING (14) == 4, "angle->facing");
}

static void test_velocity (void)
{
    ph_velocity v;
    ph_i16 dx, dy, sx = 0, sy = 0;
    int i;

    /* round trip incl. negative remainders (UQM incr hi-byte trick) */
    ph_velocity_zero (&v);
    ph_velocity_set_components (&v, -37, 70);
    ph_velocity_get_current (&v, &dx, &dy);
    CHECK (dx == -37 && dy == 70, "set/get components round trip");
    CHECK (v.vector_w == -1 && v.fract_w == 5, "negative packing");

    /* 32 frames at -37/32 world units per frame moves exactly -37 */
    for (i = 0; i < 32; ++i)
    {
        ph_velocity_get_next (&v, &dx, &dy);
        sx = (ph_i16) (sx + dx);
        sy = (ph_i16) (sy + dy);
    }
    CHECK (sx == -37 && sy == 70, "get_next integrates exactly");

    /* SetVelocityVector(24 world units, facing 4 = right) */
    ph_velocity_set_vector (&v, 24, 4);
    ph_velocity_get_current (&v, &dx, &dy);
    CHECK (dx == WORLD_TO_VELOCITY (24) && dy == 0, "set_vector right");
    CHECK (ph_velocity_travel_angle (&v) == 16, "travel angle");

    ph_velocity_delta (&v, 0, WORLD_TO_VELOCITY (24));
    ph_velocity_get_current (&v, &dx, &dy);
    CHECK (dx == 768 && dy == 768 && ph_velocity_travel_angle (&v) == 24, "delta -> down-right");
}

static void test_battle (void)
{
    static const ph_u8 f0[1] = { 0 };     /* Earthling */
    static const ph_u8 f1[1] = { 7 };     /* Ur-Quan   */
    b64_battle *b = &g_battle;
    ph_u8 in[2];
    int i;
    ph_i16 dx, dy;

    b64_init (b, 99, f0, 1, f1, 1);
    CHECK (b->ship[0].crew == 18 && b->ship[0].energy == 18, "earthling stats");
    CHECK (b->ship[1].crew == 42, "ur-quan crew");

    /* thrust for a long time: speed caps at MAX_THRUST (24 world units) */
    in[0] = B64_THRUST;
    in[1] = 0;
    b->ship[0].facing = 0;     /* up */
    for (i = 0; i < 60; ++i)
        b64_step (b, in);
    ph_velocity_get_current (&b->el[b->ship[0].elem].vel, &dx, &dy);
    /* unless gravity is involved the speed is exactly the max */
    if (!(b->ship[0].status & SS_IN_GRAVITY))
        CHECK (dx == 0 && dy == -WORLD_TO_VELOCITY (24), "max thrust cap");

    /* weapon (UQM ship_postprocess): energy 18, cost 9, WEAPON_WAIT 10,
     * regen +1 every ENERGY_WAIT(8)+1 frames.  Step 1 fires (18->9);
     * regen at steps 2 and 11 (->11); the counter runs out so step 12
     * fires again (11->2). */
    b64_init (b, 99, f0, 1, f1, 1);
    in[0] = B64_WEAPON;
    in[1] = 0;
    b64_step (b, in);
    CHECK (b->ship[0].energy == 9, "first shot costs 9");
    for (i = 0; i < 10; ++i)
        b64_step (b, in);
    CHECK (b->ship[0].energy == 11, "no shot during WEAPON_WAIT, regen 2");
    b64_step (b, in);
    CHECK (b->ship[0].energy == 2, "second shot at step 12");

    /* Arilou (UQM arilou_preprocess): full speed at once, stops when the
     * thrust stops, and the planet's gravity does not move it */
    {
        static const ph_u8 fa[1] = { 2 };   /* Arilou */
        b64_element *e, *p;
        ph_i16 x, y;
        b64_init (b, 99, fa, 1, f1, 1);
        e = &b->el[b->ship[0].elem];
        p = &b->el[b->planet];
        b64_place (e, (ph_i16) (p->x + 240), p->y);    /* 60 px away */
        b64_place (&b->el[b->ship[1].elem], (ph_i16) (p->x + 2000),
                (ph_i16) (p->y + 1600));
        b->ship[0].facing = 0;
        in[0] = B64_THRUST;
        in[1] = 0;
        b64_step (b, in);
        ph_velocity_get_current (&e->vel, &dx, &dy);
        CHECK (dx == 0 && dy == -WORLD_TO_VELOCITY (40),
                "arilou: full speed at once, gravity or not");
        in[0] = 0;
        b64_step (b, in);
        ph_velocity_get_current (&e->vel, &dx, &dy);
        CHECK (dx == 0 && dy == 0, "arilou: stops with the thrust");
        x = e->x;
        y = e->y;
        for (i = 0; i < 30; ++i)
            b64_step (b, in);
        CHECK (e->x == x && e->y == y, "arilou: no drift in gravity");
    }

    /* Slylandro (UQM slylandro_preprocess): always at full speed ahead,
     * no thrust needed (its THRUST_INCREMENT == MAX_THRUST as for the
     * Arilou, but it must not stop like one) */
    {
        static const ph_u8 fs[1] = { 17 };  /* Slylandro */
        b64_element *e;
        ph_i16 x, y;
        b64_init (b, 99, fs, 1, f1, 1);
        e = &b->el[b->ship[0].elem];
        in[0] = in[1] = 0;
        for (i = 0; i < 5; ++i)
            b64_step (b, in);
        x = e->x;
        y = e->y;
        for (i = 0; i < 5; ++i)
            b64_step (b, in);
        CHECK (b->ship[0].active && (e->x != x || e->y != y),
                "slylandro: moves without thrust");
    }

    /* damage + death */
    b64_init (b, 99, f0, 1, f1, 1);
    b64_damage_ship (b, 0, 17);
    CHECK (b->ship[0].crew == 1, "damage");
    b64_damage_ship (b, 0, 5);
    CHECK (b->ship[0].crew == 0 && b->ship[0].boom, "death starts explosion");
    in[0] = in[1] = 0;
    for (i = 0; i < 200 && b->winner == 0xFF; ++i)
        b64_step (b, in);
    CHECK (b->winner == 1, "side 1 wins when side 0's fleet is gone");
}

int main (void)
{
    test_trig ();
    test_velocity ();
    test_battle ();
    if (g_fail)
    {
        printf ("physics64: %d FAILED\n", g_fail);
        return 1;
    }
    printf ("physics64/battle64: all tests passed\n");
    return 0;
}
