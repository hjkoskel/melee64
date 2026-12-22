#!/usr/bin/env python3
"""mkfleet.py - the races' fleets at the start of a game, as UQM sets them
up (globdata.c InitGameStructures, copyFleetInfo): for each entry of
avail_race_q, in the *_SHIP order of races.h, the FLEET_STUFF of the
race's ship (ships/<race>/<race>.c): the initial strength (the sphere of
influence) and its centre.  C64FULLUQMPORT.md section 7.13.

The FLEET_STUFF initializers are compiled on the host with UQM's
constants (units.h, hyper.h), so the values are UQM's exactly.  The
Yehat rebels copy the Yehat's (and start with no strength); the last
entry is the Ur-Quan probe.  Needs cc.

For the starmap (under FLEET64_NAMES): each race's name on its sphere
(the second string of the ship's strings, content/base/ships/) and its
sphere colour (races.h RACE_COLORS) as a C64 colour (C64_COLOUR).

usage: tools/mkfleet.py UQM_DIR OUT.h
"""
import os
import re
import subprocess
import sys
import tempfile

# avail_race_q: species ARILOU_ID .. KOHR_AH_ID, then the Yehat rebels
# and the Ur-Quan probe (globdata.c); the ship source of each
RACES = [
    ("ARILOU", "arilou/arilou.c"), ("CHMMR", "chmmr/chmmr.c"),
    ("HUMAN", "human/human.c"), ("ORZ", "orz/orz.c"),
    ("PKUNK", "pkunk/pkunk.c"), ("SHOFIXTI", "shofixti/shofixti.c"),
    ("SPATHI", "spathi/spathi.c"), ("SUPOX", "supox/supox.c"),
    ("THRADDASH", "thradd/thradd.c"), ("UTWIG", "utwig/utwig.c"),
    ("VUX", "vux/vux.c"), ("YEHAT", "yehat/yehat.c"),
    ("MELNORME", "melnorme/melnorme.c"), ("DRUUGE", "druuge/druuge.c"),
    ("ILWRATH", "ilwrath/ilwrath.c"), ("MYCON", "mycon/mycon.c"),
    ("SLYLANDRO", "slylandr/slylandr.c"), ("UMGAH", "umgah/umgah.c"),
    ("URQUAN", "urquan/urquan.c"), ("ZOQFOTPIK", "zoqfot/zoqfot.c"),
    ("SYREEN", "syreen/syreen.c"), ("BLACK_URQUAN", "blackurq/blackurq.c"),
    ("YEHAT_REBEL", "yehat/yehat.c"), ("URQUAN_DRONE", "probe/probe.c"),
]


# the ship strings of each entry (content/base/ships/), "" for none
STRINGS = [
    "arilou/skiff", "chmmr/avatar", "human/cruiser", "orz/nemesis",
    "pkunk/fury", "shofixti/scout", "spathi/eluder", "supox/blade",
    "thraddash/torch", "utwig/jugger", "vux/intruder", "yehat/terminator",
    "melnorme/trader", "druuge/mauler", "ilwrath/avenger", "mycon/podship",
    "slylandro/probe", "umgah/drone", "urquan/dreadnought",
    "zoqfotpik/stinger", "syreen/penetrator", "kohrah/marauder",
    "yehat/terminator", "",
]

# RACE_COLORS (RGB15, dark hues for a black background) as C64 colours:
# by hue, light enough to see (nearest-colour matching gives brown and
# dark grey for half of them)
C64_COLOUR = {
    (0x00, 0x00, 0x00): 0,      # Chmmr, Shofixti, Syreen: no sphere
    (0x00, 0x00, 0x10): 6,      # dark blue: Arilou, VUX
    (0x00, 0x01, 0x1F): 14,     # blue: Earthling
    (0x0E, 0x00, 0x0E): 4,      # purple: Orz, Ilwrath, Mycon
    (0x00, 0x06, 0x08): 3,      # teal: Pkunk, Thraddash, Utwig, Melnorme
    (0x0C, 0x05, 0x00): 8,      # orange: Spathi, Supox, Slylandro
    (0x0A, 0x00, 0x11): 4,      # violet: Yehat, Umgah
    (0x0F, 0x00, 0x00): 2,      # red: Druuge, Zoq-Fot-Pik
    (0x00, 0x08, 0x00): 5,      # green: Ur-Quan
    (0x06, 0x06, 0x06): 12,     # grey: Kohr-Ah
    (0x14, 0x07, 0x1F): 14,     # light violet: the Yehat rebels
}


def race_colours(u):
    src = open(os.path.join(u, "races.h")).read()
    body = src[src.index("#define RACE_COLORS"):]
    cols = re.findall(r"MAKE_RGB15_INIT \((0x[0-9A-Fa-f]+), (0x[0-9A-Fa-f]+), "
                      r"(0x[0-9A-Fa-f]+)\)", body)
    out = []
    for c in cols:
        rgb = tuple(int(x, 16) for x in c)
        if rgb not in C64_COLOUR:
            sys.exit("mkfleet: no C64 colour for RACE_COLORS %s" % (rgb,))
        out.append(C64_COLOUR[rgb])
    return out


def race_name(content, ship):
    if not ship:
        return ""
    lines = [l.rstrip("\n") for l in
             open(os.path.join(content, "ships", ship + ".txt"))]
    texts = [lines[i + 1] for i, l in enumerate(lines) if l.startswith("#(")]
    return texts[1]


def fleet_stuff(src):
    """the text of the { FLEET_STUFF } initializer"""
    i = src.index("/* FLEET_STUFF */")
    a = src.rindex("{", 0, i)
    depth = 0
    for j in range(a, len(src)):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[a: j + 1]
    sys.exit("mkfleet: an unclosed FLEET_STUFF")


def main():
    uqm, dst = sys.argv[1:]
    u = os.path.join(uqm, "src/uqm")
    units = open(os.path.join(u, "units.h")).read()
    consts = re.findall(r"^#define (SPHERE_RADIUS_INCREMENT|MAX_FLEET_STRENGTH"
                        r"|MAX_X_UNIVERSE|MAX_Y_UNIVERSE)\s+(.*)$", units, re.M)
    prog = ["#include <stdio.h>",
            "typedef unsigned short COUNT;",
            "typedef struct { short x, y; } POINT;",
            "typedef struct { COUNT strength; POINT known_loc; } FLEET_STUFF;",
            "#define INFINITE_RADIUS ((COUNT) ~0)"]
    prog += ["#define %s %s" % c for c in consts]
    for i, (name, path) in enumerate(RACES):
        src = open(os.path.join(u, "ships", path)).read()
        src = re.sub(r"/\*.*?\*/", " ", src.replace("/* FLEET_STUFF */", "@@F@@"),
                     flags=re.S).replace("@@F@@", "/* FLEET_STUFF */")
        prog.append("static FLEET_STUFF f%d = %s;" % (i, fleet_stuff(src)))
    prog.append("int main (void) {")
    for i in range(len(RACES)):
        prog.append('printf ("%%u %%d %%d\\n", f%d.strength, f%d.known_loc.x, '
                    'f%d.known_loc.y);' % (i, i, i))
    prog.append('printf ("%d %d\\n", SPHERE_RADIUS_INCREMENT, MAX_FLEET_STRENGTH);')
    prog.append("return 0; }")
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "f.c")
        open(c, "w").write("\n".join(prog))
        exe = os.path.join(d, "f")
        r = subprocess.run(["cc", "-w", "-o", exe, c], capture_output=True, text=True)
        if r.returncode:
            sys.exit("mkfleet: does not compile:\n" + r.stderr[:2000])
        out = subprocess.check_output([exe]).decode().split("\n")
    rows = [tuple(int(x) for x in l.split()) for l in out[:len(RACES)]]
    inc, maxs = (int(x) for x in out[len(RACES)].split())
    L = ["/* fleet64.h - the races' fleets at the start (UQM's FLEET_STUFF of",
         " * each ship, globdata.c), generated by tools/mkfleet.py: do not",
         " * edit.  In the order of avail_race_q (the *_SHIP indexes). */",
         "#ifndef FLEET64_DATA_H", "#define FLEET64_DATA_H", ""]
    for i, (name, _) in enumerate(RACES):
        L.append("#define %-20s %2d" % (name + "_SHIP", i))
    L += ["#define SAMATRA_SHIP URQUAN_DRONE_SHIP",
          "#define NUM_AVAILABLE_RACES %d" % len(RACES), "",
          "#define SPHERE_RADIUS_INCREMENT %d" % inc,
          "#define MAX_FLEET_STRENGTH %d" % maxs,
          "#define INFINITE_RADIUS 0xFFFFu", "",
          "#ifdef FLEET64_DATA",
          "/* strength, known_loc.x, known_loc.y */",
          "static const ph_u16 fleet_start[NUM_AVAILABLE_RACES][3] = {"]
    for (name, _), r in zip(RACES, rows):
        st = "INFINITE_RADIUS" if r[0] == 0xFFFF else "%u" % r[0]
        L.append("    { %15s, %5d, %5d },  /* %s */" % (st, r[1], r[2], name))
    L += ["};", "#endif", ""]
    cols = race_colours(u)
    if len(cols) != len(RACES) - 1:
        sys.exit("mkfleet: %d RACE_COLORS" % len(cols))
    cols.append(0)                       # the probe: no sphere
    content = os.path.join(uqm, "content", "base")
    L += ["#ifdef FLEET64_NAMES",
          "/* the name on each race's sphere and its colour (C64) */",
          "static const char *const fleet_name[NUM_AVAILABLE_RACES] = {"]
    for (name, _), ship in zip(RACES, STRINGS):
        L.append('    "%s",' % race_name(content, ship))
    L += ["};",
          "static const ph_u8 fleet_color[NUM_AVAILABLE_RACES] = {",
          "    " + ", ".join("%d" % c for c in cols[:12]) + ",",
          "    " + ", ".join("%d" % c for c in cols[12:]) + ",",
          "};", "#endif", "", "#endif", ""]
    open(dst, "w").write("\n".join(L))
    print("mkfleet: %d fleets" % len(rows))


main()
