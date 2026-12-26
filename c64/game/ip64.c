/*
 *  ip64.c - the interplanetary pictures (data/ip64.h, tools/mkip.py):
 *  the world types' names are ORBIT's alone, and all it has.
 */

#define IP64_DATA
#ifdef PRG_SOLARSYS
#define IP64_NO_NAMES
#endif
#if defined (__CC65__) && defined (PRG_ORBIT)
#define IP64_NAMES_ONLY             /* (its turning planet instead) */
#endif
#include "data/ip64.h"
