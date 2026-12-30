#!/usr/bin/env python3
"""mkstars.py - UQM's star map for the C64 (C64FULLUQMPORT.md section 7.5):
the 502 stars and the QuasiSpace portals of plandata.c (starmap_array),
and the star names of gamestrings.txt.

The table is not parsed: it is compiled on the host with UQM's own
macros and enums (MAKE_STAR, the star types and colours of
planets/plandata.h, the *_DEFINED special systems of encount.h) and
dumped, so the values are UQM's exactly.  Needs cc.

Output: one header (data/stars64.h) with the constants and, under
#ifdef STARS64_DATA, the data:
  star_table[NUM_STARS]       x, y (0..9999), type (UQM's MAKE_STAR
                              byte), index (the special system, a
                              *_DEFINED or 0), prefix (0 or 1.. of
                              "Alpha".."Xi"), postfix (the name)
  quasi_table[NUM_QUASI]      the same for QuasiSpace
  star_names                  the postfix names (STAR_STRING_COUNT),
                              then the prefixes (STAR_NUMBER_COUNT),
                              each NUL-terminated, with star_name_off[]
                              (not with STARS64_NO_NAMES: a program that
                              needs no names)
  star_clust_post[],          (under #ifdef STARS64_SORTED_DATA: the
  star_clust_n[]              star map's search, game/smsearch64.c)
                              the clusters in UQM's SortStarsOnName
                              order (pstarmap.c compStarName: the names
                              by strcmp, then the prefix), each one's
                              name (postfix) and how many stars it has
                              (at most STAR_CLUST_MAX; in a cluster the
                              stars go by their prefix)

usage: tools/mkstars.py UQM_DIR OUT.h
"""
import os
import re
import subprocess
import sys
import tempfile

STAR_STRING_COUNT = 133         # gamestr.h
STAR_NUMBER_BASE = 133 + 29 + 10 + 133 + 56
STAR_NUMBER_COUNT = 14


def read(path):
    return open(path, encoding="utf-8").read()


def enum_block(src, first):
    """the enum { ... } that contains `first`"""
    m = re.search(r"\benum\s*\{[^}]*\b%s\b[^}]*\};" % first, src)
    if not m:
        sys.exit("mkstars: no enum with %s" % first)
    return m.group(0)


def main():
    uqm, dst = sys.argv[1:]
    u = os.path.join(uqm, "src/uqm")
    pd = read(os.path.join(u, "plandata.c"))
    a = pd.index("STAR_DESC starmap_array[] =")
    b = pd.index("\n};", a)
    table = pd[a: b + 3]
    ph = read(os.path.join(u, "planets/plandata.h"))
    en = read(os.path.join(u, "encount.h"))
    star_enums = enum_block(ph, "DWARF_STAR") + "\n" + enum_block(ph, "BLUE_BODY")
    shifts = []                     # #define STAR_* / MAKE_STAR, with
    cont = False                    # their continuation lines
    for line in ph.split("\n"):
        if cont or re.match(r"#define (STAR_|MAKE_STAR)", line):
            shifts.append(line)
            cont = line.rstrip().endswith("\\")
    shifts = "\n".join(shifts)
    defined = enum_block(en, "SOL_DEFINED")
    prog = """#include <stdio.h>
typedef unsigned char BYTE;
typedef short COORD;
typedef struct { COORD x, y; } POINT;
typedef struct { POINT star_pt; BYTE Type, Index, Prefix, Postfix; } STAR_DESC;
#define MAX_X_UNIVERSE 9999
#define MAX_Y_UNIVERSE 9999
%s
%s
%s
#define UMGAH_DEFINED TALKING_PET_DEFINED
%s
int main (void)
{
    unsigned i;
    for (i = 0; i < sizeof starmap_array / sizeof *starmap_array; i++)
        printf ("%%d %%d %%d %%d %%d %%d\\n", starmap_array[i].star_pt.x,
                starmap_array[i].star_pt.y, starmap_array[i].Type,
                starmap_array[i].Index, starmap_array[i].Prefix,
                starmap_array[i].Postfix);
    return 0;
}
""" % (star_enums, shifts, defined, table)
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "s.c")
        open(c, "w").write(prog)
        exe = os.path.join(d, "s")
        r = subprocess.run(["cc", "-w", "-o", exe, c], capture_output=True,
                           text=True)
        if r.returncode:
            sys.exit("mkstars: the table does not compile:\n" +
                     "\n".join(r.stderr.split("\n")[:12]))
        rows = [tuple(int(x) for x in l.split())
                for l in subprocess.check_output([exe]).decode().split("\n") if l]
    # starmap_array: the stars, an end marker, the QuasiSpace ones, an end
    ends = [i for i, r in enumerate(rows) if r[0] == 9999 * 2]
    stars = rows[:ends[0]]
    quasi = rows[ends[0] + 1: ends[1]]
    if len(stars) != 502:
        sys.exit("mkstars: %d stars, not 502" % len(stars))
    # the names (gamestrings.txt, in order)
    t = read(os.path.join(uqm, "content/base/gamestrings.txt"))
    parts = re.split(r"^#\((.*?)\)\s*$", t, flags=re.M)
    vals = [v.strip("\n") for v in parts[2::2]]
    names = vals[:STAR_STRING_COUNT] + \
        vals[STAR_NUMBER_BASE: STAR_NUMBER_BASE + STAR_NUMBER_COUNT]
    for n in names:
        if not n or any(ord(ch) < 32 or ord(ch) > 126 for ch in n):
            sys.exit("mkstars: a name is not plain ASCII: %r" % n)
    for r in stars + quasi:
        if r[5] >= STAR_STRING_COUNT or r[4] > STAR_NUMBER_COUNT:
            sys.exit("mkstars: a name index out of range: %r" % (r,))
    defs = re.findall(r"^\s*(\w+_DEFINED)\b", defined, re.M)

    L = ["/* stars64.h - UQM's star map (plandata.c, gamestrings.txt),",
         " * generated by tools/mkstars.py: do not edit. */",
         "#ifndef STARS64_H", "#define STARS64_H", "",
         "#define NUM_STARS %d" % len(stars),
         "#define NUM_QUASI %d" % len(quasi),
         "#define MAX_X_UNIVERSE 9999", "#define MAX_Y_UNIVERSE 9999",
         "#define STAR_STRING_COUNT %d" % STAR_STRING_COUNT,
         "#define STAR_NUMBER_COUNT %d" % STAR_NUMBER_COUNT,
         "#define STAR_NAME_PREFIX STAR_STRING_COUNT  /* star_name_off[] */",
         "", "/* star types and colours (planets/plandata.h) */",
         "#define DWARF_STAR 0", "#define GIANT_STAR 1",
         "#define SUPER_GIANT_STAR 2",
         "#define BLUE_BODY 0", "#define GREEN_BODY 1", "#define ORANGE_BODY 2",
         "#define RED_BODY 3", "#define WHITE_BODY 4", "#define YELLOW_BODY 5",
         "#define STAR_TYPE(f) (((f) >> 3) & 3)",
         "#define STAR_COLOR(f) ((f) >> 5)",
         "", "/* special systems (encount.h) */"]
    for i, n in enumerate(defs):
        L.append("#define %-24s %d" % (n, i + 1))
    L += ["#define UMGAH_DEFINED TALKING_PET_DEFINED", "",
          "typedef struct star64", "{",
          "    ph_u16 x, y;                    /* 0..9999 */",
          "    ph_u8 type;                     /* UQM's MAKE_STAR byte */",
          "    ph_u8 index;                    /* *_DEFINED or 0 */",
          "    ph_u8 prefix;                   /* 0, or 1.. Alpha.. */",
          "    ph_u8 postfix;                  /* the name */",
          "} star64;", "",
          "/* game/stars64.c: the RAINBOW_DEFINED stars before star_table[k];",
          " * g_uqm's star record and name from star_table[cur - 1] (the",
          " * system g_uqm.cur_star, for SOLARSYS) */",
          "ph_u8 star_rainbow_before (ph_u16 k);",
          "void uqm_set_star (ph_u16 cur);", "",
          "#ifdef STARS64_DATA"]

    def tab(name, rows):
        L.append("const star64 %s[%d] = {" % (name, len(rows)))
        for r in rows:
            L.append("    { %4d, %4d, %3d, %2d, %2d, %3d }," % r)
        L.append("};")
    tab("star_table", stars)
    tab("quasi_table", quasi)
    blob = []
    offs = []
    for n in names:
        offs.append(len(blob))
        blob += [ord(ch) for ch in n] + [0]
    L.append("#ifndef STARS64_NO_NAMES")
    L.append("const ph_u16 star_name_off[%d] = {" % len(offs))
    for i in range(0, len(offs), 12):
        L.append("    " + ", ".join("%4d" % o for o in offs[i: i + 12]) + ",")
    L.append("};")
    L.append("const char star_names[%d] = {" % len(blob))
    for i in range(0, len(blob), 16):
        L.append("    " + ", ".join("%3d" % x for x in blob[i: i + 16]) + ",")
    # UQM's SortStarsOnName (qsort, compStarName): the postfix names by
    # strcmp (unicode.c utf8StringCompare), then the prefix; with no two
    # stars equal, as qsort's order is then the only one
    def key(i):
        r = stars[i]
        return ([ord(ch) for ch in names[r[5]]], r[4])
    order = sorted(range(len(stars)), key=key)
    for a, b in zip(order, order[1:]):
        if key(a) == key(b):
            sys.exit("mkstars: stars %d and %d sort equal" % (a, b))
        if stars[a][5] != stars[b][5] and names[stars[a][5]] == \
                names[stars[b][5]]:
            sys.exit("mkstars: two postfixes named %r" % names[stars[a][5]])
    L += ["};", "#endif", "#else",
          "extern const star64 star_table[NUM_STARS];",
          "extern const star64 quasi_table[NUM_QUASI];",
          "extern const ph_u16 star_name_off[];",
          "extern const char star_names[];",
          "#endif", "",
          "#ifdef STARS64_SORTED_DATA"]
    runs = []                       # (postfix, stars) in the order
    for v in order:
        if runs and runs[-1][0] == stars[v][5]:
            runs[-1][1] += 1
        else:
            runs.append([stars[v][5], 1])
    if len(set(r[0] for r in runs)) != len(runs) or \
            max(r[1] for r in runs) > 255:
        sys.exit("mkstars: a cluster's stars not together")
    # (a cluster's stars by their prefix, each prefix once: checked
    # above, no two stars sort equal)
    L += ["#define STAR_CLUSTERS %d" % len(runs),
          "#define STAR_CLUST_MAX %d" % max(r[1] for r in runs),
          "const ph_u8 star_clust_post[STAR_CLUSTERS] = {"]
    for i in range(0, len(runs), 16):
        L.append("    " + ", ".join("%3d" % r[0] for r in runs[i: i + 16])
                 + ",")
    L += ["};", "const ph_u8 star_clust_n[STAR_CLUSTERS] = {"]
    for i in range(0, len(runs), 16):
        L.append("    " + ", ".join("%3d" % r[1] for r in runs[i: i + 16])
                 + ",")
    L += ["};", "#endif", "", "#endif /* STARS64_H */", ""]
    open(dst, "w").write("\n".join(L))
    print("mkstars: %d stars, %d QuasiSpace, %d names (%d bytes)"
          % (len(stars), len(quasi), len(names), len(blob)))


main()
