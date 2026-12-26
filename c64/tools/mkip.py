#!/usr/bin/env python3
"""mkip.py - the SOLARSYS program's frames from UQM's pictures
(C64FULLUQMPORT.md section 7.6): data/ip64.h.

Every frame is a mask: the pixels with alpha >= 128, rows of
ceil (w / 8) bytes, the leftmost pixel in bit 7, and its hot spot (the
.ani's).  The flight's collisions (UQM's DrawablesIntersect) test them
exactly; the screen draws them too, in one colour.

  IPF_SHIP + f    the flagship in IP, facing f (nav/flagship.ani)
  IPF_POINT       the single pixel of a new collision (battle/stars.ani,
                  its last frame: getCollisionFrame)
  ip_planet_frame[size * 16 + facing]
                  the planets (nav/planets.ani: 6 sizes, 16 lighting
                  angles; the same mask once)
  IPF_SUN + s     the sun's 5 sizes (nav/truespacesun.ani)
  IPF_JUNK + j    nav/orbitbackground.ani's 22 frames: 0..15 the
                  background's stars, 16 the starbase, 17 a shielded
                  world in the inner view, 19 the Sa-Matra

Colours (the screen: a hires bitmap, one colour a cell): each world
type's from its name (UQM colours it by a colour map; one C64 colour
stands for it), the orbits' by temperature (LoadSolarSys's 5), the sun's
by its colour (STAR_COLOR).

The IP groups' icons (ICONS.h, the flight's view alone: ssr64.c): each
race's melee icon, frame 1 of ships/*/*-meleeicons.ani as spawn_ip_group
takes it (the frame index wraps: the drone has one frame), at most 16 x
8 pixels, its rows as 2 bytes and its hot spot.

usage: tools/mkip.py UQM_CONTENT_BASE PLAN64_H OUT.h [ICONS.h]
"""
import os
import sys

from PIL import Image


def ani(path):
    """[(png, hot x, hot y)] of a .ani file"""
    out = []
    d = os.path.dirname(path)
    for line in open(path):
        f = line.split()
        if len(f) >= 5:
            out.append((os.path.join(d, f[0]), int(f[3]), int(f[4])))
    return out


def mask(png):
    im = Image.open(png).convert("RGBA")
    w, h = im.size
    a = im.getchannel("A")
    rows = []
    for y in range(h):
        for bx in range(0, w, 8):
            b = 0
            for x in range(bx, min(bx + 8, w)):
                if a.getpixel((x, y)) >= 128:
                    b |= 0x80 >> (x - bx)
            rows.append(b)
    return w, h, rows


# C64: 0 black, 1 white, 2 red, 3 cyan, 4 purple, 5 green, 6 blue,
# 7 yellow, 8 orange, 9 brown, 10 light red, 11 dark grey, 12 grey,
# 13 light green, 14 light blue, 15 light grey
WORLD_COLOR = [
    ("OOLITE", 9), ("YTTRIC", 7), ("QUASI_DEGENERATE", 12),
    ("LANTHANIDE", 12), ("TREASURE", 7), ("UREA", 15), ("METAL", 12),
    ("RADIOACTIVE", 13), ("OPALESCENT", 15), ("CYANIC", 3), ("ACID", 13),
    ("ALKALI", 7), ("HALIDE", 15), ("GREEN", 5), ("COPPER", 8),
    ("CARBIDE", 11), ("ULTRAMARINE", 6), ("NOBLE", 4), ("AZURE", 14),
    ("CHONDRITE", 9), ("PURPLE", 4), ("SUPER_DENSE", 11),
    ("PELLUCID", 15), ("DUST", 9), ("CRIMSON", 2), ("CIMMERIAN", 11),
    ("INFRARED", 10), ("SELENIC", 15), ("AURIC", 7), ("FLUORESCENT", 13),
    ("ULTRAVIOLET", 4), ("PLUTONIC", 11), ("RAINBOW", 10),
    ("SHATTERED", 12), ("SAPPHIRE", 6), ("ORGANIC", 5),
    ("XENOLITHIC", 12), ("REDUX", 10), ("PRIMORDIAL", 9), ("EMERALD", 5),
    ("CHLORINE", 13), ("MAGNETIC", 12), ("WATER", 14), ("TELLURIC", 8),
    ("HYDROCARBON", 9), ("IODINE", 4), ("VINYLOGOUS", 4), ("RUBY", 2),
    ("MAGMA", 2), ("MAROON", 2), ("BLU_GAS", 6), ("CYA_GAS", 3),
    ("GRN_GAS", 5), ("GRY_GAS", 12), ("ORA_GAS", 8), ("PUR_GAS", 4),
    ("RED_GAS", 2), ("VIO_GAS", 4), ("YEL_GAS", 7),
]
IP_SPR_HX, IP_SPR_HY = 12, 10
JUNK_UNUSED = (18, 20, 21)
TEMP_COLOR = [6, 14, 5, 2, 8]           # temp_color_array: blue .. orange
# STAR_COLOR: BLUE GREEN ORANGE RED WHITE YELLOW
SUN_COLOR = [14, 13, 8, 10, 1, 7]


def world_names(plan_h):
    """the world types' names (GetPlanetTitle: "<type> World", or "Gas
    Giant"), by their value"""
    vals = {}
    for line in open(plan_h):
        f = line.split()
        if len(f) >= 3 and f[0] == "#define" and (
                f[1].endswith("_WORLD") or f[1].endswith("_GAS_GIANT")) \
                and not f[1].startswith(("FIRST_", "LAST_", "SMALL_",
                                         "LARGE_")):
            vals[int(f[2])] = f[1]
    out = []
    for v in range(max(vals) + 1):
        n = vals[v]
        if n.endswith("_GAS_GIANT"):
            out.append("Gas Giant")
        else:
            out.append(" ".join(w.capitalize() for w in n.split("_")))
    return out


def world_colors(plan_h):
    """the world types' colours, by their value (data/plan64.h)"""
    vals = {}
    for line in open(plan_h):
        f = line.split()
        if len(f) >= 3 and f[0] == "#define" and (
                f[1].endswith("_WORLD") or f[1].endswith("_GAS_GIANT")) \
                and not f[1].startswith(("FIRST_", "LAST_", "SMALL_",
                                         "LARGE_")):
            vals[f[1]] = int(f[2])
    n = max(vals.values()) + 1
    out = [12] * n
    for name, v in vals.items():
        for key, c in WORLD_COLOR:
            if name.startswith(key):
                out[v] = c
                break
        else:
            raise SystemExit("mkip: no colour for %s" % name)
    return out


# the races' ships (data/fleet64.h order): the directory, the name
RACE_SHIPS = [
    ("arilou", "skiff"), ("chmmr", "avatar"), ("human", "cruiser"),
    ("orz", "nemesis"), ("pkunk", "fury"), ("shofixti", "scout"),
    ("spathi", "eluder"), ("supox", "blade"), ("thraddash", "torch"),
    ("utwig", "jugger"), ("vux", "intruder"), ("yehat", "terminator"),
    ("melnorme", "trader"), ("druuge", "mauler"), ("ilwrath", "avenger"),
    ("mycon", "podship"), ("slylandro", "probe"), ("umgah", "drone"),
    ("urquan", "dreadnought"), ("zoqfotpik", "stinger"),
    ("syreen", "penetrator"), ("kohrah", "marauder"),
    ("yehat", "terminator"),            # YEHAT_REBEL_SHIP: the Yehat's
    ("drone", "drone"),                 # URQUAN_DRONE_SHIP
]


def icons(base, out):
    rows, hot = [], []
    for d, n in RACE_SHIPS:
        a = ani(os.path.join(base, "ships", d, n + "-meleeicons.ani"))
        png, hx, hy = a[1 % len(a)]
        w, h, m = mask(png)
        assert w <= 16 and h <= 8, (png, w, h)
        bpr = (w + 7) >> 3
        for y in range(8):
            r = m[y * bpr:(y + 1) * bpr] if y < h else []
            rows += (list(r) + [0, 0])[:2]
        hot += [hx, hy]
    L = ["/* data/ipicon64.h - the IP groups' icons, generated by",
         " * tools/mkip.py from UQM's pictures: do not edit. */",
         "/* a race's 8 rows of 2 bytes (the leftmost pixel bit 7) */",
         "static const unsigned char ip_icon[%d] = {" % len(rows)]
    for i in range(0, len(rows), 16):
        L.append("    " + ", ".join(str(v) for v in rows[i:i + 16]) + ",")
    L += ["};", "/* its hot spot: x, y */",
          "static const unsigned char ip_icon_hot[%d] = {" % len(hot)]
    for i in range(0, len(hot), 16):
        L.append("    " + ", ".join(str(v) for v in hot[i:i + 16]) + ",")
    L += ["};", ""]
    open(out, "w").write("\n".join(L))
    print("mkip: %d icons" % len(RACE_SHIPS))


def main():
    base, plan_h, out = sys.argv[1], sys.argv[2], sys.argv[3]
    if len(sys.argv) > 4:
        icons(base, sys.argv[4])
    colors = world_colors(plan_h)
    names = world_names(plan_h)
    nav = os.path.join(base, "nav")
    frames = []         # (w, h, hx, hy, rows)
    index = {}

    def add(png, hx, hy):
        w, h, rows = mask(png)
        key = (w, h, hx, hy, tuple(rows))
        if key not in index:
            index[key] = len(frames)
            frames.append(key)
        return index[key]

    ship = [add(*f) for f in ani(os.path.join(nav, "flagship.ani"))]
    assert ship == list(range(16))
    point = add(*ani(os.path.join(base, "battle/stars.ani"))[-1])
    assert frames[point][:2] == (1, 1)
    planets = [add(*f) for f in ani(os.path.join(nav, "planets.ani"))]
    assert len(planets) == 96
    sun0 = len(frames)
    sun = [add(*f) for f in ani(os.path.join(nav, "truespacesun.ani"))]
    assert sun == list(range(sun0, sun0 + 5))
    junk0 = len(frames)
    junk = []
    for j, (png, hx, hy) in enumerate(
            ani(os.path.join(nav, "orbitbackground.ani"))):
        # each its own (the background's stars may look alike); 18, 20
        # and 21 empty: the scan's and the lander report's, not IP's
        if j in JUNK_UNUSED:
            frames.append((0, 0, 0, 0, ()))
        else:
            w, h, rows = mask(png)
            frames.append((w, h, hx, hy, tuple(rows)))
        junk.append(len(frames) - 1)
    assert junk == list(range(junk0, junk0 + 22))

    data, off = [], []
    for w, h, hx, hy, rows in frames:
        off.append(len(data))
        data += rows

    L = ["/* data/ip64.h - the SOLARSYS program's frames, generated by",
         " * tools/mkip.py from UQM's pictures: do not edit. */",
         "#ifndef IP64_DATA_H", "#define IP64_DATA_H", "",
         "#define IPF_SHIP   0          /* + facing */",
         "#define IPF_POINT  %d" % point,
         "#define IPF_SUN    %d         /* + size 0..4 */" % sun0,
         "#define IPF_JUNK   %d         /* + frame 0..21 */" % junk0,
         "#define IPF_COUNT  %d" % len(frames),
         "#define IP_SPR_HX  %d         /* the sprites' hot spot */"
         % IP_SPR_HX,
         "#define IP_SPR_HY  %d" % IP_SPR_HY, ""]
    L += ["#ifdef IP64_DATA",
          "/* (IP64_NAMES_ONLY: ORBIT's, its turning planet instead of the",
          " * frames) */",
          "#ifndef IP64_NAMES_ONLY",
          "/* a frame: w, h, hot x, hot y, offset of its rows in ip_mask */",
          "const unsigned char ip_frame_w[%d] = {" % len(frames)]

    def arr(vals, per=16):
        o = []
        for i in range(0, len(vals), per):
            o.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
        return o

    L += arr([f[0] for f in frames]) + ["};"]
    L += ["const unsigned char ip_frame_h[%d] = {" % len(frames)]
    L += arr([f[1] for f in frames]) + ["};"]
    L += ["const unsigned char ip_frame_hx[%d] = {" % len(frames)]
    L += arr([f[2] for f in frames]) + ["};"]
    L += ["const unsigned char ip_frame_hy[%d] = {" % len(frames)]
    L += arr([f[3] for f in frames]) + ["};"]
    L += ["const unsigned short ip_frame_off[%d] = {" % len(frames)]
    L += arr(off, 12) + ["};"]
    L += ["/* the planets' frames: size * 16 + lighting facing */",
          "const unsigned char ip_planet_frame[96] = {"]
    L += arr(planets) + ["};"]
    L += ["/* (IP64_MASK_IO: in the RAM under the I/O, read with",
          " * ip_mask_row / ip_mask_byte, game/ipdraw64.h) */",
          "#ifdef IP64_MASK_IO",
          "#pragma rodata-name (push, \"IODATA\")",
          "#endif",
          "const unsigned char ip_mask[%d] = {" % len(data)]
    L += arr(data) + ["};", "#ifdef IP64_MASK_IO",
                      "#pragma rodata-name (pop)", "#endif"]
    L += ["/* colours: a world type's, by temperature, a sun's */",
          "const unsigned char ip_world_color_of[%d] = {" % len(colors)]
    L += arr(colors) + ["};", "#endif"]
    blob, offs = [], []
    for n in names:
        offs.append(len(blob))
        blob += [ord(c) for c in n] + [0]
    L += ["/* the world types' names (ASCII), at their offsets (not",
          " * SOLARSYS's: IP64_NO_NAMES) */",
          "#ifndef IP64_NO_NAMES",
          "const unsigned short ip_world_name_off[%d] = {" % len(offs)]
    L += arr(offs) + ["};"]
    L += ["const char ip_world_names[%d] = {" % len(blob)]
    L += arr(blob) + ["};", "#endif"]
    L += ["const unsigned char ip_temp_color[5] = { %s };"
          % ", ".join(map(str, TEMP_COLOR))]
    L += ["const unsigned char ip_sun_color[6] = { %s };"
          % ", ".join(map(str, SUN_COLOR))]
    # the flagship's sprites are its frames 0..15 at the hot spot
    # (SPR_HX, SPR_HY): ssr64.c builds them, which needs each to fit
    for f in range(16):
        w, h, hx, hy, rows = frames[f]
        assert IP_SPR_HX - hx >= 0 and IP_SPR_HX - hx + w <= 24
        assert IP_SPR_HY - hy >= 0 and IP_SPR_HY - hy + h <= 21
    L += ["#else"]
    L += ["extern const unsigned char ip_frame_w[], ip_frame_h[];",
          "extern const unsigned char ip_frame_hx[], ip_frame_hy[];",
          "extern const unsigned short ip_frame_off[];",
          "extern const unsigned char ip_planet_frame[96], ip_mask[];",
          "extern const unsigned char ip_world_color_of[], ip_temp_color[5];",
          "extern const unsigned char ip_sun_color[6];",
          "extern const unsigned short ip_world_name_off[];",
          "extern const char ip_world_names[];",
          "#endif", "", "#endif", ""]
    open(out, "w").write("\n".join(L))
    print("mkip: %d frames, %d mask bytes" % (len(frames), len(data)))


main()
