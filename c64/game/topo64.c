/*
 *  topo64.c - a world's elevation map, row by row (topo64.h): plangen.c's
 *  GeneratePlanetSurface for the worlds it generates (TOPO_ALGO,
 *  CRATERED_ALGO), DeltaTopography (gentopo.c), MakeCrater, DitherMap
 *  and ValidateMap; the half map (TOPO_HALF), MakeGasGiant's bands too.
 *
 *  Strict C89.
 */

#include <string.h>

#if !defined (PRG_LANDER) && !defined (PRG_ORBIT)
#define PLAN64_TOPO                 /* (the LANDER program's overlay:
                                     * the program has them; ORBIT's:
                                     * a copy of the row, topo_t) */
#endif
#include "topo64.h"
#include "sysgen64.h"

#ifdef __CC65__
#pragma static-locals (on)
#endif

/* the C64 (the LANDER program's overlay): the rows' work in
 * game/topo_c64.s, which shares these (the host: the C below) */
#if defined (__CC65__) && (defined (PRG_LANDER) || defined (PRG_ORBIT))
#define TOPO_ASM
#define SHARED
void topo_asm_init (void);
void __fastcall__ topo_faults_init (ph_u16 num);
void topo_faults_row (void);
void topo_dither_row (void);
void topo_validate_row (void);
void __fastcall__ topo_craters_row (ph_u8 y);
#ifdef TOPO_HALF
void topo_faults_double (void);
void topo_compact (void);
extern ph_u8 topo_cr_skip;
#endif
/* the craters' sizes, places and list (generate's loop; topo_walk
 * below for a radius not walked before): 1 if one was left out */
ph_u8 __fastcall__ topo_craters_init (ph_u8 n);
#else
#define SHARED static
#endif

#define W MAP_WIDTH
#define H MAP_HEIGHT
#define RANGE_SHIFT 6

#define HIWORD(d) ((ph_u16) ((ph_u32) (d) >> 16))

ph_u16 topo_spans_used;

/* a fault's line, as gentopo.c's LineDDA */
typedef struct line
{
    ph_i16 x;                       /* x_top                          */
    ph_i16 err;                     /* error_term                     */
    ph_i16 dx;                      /* delta_x (>= 0)                 */
} line;

typedef struct fault
{
    line l0, l1;
} fault;

/* a crater: its centre (A, B), its half size, its spans (half + 1 of
 * them, from the centre row out: the half width x, the rim's pixels) */
typedef struct crater
{
    ph_u8 a, b, half;
    ph_u8 next;                     /* (the list by first row)        */
    ph_u16 span;                    /* its spans' offset              */
} crater;

SHARED fault *topo_flt;
SHARED ph_u8 *topo_inc;             /* bit 0, 1: the lines go left;   */
                                    /* bit 7: the fault's -delta      */
SHARED ph_i16 *topo_acc;            /* (topo_c64.s: W + 1 low bytes,
                                     * then W + 1 high bytes)         */
SHARED crater *topo_crt;
SHARED ph_u8 *topo_spans;
SHARED ph_s8 *topo_row;
#ifdef TOPO_HALF_ONLY
const ph_u16 *topo_t;
ph_u8 topo_h;
#endif
SHARED ph_u16 topo_nf;
SHARED ph_u8 topo_depth;
SHARED ph_i16 topo_base0;           /* each row's sum's start: the
                                     * faults' -delta outside them    */
static ph_u8 n_craters;
/* the craters by their first row, the ones on the row */
#ifdef TOPO_HALF_ONLY
/* (ORBIT's overlay: topo_first out of its slot, orbovl.cfg TOPOFIRST) */
#pragma bss-name (push, "TOPOFIRST")
SHARED ph_u8 topo_first[H];
#pragma bss-name (pop)
/* (... topo_act in ORBIT's main RAM, orbovl.cfg TOPOHI) */
#pragma bss-name (push, "TOPOHI")
SHARED ph_u8 topo_act[TOPO_MAX_CRATERS];
#pragma bss-name (pop)
SHARED ph_u8 topo_nact;
#else
SHARED ph_u8 topo_first[H], topo_act[TOPO_MAX_CRATERS], topo_nact;
#endif

#define DELTA_Y ((ph_i16) ((H - 1) << 1))

/* --- DeltaTopography ------------------------------------------------ */

#ifndef TOPO_ASM
static void
line_init (line *l, ph_i16 top, ph_i16 bot, ph_u8 *f_inc, ph_u8 bit)
{
    l->x = top;
    l->dx = (ph_i16) ((bot - top) << 1);
    if (l->dx < 0)
    {
        *f_inc |= bit;
        l->dx = (ph_i16) -l->dx;
    }
    l->err = (ph_i16) (l->dx > DELTA_Y ? -(l->dx >> 1) : -(DELTA_Y >> 1));
}

/* the line's step to the next row */
static void
line_step (line *l, ph_s8 incr)
{
    if (DELTA_Y >= l->dx)
    {
        if ((l->err = (ph_i16) (l->err + l->dx)) >= 0)
        {
            l->x = (ph_i16) (l->x + incr);
            l->err = (ph_i16) (l->err - DELTA_Y);
        }
    }
    else
    {
        do
            l->x = (ph_i16) (l->x + incr);
        while ((l->err = (ph_i16) (l->err + DELTA_Y)) < 0);
        l->err = (ph_i16) (l->err - l->dx);
    }
}

static void
fault_put (ph_u16 k, const line *l0, const line *l1, ph_u8 bits)
{
    topo_flt[k].l0 = *l0;
    topo_flt[k].l1 = *l1;
    topo_inc[k] = bits;
}

/* the faults (DeltaTopography's random numbers) */
static void
faults_init (ph_u16 num, ph_i16 d)
{
    line l0, l1;
    ph_u16 k, w1, w2;
    ph_u32 r;
    ph_i16 x0t, x0b;
    ph_u8 bits;

    topo_nf = num;
    topo_base0 = 0;
    for (k = 0; k < num; ++k)
    {
        bits = 0;
        d = (ph_i16) ((((ph_i16) TFB_Random () & 1) << 1) - 1) * d;
        if (d < 0)
            bits = 0x80;
        r = TFB_Random ();
        w1 = LOWORD (r);
        w2 = HIWORD (r);
        x0t = (ph_i16) (LOBYTE (w1) % W);
        x0b = (ph_i16) (HIBYTE (w1) % W);
        line_init (&l0, x0t, x0b, &bits, 1);
        line_init (&l1, (ph_i16) (LOBYTE (w2) % (W - 1) + x0t + 1),
                (ph_i16) (HIBYTE (w2) % (W - 1) + x0b + 1), &bits, 2);
        topo_base0 = (ph_i16) (topo_base0 + (bits & 0x80
                ? topo_depth : -(ph_i16) topo_depth));
        fault_put (k, &l0, &l1, bits);
    }
}
#else
/* the C64's (TOPO_ASM): topo_c64.s makes the faults too, in work A
 * page aligned, 256 faults a chunk of 10 pages, a page each of x0, x1
 * (low, high), each line's g, r, q and the bits.  A line a row on is
 * x += q, + 1 more when g + r carries (g = 255 - f: 148 - 108 bigger,
 * and 108 back); the DDA's err in f's terms, f in [0, DELTA_Y): a steep
 * line's err + dx, a shallow's -err - 1, dx = q DELTA_Y + r.  The steep
 * line's first f (dx - dx / 2) is up to 3 DELTA_Y more: m DELTA_Y + f,
 * its first step then m too long (the first row takes them back).  The
 * bits: 0, 1 the lines go left, 2-3 l0's m, 4-5 l1's, 7 the fault is
 * -depth.  (The form checked on every line, all 484 x 484, and by make
 * vice-lander's map.) */
#define faults_init(num, d) topo_faults_init (num)
#endif

/* the faults' row: in [l0, l1) (wrapping) +depth, elsewhere -depth,
 * summed (and the lines down to the next row) */
#ifdef TOPO_ASM
#define faults_row topo_faults_row
#else
static void
faults_row (void)
{
    fault *f;
    ph_u16 k;
    ph_u8 x;
    ph_i16 base, s, d2, a, b;

    memset (topo_acc, 0, (W + 1) * sizeof topo_acc[0]);
    base = topo_base0;
    for (k = 0, f = topo_flt; k < topo_nf; ++k, ++f)
    {
        d2 = (ph_i16) (topo_depth << 1);
        if (topo_inc[k] & 0x80)
            d2 = (ph_i16) -d2;
        a = f->l0.x;
        b = f->l1.x;
        if (b > a)
        {
            topo_acc[a] = (ph_i16) (topo_acc[a] + d2);
            if (b <= W)
                topo_acc[b] = (ph_i16) (topo_acc[b] - d2);
            else
            {
                base = (ph_i16) (base + d2);
                topo_acc[b - W] = (ph_i16) (topo_acc[b - W] - d2);
            }
        }
        line_step (&f->l0, (ph_s8) (topo_inc[k] & 1 ? -1 : 1));
        line_step (&f->l1, (ph_s8) (topo_inc[k] & 2 ? -1 : 1));
    }
    s = base;
    for (x = 0; x < W; ++x)
    {
        s = (ph_i16) (s + topo_acc[x]);
        topo_row[x] = (ph_s8) (s < -128 ? -128 : s > 127 ? 127 : s);
    }
}
#endif

/* --- MakeCrater ----------------------------------------------------- */

/* a crater's spans: MakeCrater's walk (A = B: a circle), each row's
 * half width and rim pixels kept by its distance y from the centre (the
 * row above and the one below get the same).  In 16 bits (MakeCrater's
 * are 32): for A 0 .. 17 (crater_size) every value is in -8,598 ..
 * 13,872, so the same */
static ph_u8
crater_walk (crater *c, ph_u16 at)
{
    ph_i16 x, y, A;
    ph_i16 Asq, TwoAsq, d, dx, dy;
    ph_u8 rim_pixels, *sp;

    A = c->half;
    if (at + ((A + 1) << 1) > TOPO_SPANS)
        return 1;
    c->span = at;
    sp = topo_spans + at;
    x = 0;
    y = A;
    Asq = (ph_i16) (A * A);
    TwoAsq = Asq << 1;
    dx = 0;
    dy = TwoAsq * A;
    d = Asq - (dy >> 1) + (Asq >> 2);
    rim_pixels = 1;
    while (dx < dy)
    {
        if (d > 0)
        {
            sp[y << 1] = (ph_u8) x;
            sp[(y << 1) + 1] = rim_pixels;
            rim_pixels = 0;
            --y;
            dy -= TwoAsq;
            d -= dy;
        }
        ++rim_pixels;
        ++x;
        dx += TwoAsq;
        d += Asq + dx;
    }
    d += (((0 * 3) >> 1) - (dx + dy)) >> 1;
    while (y > 0)
    {
        sp[y << 1] = (ph_u8) x;
        sp[(y << 1) + 1] = rim_pixels;
        if (d < 0)
        {
            ++x;
            dx += TwoAsq;
            d += dx;
        }
        rim_pixels = 1;
        --y;
        dy -= TwoAsq;
        d += Asq - dy;
    }
    sp[0] = (ph_u8) x;
    sp[1] = rim_pixels;
    return 0;
}

#ifndef TOPO_ASM
/* a span of a crater's row, as MakeCrater writes it: [lf, rt], the
 * rim's pixels at each end get rim, the rest crater */
static void
crater_span (ph_i16 lf, ph_i16 rt, ph_u8 rim_pixels, ph_s8 rim,
        ph_s8 inner)
{
    if (lf == rt)
    {
        topo_row[lf] = (ph_s8) (topo_row[lf] + rim);
        return;
    }
    do
    {
        topo_row[lf] = (ph_s8) (topo_row[lf] + rim);
        if (lf != rt)
            topo_row[rt] = (ph_s8) (topo_row[rt] + rim);
        ++lf;
        --rt;
    } while (--rim_pixels);
    while (lf < rt)
    {
        topo_row[lf] = (ph_s8) (topo_row[lf] + inner);
        topo_row[rt] = (ph_s8) (topo_row[rt] + inner);
        ++lf;
        --rt;
    }
    if (lf == rt)
        topo_row[lf] = (ph_s8) (topo_row[lf] + inner);
}
#endif

/* --- DitherMap, ValidateMap ----------------------------------------- */

/* the rows' width (the half map's: TOPO_HW; topo_c64.s's RW) */
#if defined (TOPO_HALF_ONLY)
#define topo_w TOPO_HW
#elif defined (TOPO_HALF)
static ph_u8 topo_w;
#else
#define topo_w W
#endif
#ifndef __CC65__
ph_u8 topo_dither_on = 1;
#endif

SHARED ph_u8 topo_dith_i;           /* (the cell's index & 3)         */
SHARED ph_u32 topo_dith_r;

#ifdef TOPO_ASM
#define dither_row topo_dither_row
#else
static void
dither_row (void)
{
#define DITHER_VARIANCE (1 << (RANGE_SHIFT - 3))
    ph_u8 x;

#ifndef __CC65__
    if (!topo_dither_on)
        return;
#endif
    for (x = 0; x < topo_w; ++x)
    {
        if (topo_dith_i == 0)
            topo_dith_r = TFB_Random ();
        else
            topo_dith_r >>= 8;
        topo_dith_i = (ph_u8) ((topo_dith_i + 1) & 3);
        topo_row[x] = (ph_s8) (topo_row[x] + DITHER_VARIANCE / 2
                - (ph_i16) (topo_dith_r & (DITHER_VARIANCE - 1)));
    }
}
#endif

SHARED ph_s8 topo_last;

/* ValidateMap's first part: on the first row */
static void
validate_init (void)
{
    ph_u8 state, pixel_count[2], i;
    ph_s8 lb[2], last, *p;

    p = topo_row;
    last = *p++;
    state = pixel_count[0] = pixel_count[1] = 0;
    lb[0] = lb[1] = 0;
    for (i = (ph_u8) (topo_w - 1); i; --i)
    {
        if (pixel_count[state]++ == 0)
            lb[state] = last;
        if (last > *p)
        {
            if (last - *p > 128)
                state ^= 1;
        }
        else if (*p - last > 128)
            state ^= 1;
        last = *p++;
    }
    topo_last = pixel_count[0] > pixel_count[1] ? lb[0] : lb[1];
}

#ifdef TOPO_ASM
#define validate_row topo_validate_row
#else
static void
validate_row (void)
{
    ph_s8 *p = topo_row, last = topo_last;
    ph_u8 i;

    for (i = topo_w; i; --i, ++p)
    {
        if (last > *p)
        {
            if (last - *p > 128)
                *p = last;
        }
        else if (*p - last > 128)
            *p = last;
        last = *p;
    }
    topo_last = last;
}
#endif

/* --- GeneratePlanetSurface ------------------------------------------ */

/* a crater's size (GeneratePlanetSurface) */
#ifndef TOPO_ASM
static ph_u8
crater_size (ph_u16 w)
{
    switch (HIBYTE (w) & 31)
    {
        case 0:
            return (ph_u8) (LOBYTE (w) % (H >> 2) + (H >> 2));
        case 1:
        case 2:
        case 3:
        case 4:
            return (ph_u8) (LOBYTE (w) % (H >> 3) + (H >> 3));
        default:
            return (ph_u8) (LOBYTE (w) % (H >> 4) + 4);
    }
}
#endif

#define NONE 0xFF

/* each crater radius's spans (crater_size: 17 at most), + 1: a radius
 * walked once (its spans depend on it alone).  The same map: the spans
 * were walked for each crater, and no world of the game filled
 * TOPO_SPANS (make topo-check), so none was left out */
SHARED ph_u16 topo_walked[(H >> 2) + 1];
#define walked topo_walked

#ifdef TOPO_ASM
SHARED ph_u16 topo_at;              /* the spans' next place          */

/* a radius not walked before (topo_c64.s topo_craters_init): its spans
 * at topo_at; 1 if they do not fit (the crater left out) */
ph_u8 __fastcall__
topo_walk (crater *c)
{
    if (crater_walk (c, topo_at))
        return 1;
    walked[c->half] = (ph_u16) (topo_at + 1);
    topo_at = (ph_u16) (topo_at + ((c->half + 1) << 1));
    return 0;
}
#endif

/* TFB_SeedRandom (game/sysgen64.c's: the LANDER program's overlay has
 * no generator to take it from) */
static ph_u32
seed_random (ph_u32 s)
{
    ph_u32 old = g_uqm.seed;

    if (!s)
        s = 1;
    else if (s > 2147483647uL)
        s -= 2147483647uL;
    g_uqm.seed = s;
    return old;
}

/* (the full map's or the half map's generate; the host's both) */
#if !defined (TOPO_HALF)
#define HALF 0
#define generate topo_generate
#define GEN_ARG
#elif defined (TOPO_HALF_ONLY)
#define HALF 1
#define generate topo_half
#define GEN_ARG
#else
#define HALF half
#define GEN_ARG , ph_u8 half
#endif

#ifdef TOPO_HALF
/* MakeGasGiant's bands, the half map's rows (its random numbers: each
 * band edge's DeltaTopography (50 faults, 2 each) drawn, not made) */
static void
gas_giant (ph_u8 num_bands, topo_row_fn row_fn)
{
#define NUM_BAND_COLORS 4
    ph_u8 band_height, band_bump, i, k, y, last_y, next_y, cur_y;
    ph_s8 band_error;
    ph_u8 band_delta;
    ph_u16 lo, hi;
    ph_u32 r;

    band_height = (ph_u8) (H / num_bands);
    band_bump = (ph_u8) (H % num_bands);
    band_error = (ph_s8) (num_bands >> 1);
    band_delta = (ph_u8) (((LOWORD (TFB_Random ()) & (NUM_BAND_COLORS - 1))
            << RANGE_SHIFT) + (1 << (RANGE_SHIFT - 1)));
    last_y = next_y = 0;
    y = 0;                          /* the half rows made */
    for (i = num_bands; i > 0; --i)
    {
        r = TFB_Random ();
        lo = LOWORD (r);
        hi = HIWORD (r);
        next_y = (ph_u8) (next_y + band_height);
        if ((band_error = (ph_s8) (band_error - band_bump)) < 0)
        {
            ++next_y;
            band_error = (ph_s8) (band_error + num_bands);
        }
        if (i == 1)
            cur_y = H;
        else
        {
            cur_y = (ph_u8) (next_y + ((band_height - 2) >> 1)
                    - (LOBYTE (hi) % (band_height - 2) + 1));
            for (k = 0; k < 100; ++k)
                TFB_Random ();
        }
        /* its rows: last_y .. cur_y - 1, the even ones */
        memset (topo_row, (ph_s8) band_delta, TOPO_HW);
        for (; (ph_u8) (y << 1) < cur_y; ++y)
            row_fn (y, topo_row);
        last_y = cur_y;
        band_delta = (ph_u8) ((band_delta + ((((LOBYTE (lo) & 1) << 1) - 1)
                << RANGE_SHIFT)) & ((1 << RANGE_SHIFT) * NUM_BAND_COLORS
                - 1));
    }
    (void) last_y;
}
#endif

#if defined (TOPO_HALF) && !defined (TOPO_HALF_ONLY)
static
#endif
ph_u8
generate (ph_u32 seed, ph_u8 type, void *work_a, void *work_b,
        topo_row_fn row_fn GEN_ARG)
{
#ifdef TOPO_HALF_ONLY
    const ph_u16 *t = topo_t;
#else
    const ph_u16 *t = plan_topo[type];
#endif
    ph_u8 algo = (ph_u8) t[4];
    ph_u32 old_seed;
    ph_u16 at;
    ph_u8 y;
    ph_u8 bad = 0;
#ifndef TOPO_ASM
    ph_u16 lo;
    ph_u8 i, cw, cx, cy;
    ph_u8 top, k, dist;
    ph_s8 rim;
    const ph_u8 *sp;
    crater *c;
#endif

    topo_flt = (fault *) work_a;
#ifdef TOPO_HALF_ONLY
    /* ORBIT's overlay (game/orbtopo64.c): work A the faults' chunks of
     * 256 (topo_c64.s: 10 pages each), then the craters and their spans
     * (tools/topocheck -2: 6,744 bytes at most); work B the sums; the
     * row topo_row (the caller's) */
    (void) type;
    topo_crt = (crater *) ((ph_u8 *) work_a
            + (ph_u16) ((t[0] + 255) >> 8) * (10u * 256));
    topo_spans = (ph_u8 *) (topo_crt + t[2]);
    topo_acc = (ph_i16 *) work_b;
#else
    topo_inc = (ph_u8 *) (topo_flt + TOPO_MAX_FAULTS);
    topo_acc = (ph_i16 *) work_b;
    topo_crt = (crater *) ((ph_u8 *) work_b + TOPO_ACC);
    topo_spans = (ph_u8 *) (topo_crt + TOPO_MAX_CRATERS);
    topo_row = (ph_s8 *) (topo_spans + TOPO_SPANS);
#endif
#ifdef TOPO_ASM
    topo_asm_init ();               /* (the addresses into its code) */
#endif

    old_seed = seed_random (seed);
#ifdef TOPO_HALF
#ifndef TOPO_HALF_ONLY
    topo_w = (ph_u8) (half ? TOPO_HW : W);
#endif
    if (algo == GAS_GIANT_ALGO)
    {
        gas_giant ((ph_u8) t[0], row_fn);
        seed_random (old_seed);
        return 0;
    }
#endif
    topo_depth = (ph_u8) t[1];
    faults_init (t[0], (ph_i16) t[1]);
    /* the craters (each its two random numbers), listed by first row */
    memset (topo_first, NONE, sizeof topo_first);
    n_craters = (ph_u8) t[2];
    memset (walked, 0, sizeof walked);
#ifdef TOPO_ASM
    topo_at = 0;
    bad = topo_craters_init (n_craters);
    at = topo_at;
#else
    at = 0;
    for (i = 0, c = topo_crt; i < n_craters; ++i, ++c)
    {
        lo = LOWORD (TFB_Random ());
        cw = crater_size (lo);
        lo = LOWORD (TFB_Random ());
        cx = (ph_u8) (HIBYTE (lo) % (W - cw));
        cy = (ph_u8) (LOBYTE (lo) % (H - cw));
        c->half = (ph_u8) (cw >> 1);
        c->a = (ph_u8) (cx + c->half);
        c->b = (ph_u8) (cy + c->half);
        if (walked[c->half])        /* (a radius walked before) */
            c->span = (ph_u16) (walked[c->half] - 1);
        else
        {
            if (crater_walk (c, at))
            {
                bad = 1;
                c->half = 0xFF;     /* (left out) */
                continue;
            }
            walked[c->half] = (ph_u16) (at + 1);
            at = (ph_u16) (at + ((c->half + 1) << 1));
        }
        c->next = topo_first[cy];
        topo_first[cy] = i;
    }
#endif
    topo_spans_used = at;

#ifndef TOPO_ASM
    rim = (ph_s8) (topo_depth << 2);
#endif
    topo_dith_i = 0;
    topo_nact = 0;
#ifdef TOPO_HALF_ONLY
    for (y = 0; y < topo_h; ++y)
#else
    for (y = 0; y < H; ++y)
#endif
    {
        if (topo_nf)
        {
#if defined (TOPO_ASM) && defined (TOPO_HALF)
            /* the half map: the lines two rows a step from row 2 on
             * (topo_c64.s), the odd rows not summed */
            if (!HALF || y < 2 || !(y & 1))
                faults_row ();
            if (HALF && y == 1)
                topo_faults_double ();
#else
            faults_row ();
#endif
        }
        else
            memset (topo_row, 0, W);
#ifdef TOPO_ASM
#ifdef TOPO_HALF
        topo_cr_skip = (ph_u8) (HALF && (y & 1));  /* (a row left out) */
#endif
        topo_craters_row (y);
#else
        /* the craters starting here join the ones still on */
        for (k = topo_first[y]; k != NONE; k = topo_crt[k].next)
            topo_act[topo_nact++] = k;
        for (i = 0; i < topo_nact; )
        {
            c = &topo_crt[topo_act[i]];
            top = (ph_u8) (c->b - c->half);
            dist = (ph_u8) (y < c->b ? c->b - y : y - c->b);
            sp = topo_spans + c->span + (dist << 1);
            crater_span ((ph_i16) (c->a - sp[0]), (ph_i16) (c->a + sp[0]),
                    sp[1], rim, (ph_s8) -rim);
            if (y == (ph_u8) (top + (c->half << 1)))
                topo_act[i] = topo_act[--topo_nact];      /* (its last row) */
            else
                ++i;
        }
#endif
#ifdef TOPO_HALF
        if (HALF)
        {
            /* (an odd row: its sums and craters are the next even
             * row's to write over) */
            if (y & 1)
                continue;
#ifdef TOPO_ASM
            topo_compact ();
#else
            for (i = 0; i < TOPO_HW; ++i)
                topo_row[i] = topo_row[i << 1];
#endif
        }
#endif
        if (algo == CRATERED_ALGO)
            dither_row ();
        if (y == 0)
            validate_init ();
        validate_row ();
        row_fn ((ph_u8) (HALF ? y >> 1 : y), topo_row);
    }
    seed_random (old_seed);
    return bad;
}

#if defined (TOPO_HALF) && !defined (TOPO_HALF_ONLY)
ph_u8
topo_generate (ph_u32 seed, ph_u8 type, void *work_a, void *work_b,
        topo_row_fn row_fn)
{
    return generate (seed, type, work_a, work_b, row_fn, 0);
}

ph_u8
topo_half (ph_u32 seed, ph_u8 type, void *work_a, void *work_b,
        topo_row_fn row_fn)
{
    return generate (seed, type, work_a, work_b, row_fn, 1);
}
#endif
#undef generate

#if !defined (PRG_LANDER) && !defined (TOPO_HALF_ONLY)
ph_i16
topo_base (ph_u8 type)
{
    return (ph_i16) plan_topo[type][3];
}
#endif
