#!/usr/bin/env python3
"""mkplan.py - UQM's planet data for the C64 (C64FULLUQMPORT.md section
7.6): what generating a solar system needs (game/sysgen64.c).

  plan_frame[NUMBER_OF_PLANET_TYPES]   planets/plandata.c planet_array:
                    the type byte (size, algorithm, colour), the base
                    tectonics, atmosphere and density, the useful
                    elements (type, density) x NUM_USEFUL_ELEMENTS
  plan_dist[6][NUMBER_OF_PLANET_TYPES] planets/orbits.c: the chance of a
                    world type around a star colour (BLUE_BODY ..
                    YELLOW_BODY)
  disc_count[DISC_COUNT]  the number of strings of each lander
                    discovery report (DISC_*, the order of
                    tools/sysoracle/sysside.h's SYS_STR_*)
  plan_elem_cat[NUMBER_OF_ELEMENTS]  plandata.c element_array: each
                    element's category (COMMON .. EXOTIC), for the
                    mineral scan's colours (with PLAN64_ELEM)
  plan_topo[NUMBER_OF_PLANET_TYPES][5]  planet_array's map parameters
                    (num_faults, fault_depth, num_blemishes,
                    base_elevation, and PLANALGO (Type): game/topo64.c),
                    with PLAN64_TOPO
  PLAN_LIFE_MOVING  planets/lander.c CreatureData: a bit for each
                    creature type that moves (SPEED_MASK), whose scan
                    node GeneratePlanetSide puts at random

and the constants: the world types, sizes, densities and atmospheres,
the orbits' radii, the scan types, the conversations (commglue.h), what
the special generators use.

Nothing is parsed for its value: the tables and names are compiled on
the host with UQM's own headers (and the evoracle stubs) and dumped, so
the values are UQM's exactly.  Needs cc.

usage: tools/mkplan.py UQM_DIR OUT.h
"""
import os
import re
import subprocess
import sys
import tempfile

# the discovery reports, in sysside.h's order
DISC = ["ANDROSYNTH_RUINS", "AQUA", "BEAST", "BOMB", "BURV_BCS",
        "BURV_RUINS", "CHMMR_BASE", "DRUUGE_RUINS", "EGG_CASE", "MAIDENS",
        "MOONBASE", "PKUNK_RUINS", "RUINS", "SPAPLUTO", "SUN_DEVICE",
        "SUPOX_RUINS", "TAALO_DEVICE", "UMGAH_BCS", "VAULT", "WRECK"]

# single constants (planets.h, plandata.h, sundata.h, lifeform.h, ...)
CONSTS = """
    WORLD_TYPE_SPECIAL PLANET_SHIELDED HIERARCHY_STARBASE SA_MATRA
    PLAN_SIZE_MASK SMALL_ROCKY_WORLD LARGE_ROCKY_WORLD GAS_GIANT
    PLAN_ALGO_MASK TOPO_ALGO CRATERED_ALGO GAS_GIANT_ALGO
    GAS_DENSITY LIGHT_DENSITY LOW_DENSITY NORMAL_DENSITY HIGH_DENSITY
    SUPER_DENSITY LIGHT MEDIUM HEAVY
    THIN_ATMOSPHERE NORMAL_ATMOSPHERE THICK_ATMOSPHERE
    SUPER_THICK_ATMOSPHERE GAS_GIANT_ATMOSPHERE EARTH_ATMOSPHERE
    COLD_THRESHOLD HOT_THRESHOLD
    EARTH_RADIUS MIN_PLANET_RADIUS MAX_PLANET_RADIUS MIN_MOON_RADIUS
    MOON_DELTA MAX_PLANETS MAX_MOONS MAP_WIDTH MAP_HEIGHT
    DWARF_ENERGY GIANT_ENERGY SUPERGIANT_ENERGY
    DWARF_ROCK_DIST DWARF_GASG_DIST GIANT_ROCK_DIST GIANT_GASG_DIST
    SUPERGIANT_ROCK_DIST SUPERGIANT_GASG_DIST
    NUM_USEFUL_ELEMENTS NUM_CREATURE_TYPES MAX_LIFE_VARIATION
    NUM_RACE_RUINS MINERAL_SCAN ENERGY_SCAN BIOLOGICAL_SCAN NUM_SCAN_TYPES
    MATCH_PLANET MAX_GENERATED_PLANETS
    INFINITE_FLEET MAX_SHIPS_PER_SIDE
    CHECK_ABORT CHECK_LOAD END_INTERPLANETARY
    NUMBER_OF_ELEMENTS NUM_ELEMENT_CATEGORIES NUM_SPECIAL_CREATURE_TYPES
""".split()


def read(path):
    return open(path, encoding="utf-8").read()


def enum_names(src, first):
    """the names of the enum { ... } that contains `first`"""
    m = re.search(r"\benum\s*\{([^}]*\b%s\b[^}]*)\}" % first, src)
    if not m:
        sys.exit("mkplan: no enum with %s" % first)
    body = re.sub(r"/\*.*?\*/|//[^\n]*", "", m.group(1), flags=re.S)
    return [n for n in re.findall(r"^\s*([A-Z_][A-Z0-9_]*)", body, re.M)]


def strings_count(uqm, res):
    """the number of strings of resource `res` (uqm.rmp, "#(" lines)"""
    rmp = read(os.path.join(uqm, "content/uqm.rmp"))
    m = re.search(r"^%s = STRTAB:(\S+)" % re.escape(res), rmp, re.M)
    if not m:
        sys.exit("mkplan: no string table %s" % res)
    t = read(os.path.join(uqm, "content", m.group(1)))
    return len(re.findall(r"^#\(", t, re.M))


def main():
    uqm, dst = sys.argv[1:]
    src = os.path.join(uqm, "src")
    u = os.path.join(src, "uqm")
    stub = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                        "evoracle/stub")
    ph = read(os.path.join(u, "planets/plandata.h"))
    worlds = enum_names(ph, "OOLITE_WORLD")
    convs = enum_names(read(os.path.join(u, "commglue.h")),
                       "ARILOU_CONVERSATION")
    orbits = read(os.path.join(u, "planets/orbits.c"))
    # the distribution functions and the defines before FillOrbits
    dist = orbits[orbits.index("enum\n{\n\tPLANET_NEVER"):
                  orbits.index("void\nFillOrbits")]
    # CreatureData's initialiser (lander.c), compiled below as it is
    lander = read(os.path.join(u, "planets/lander.c"))
    m = re.search(r"const LIFEFORM_DESC CreatureData\[\] =\s*(\{.*?\n\});",
                  lander, re.S)
    if not m:
        sys.exit("mkplan: no CreatureData in lander.c")
    creatures = m.group(1)
    istr = read(os.path.join(u, "istrtab.h"))
    res = {}
    for d in DISC:
        m = re.search(r'#define %s_STRTAB "([^"]+)"' % d, istr)
        if not m:
            sys.exit("mkplan: no %s_STRTAB" % d)
        res[d] = m.group(1)

    names = worlds + CONSTS + convs
    prints = "\n".join('    printf ("C %s %%ld\\n", (long) (%s));' % (n, n)
                       for n in names)
    prog = r"""
#include "planets/planets.h"
#include "planets/lifeform.h"
#include "planets/sundata.h"
#include "planets/elemdata.h"
#include "build.h"
#include "races.h"
#include "commglue.h"
#include "globdata.h"
#include <stdio.h>
%s
#define MAX_GENERATED_PLANETS 10
int ScreenWidth = 320, ScreenHeight = 240;  /* UQM's own resolution */
extern const PlanetFrame planet_array[];
extern const BYTE element_array[];
static const LIFEFORM_DESC creatures[] = %s;
int main (void)
{
    int i, j;
%s
    for (i = 0; i < NUMBER_OF_ELEMENTS; ++i)
        printf ("E %%d\n", element_array[i]);
    for (i = 0; i < (int) (sizeof creatures / sizeof creatures[0]); ++i)
        printf ("L %%d\n", creatures[i].Attributes & SPEED_MASK);
    for (i = 0; i < NUMBER_OF_PLANET_TYPES; ++i)
    {
        const PlanetFrame *f = &planet_array[i];
        printf ("F %%d %%d %%d", f->Type, f->BaseTectonics,
                f->AtmoAndDensity);
        for (j = 0; j < NUM_USEFUL_ELEMENTS; ++j)
            printf (" %%d %%d", f->UsefulElements[j].ElementType,
                    f->UsefulElements[j].Density);
        printf ("\n");
        printf ("T %%d %%d %%d %%d %%d\n", f->num_faults, f->fault_depth,
                f->num_blemishes, f->base_elevation,
                PLANALGO (f->Type));
        printf ("D %%d %%d %%d %%d %%d %%d\n", BlueDistribution (i),
                GreenDistribution (i), OrangeDistribution (i),
                RedDistribution (i), WhiteDistribution (i),
                YellowDistribution (i));
    }
    printf ("O %%d %%d %%d %%d %%d %%d\n", BLUE_BODY, GREEN_BODY, ORANGE_BODY,
            RED_BODY, WHITE_BODY, YELLOW_BODY);
    return 0;
}
""" % (dist, creatures, prints)
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "p.c")
        open(c, "w").write(prog)
        exe = os.path.join(d, "p")
        r = subprocess.run(["cc", "-w", "-I", stub, "-I", src, "-I", u,
                            "-o", exe, c, os.path.join(u, "plandata.c")],
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit("mkplan: the dump does not compile:\n" +
                     "\n".join(r.stderr.split("\n")[:16]))
        out = subprocess.check_output([exe]).decode().split("\n")
    consts = []
    frames = []
    dists = []
    elems = []
    moving = []
    topo = []
    for l in out:
        f = l.split()
        if not f:
            continue
        if f[0] == "C":
            consts.append((f[1], int(f[2])))
        elif f[0] == "F":
            frames.append([int(x) for x in f[1:]])
        elif f[0] == "D":
            dists.append([int(x) for x in f[1:]])
        elif f[0] == "T":
            topo.append([int(x) for x in f[1:]])
        elif f[0] == "E":
            elems.append(int(f[1]))
        elif f[0] == "L":
            moving.append(int(f[1]) != 0)
        elif f[0] == "O":
            if [int(x) for x in f[1:]] != list(range(6)):
                sys.exit("mkplan: the star colours are not 0..5")
    cv = dict(consts)
    n = cv["NUMBER_OF_PLANET_TYPES"]
    if len(frames) != n or len(dists) != n:
        sys.exit("mkplan: %d frames, %d types" % (len(frames), n))
    counts = [strings_count(uqm, res[x]) for x in DISC]
    if len(elems) != cv["NUMBER_OF_ELEMENTS"]:
        sys.exit("mkplan: %d elements" % len(elems))
    if len(moving) != cv["NUM_CREATURE_TYPES"] + \
            cv["NUM_SPECIAL_CREATURE_TYPES"] or len(moving) > 32:
        sys.exit("mkplan: %d creature types" % len(moving))
    mov = sum(1 << i for i, x in enumerate(moving) if x)

    L = ["/* plan64.h - UQM's planet data (planets/plandata.c, orbits.c,",
         " * the constants of planets/), generated by tools/mkplan.py: do",
         " * not edit. */",
         "#ifndef PLAN64_H", "#define PLAN64_H", "",
         "/* the world types (data_index) */"]
    for nm in worlds:
        L.append("#define %-28s %d" % (nm, cv[nm]))
    # each table row's comment: the type's own name (not an alias such
    # as FIRST_ROCKY_WORLD, the enum's markers for the ranges)
    tname = {}
    for nm in worlds:
        if not re.match(r"(FIRST|LAST|NUMBER_OF)_", nm):
            tname.setdefault(cv[nm], nm)
    L += ["", "/* sizes, densities, orbits, scans, ... */"]
    for nm in CONSTS:
        if nm in worlds:
            continue
        v = cv[nm]      # cc65's int is 16 bits: the big ones unsigned
        L.append("#define %-28s %s" % (nm, "%du" % v if v > 32767 else v))
    L += ["", "/* the conversations (commglue.h CONVERSATION) */"]
    for nm in convs:
        L.append("#define %-28s %d" % (nm, cv[nm]))
    L += ["", "/* the lander's discovery reports (istrtab.h): 0 none */"]
    for i, x in enumerate(DISC):
        L.append("#define DISC_%-23s %d" % (x, i + 1))
    L += ["#define DISC_COUNT %d" % (len(DISC) + 1), "",
          "/* planet_array (PlanetFrame, the generating part) */",
          "typedef struct plan64", "{",
          "    ph_u8 type;           /* size | algorithm, colour << 4 */",
          "    ph_u8 tectonics;      /* BaseTectonics */",
          "    ph_u8 atmo_density;   /* density | atmosphere << 4 */",
          "    ph_u8 elem[NUM_USEFUL_ELEMENTS][2]; /* ElementType, Density */",
          "} plan64;", "",
          "#define PLANSIZE(type) ((ph_u8) ((type) & PLAN_SIZE_MASK))", "",
          "#ifdef PLAN64_DATA",
          "const plan64 plan_frame[NUMBER_OF_PLANET_TYPES] = {"]
    for i, f in enumerate(frames):
        el = ", ".join("{ %d, %d }" % (f[3 + 2 * j], f[4 + 2 * j])
                       for j in range(cv["NUM_USEFUL_ELEMENTS"]))
        L.append("    { %d, %d, %d, { %s } },  /* %s */"
                 % (f[0], f[1], f[2], el, tname.get(i, "?")))
    L += ["};", "",
          "/* [star colour][world type]: orbits.c's *Distribution () */",
          "const ph_u8 plan_dist[6][NUMBER_OF_PLANET_TYPES] = {"]
    for c in range(6):
        row = [dists[i][c] for i in range(n)]
        L.append("    {")
        for i in range(0, n, 15):
            L.append("        " + ", ".join("%3d" % x for x in row[i: i + 15])
                     + ",")
        L.append("    },")
    L += ["};", "",
          "const ph_u8 disc_count[DISC_COUNT] = {",
          "    0, " + ", ".join(str(x) for x in counts), "};",
          "#else",
          "extern const plan64 plan_frame[NUMBER_OF_PLANET_TYPES];",
          "extern const ph_u8 plan_dist[6][NUMBER_OF_PLANET_TYPES];",
          "extern const ph_u8 disc_count[DISC_COUNT];",
          "#endif", "",
          "/* the creature types that move (CreatureData's SPEED_MASK) */",
          "#define PLAN_LIFE_MOVING 0x%08XuL" % mov, "",
          "/* each element's category (element_array) */",
          "#ifdef PLAN64_ELEM",
          "const ph_u8 plan_elem_cat[NUMBER_OF_ELEMENTS] = {"]
    for i in range(0, len(elems), 20):
        L.append("    " + ", ".join(str(x) for x in elems[i: i + 20]) + ",")
    L += ["};", "#else",
          "extern const ph_u8 plan_elem_cat[NUMBER_OF_ELEMENTS];",
          "#endif", "",
          "/* the map's parameters (planet_array: num_faults, fault_depth,",
          " * num_blemishes, base_elevation, PLANALGO (Type)) */",
          "#define PLANALGO(type) ((ph_u8) ((type) & PLAN_ALGO_MASK))",
          "#ifdef PLAN64_TOPO",
          "const ph_u16 plan_topo[NUMBER_OF_PLANET_TYPES][5] = {"]
    if len(topo) != n:
        sys.exit("mkplan: %d map parameters" % len(topo))
    for i, t in enumerate(topo):
        L.append("    { %d, %d, %d, %d, %d },  /* %s */"
                 % (t[0], t[1], t[2], t[3], t[4], tname.get(i, "?")))
    L += ["};", "#else",
          "extern const ph_u16 plan_topo[NUMBER_OF_PLANET_TYPES][5];",
          "#endif", "", "#endif /* PLAN64_H */", ""]
    open(dst, "w").write("\n".join(L))
    print("mkplan: %d world types, %d constants, %d conversations, "
          "%d reports" % (n, len(CONSTS), len(convs), len(DISC)))


main()
