/*
 *  text64.c - text on the 40-column character screen (see text64.h):
 *  the VIC set-up of bank 3 with the font, printing, the ships' short
 *  names.  Shared by every mode program (C64FULLUQMPORT.md §5.1): the
 *  battle renderer (render64.c) and the menus use it.
 *
 *  The C64 build has the printing kernels in 6502 (text_c64.s); the C
 *  here is their reference and the host's.
 *
 *  Strict C89.
 */

#ifdef __CC65__
#pragma static-locals (on)
#endif

#include "text64.h"
#include "display.h"
#define FONT64_DATA
#include "data/font64.h"

#include <string.h>

const char *const r64_short_names[B64_ROWS] =
{
    "EARTHLNG", "SPATHI", "ARILOU", "YEHAT",
    "SHOFIXTI", "ILWRATH", "MYCON", "UR-QUAN",
    "ANDROSYN", "CHENJESU", "CHMMR", "DRUUGE", "KOHR-AH", "MELNORME",
    "MMRNMHRM", "ORZ", "PKUNK", "SLYLANDR", "SUPOX", "SYREEN",
    "THRADASH", "UMGAH", "UTWIG", "VUX", "ZOQFOTPK", "FLAGSHIP"
#ifndef PRG_MELEE
    , "SA-MATRA"
#endif
};

#if !(defined (__CC65__) && defined (UQM_CAMP))  /* (UQM64's BATTLE: unused, C64FULLUQMPORT.md section 5.6) */
const char *r64_short_name (ph_u8 type)
{
    return r64_short_names[type];
}
#endif

/* ---------------------------------------------------------------------- */
/*  text                                                                    */
/* ---------------------------------------------------------------------- */

#ifndef __CC65__                        /* C64: text_c64.s */
/* ASCII (host) or cc65's PETSCII string literals (C64: 'A' = $C1) to
 * screen codes of our charset */
static ph_u8 screen_code (char c)
{
    ph_u8 u = (ph_u8) c;
    if (u >= 0xC1 && u <= 0xDA) return (ph_u8) (u - 0xC0);
    if (u >= 64 && u < 96) return (ph_u8) (u - 64);
    if (u >= 97 && u < 123) return (ph_u8) (u - 96);
    if (u >= 32 && u < 64) return u;
    return 32;
}
#endif

#ifndef __CC65__                        /* C64: text_c64.s */
void r64_put_text (ph_u16 screen, ph_u8 cx, ph_u8 cy, const char *s,
        ph_u8 color)
{
    ph_u16 off = (ph_u16) (cy * 40 + cx);
    while (*s && cx < 40)
    {
        disp_poke ((ph_u16) (screen + off), screen_code (*s));
        disp_poke ((ph_u16) (0xD800 + off), color);
        ++s;
        ++off;
        ++cx;
    }
}
#endif

#ifndef __CC65__                        /* C64: text_c64.s */
void r64_print (ph_u8 cx, ph_u8 cy, const char *s, ph_u8 color)
{
    r64_put_text (R64_SCREEN_A, cx, cy, s, color);
}
#endif

void r64_print_centered (ph_u8 cy, const char *s, ph_u8 color)
{
    ph_u8 n = (ph_u8) strlen (s);
    r64_print ((ph_u8) ((40 - n) >> 1), cy, s, color);
}

#ifndef __CC65__                        /* C64: text_c64.s */
/* decimal without division (cc65's 16-bit divide is slow) */
static const ph_u16 g_pow10[5] = { 10000, 1000, 100, 10, 1 };

static void num_to_str (char *buf, ph_u16 n, ph_u8 width)
{
    char tmp[5];
    ph_u8 i = 0, j = 0, k;
    for (k = 0; k < 5; ++k)
    {
        ph_u16 p = g_pow10[k];
        char dgt = '0';
        while (n >= p)
        {
            n = (ph_u16) (n - p);
            ++dgt;
        }
        if (dgt != '0' || i || k == 4)
            tmp[i++] = dgt;             /* most significant first */
    }
    while ((ph_u8) (i + j) < width)
        buf[j++] = ' ';
    for (k = 0; k < i; ++k)
        buf[j++] = tmp[k];
    buf[j] = 0;
}

void r64_print_num (ph_u8 cx, ph_u8 cy, ph_u16 n, ph_u8 width, ph_u8 color)
{
    char buf[8];
    num_to_str (buf, n, width);
    r64_print (cx, cy, buf, color);
}
#endif

#ifndef __CC65__                        /* C64: text_c64.s */
void r64_fill_screen (ph_u16 screen, ph_u8 code, ph_u8 color)
{
    ph_u16 i;
    for (i = 0; i < 1000; ++i)
    {
        disp_poke ((ph_u16) (screen + i), code);
        disp_poke ((ph_u16) (0xD800 + i), color);
    }
}
#endif

void r64_clear (void)
{
    r64_fill_screen (R64_SCREEN_A, 32, C_WHITE);
}


/* VIC bank 3, black screen, hires characters, sprites off, the font in
 * the character set (the rest of it cleared) */
void r64_text_init (void)
{
    ph_u16 i;

    disp_poke (0xD011, 0x0B);                 /* blank while setting up */
    /* CIA #2 port A: bits 0-1 select the VIC bank, %00 = bank 3 */
    disp_poke (0xDD02, (ph_u8) (disp_peek (0xDD02) | 0x03));
    disp_poke (0xDD00, (ph_u8) (disp_peek (0xDD00) & 0xFC));
    disp_poke (0xD020, C_BLACK);
    disp_poke (0xD021, C_BLACK);
    disp_poke (0xD016, 0xC8);                 /* hires, 40 columns */
    disp_poke (0xD015, 0);                    /* sprites off */
    disp_poke (0xD017, 0);
    disp_poke (0xD01B, 0);
    disp_poke (0xD01C, 0);
    disp_poke (0xD01D, 0);

    for (i = 0; i < FONT64_NUM * 8; ++i)
        disp_poke ((ph_u16) (R64_CHARSET + i), font64[i]);
    for (; i < 2048; ++i)
        disp_poke ((ph_u16) (R64_CHARSET + i), 0);
}

void r64_text_mode (void)
{
    disp_poke (0xD015, 0);
    disp_poke (0xD016, 0xC8);                 /* hires (a picture: mc) */
    disp_poke (0xD018, 0x02);                 /* screen A, charset $C800 */
    r64_clear ();
    disp_poke (0xD011, 0x1B);
}
