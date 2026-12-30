#!/usr/bin/env python3
"""mklander.py - the lander's data for the C64 (C64FULLUQMPORT.md section
7.8), from UQM's content: data/lander64.h.

  lnd_terrain[NUMBER_OF_PLANET_TYPES][3][5]  each world type's surface in
        three temperatures (UQM's colour tables' three: cold, normal,
        hot): two thresholds on elevation + base (0..255, as
        RenderTopography colours it) and the three C64 colours of the
        levels below, between and above them.  The colours and the
        thresholds are fitted to UQM's own (the type's .xlt and .ct)
        weighted by how often each elevation occurs on that type's worlds
        in the galaxy (tools/topocheck/hist.txt, `./topocheck -h`).
        Gas giants: zeros (not landed on).
  lnd_spr[LS_COUNT][64]   hires sprites (one colour, lnd_spr_col): the
        lander's 16 facings and its 16 shots (lander.ani 0..31), the
        explosion (46..55), the quake (23), the lightning (its first 10,
        the ones lightning_process shows, halved: shown expanded), the
        canister (lifecan); each frame's hotspot at its group's anchor
        (LS_*_AX, LS_*_AY: where the stamp's origin is in the sprite)
  lnd_life[26][4][64]     the creatures' frames (graphics.life.N), and
        lnd_life_col[26] their colours.  Both also in data/lndspr.bin
        (lnd_spr's frames, then lnd_life's): the C64 has them where the
        VIC shows them, not in the program (LNDSPR_AT)
  lnd_lava[13][8]         the lava spot's frames as multicolour
        characters' "11" pixels (4 x 8), centred
  lnd_elem_name           the elements' names (gamestrings.txt from
        ELEMENTS_STRING_BASE), upper case, NUL-separated, and
        lnd_elem_off[NUMBER_OF_ELEMENTS] their offsets

usage: tools/mklander.py UQM_DIR HIST OUT.h
"""
import os
import re
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from png2c64 import C64_PALETTE, nearest_c64  # noqa: E402

PAL = np.array(C64_PALETTE, dtype=np.float64)
MIN_SHARE = 0.1                 # fit3: a level's least share of the ground


def read(path):
    return open(path, encoding="utf-8", errors="replace").read()


def plan_defines(path):
    d = {}
    for m in re.finditer(r"^#define (\w+)\s+(-?\d+)u?\s*$", read(path), re.M):
        d[m.group(1)] = int(m.group(2))
    return d


# --- the terrain -----------------------------------------------------------

def rmp_file(uqm, rmp, key):
    m = re.search(r"^%s = \w+:(\S+)" % re.escape(key), rmp, re.M)
    if not m:
        sys.exit("mklander: no %s in uqm.rmp" % key)
    return os.path.join(uqm, "content", m.group(1))


def res_entries(path):
    """a binary resource table (BINTAB): its entries' bytes"""
    b = open(path, "rb").read()
    if b[:4] != b"\xff\xff\xff\xff":
        sys.exit("mklander: %s is not a table" % path)
    # the count, a word (0), the entries' lengths, the entries
    n = int.from_bytes(b[4:8], "big")
    lens = [int.from_bytes(b[12 + 4 * i: 16 + 4 * i], "big")
            for i in range(n)]
    at = 12 + 4 * n
    out = []
    for ln in lens:
        out.append(b[at: at + ln])
        at += ln
    return out


def terrain_rgb(uqm, rmp, name):
    """[3][256] RGB: the type's colour of elevation + base d, in its three
    temperatures (RenderTopography: xlat_tab, the colour map's entry,
    each component >> 1, 5 bits)"""
    xlt = res_entries(rmp_file(uqm, rmp, "planet.%s.translatetable" % name))
    cts = res_entries(rmp_file(uqm, rmp, "planet.%s.colortable" % name))
    out = []
    for v in range(3):
        x = xlt[v % len(xlt)]
        xlat = x[6: 6 + 256]                # (after level_tab[3])
        ct = cts[v % len(cts)]
        first = ct[0]
        rgb = []
        for d in range(256):
            i = (xlat[d] - first) * 3 + 2
            c = [ct[i + k] >> 1 for k in range(3)]
            rgb.append([(c[k] * 255 + 15) // 31 for k in range(3)])
        out.append(np.array(rgb, dtype=np.float64))
    return out


def fit3(rgb, w, steps=None):
    """thresholds t1 <= t2 and three C64 colours for d < t1, t1 <= d < t2,
    d >= t2, the least weighted squared error; each level at least
    MIN_SHARE of the ground, the colours in the order of their
    brightness (up or down: the relief shows)"""
    # err[c][d]: colour c's error at d, weighted; P: its prefix sums
    # (in YUV, the hue's errors twice the brightness's: a grey stays
    # one, not the nearest saturated colour)
    yuv = np.array([[0.299, 0.587, 0.114], [-0.147, -0.289, 0.436],
                    [0.615, -0.515, -0.100]]).T
    a, b = rgb @ yuv, PAL @ yuv
    err = (((a[None, :, :] - b[:, None, :]) ** 2)
           * np.array([1.0, 2.0, 2.0])).sum(axis=2) * w[None]
    P = np.concatenate([np.zeros((16, 1)), np.cumsum(err, axis=1)], axis=1)
    W = np.concatenate([[0.0], np.cumsum(w)])
    lum = PAL @ np.array([0.299, 0.587, 0.114])
    up = (lum[:, None, None] + 8 < lum[None, :, None]) \
        & (lum[None, :, None] + 8 < lum[None, None, :])
    dn = (lum[:, None, None] > lum[None, :, None] + 8) \
        & (lum[None, :, None] > lum[None, None, :] + 8)
    bad = np.where(up | dn, 0.0, np.inf)

    best = None
    steps = steps or list(range(0, 257, 2))
    for i, t1 in enumerate(steps):
        if W[t1] < MIN_SHARE * W[256]:
            continue
        c0 = P[:, t1]
        for t2 in steps[i:]:
            if W[t2] - W[t1] < MIN_SHARE * W[256] \
                    or W[256] - W[t2] < MIN_SHARE * W[256]:
                continue
            tot = (c0[:, None, None] + (P[:, t2] - P[:, t1])[None, :, None]
                   + (P[:, 256] - P[:, t2])[None, None, :]) + bad
            k = int(np.argmin(tot))
            if best is None or tot.flat[k] < best[0]:
                k0, k1, k2 = np.unravel_index(k, tot.shape)
                best = (tot.flat[k], min(t1, 255), min(t2, 255), int(k0),
                        int(k1), int(k2))
    return best[1:]


# --- the sprites -----------------------------------------------------------

def ani(path):
    """the frames of a .ani: (png path, hotspot x, hotspot y)"""
    out = []
    for line in read(path).split("\n"):
        f = line.split()
        if len(f) >= 5:
            out.append((os.path.join(os.path.dirname(path), f[0]),
                        int(f[3]), int(f[4])))
    return out


def pixels(path, half=False):
    """the frame's opaque, not black pixels: {(x, y): rgb}"""
    im = Image.open(path).convert("RGBA")
    if half:
        im = im.resize(((im.width + 1) // 2, (im.height + 1) // 2),
                       Image.BOX)
    px = im.load()
    out = {}
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a >= 128 and r + g + b >= 48:
                out[(x, y)] = (r, g, b)
    return out


def anchor(frames, half=False):
    """the point of a 24 x 21 sprite the hotspots go to: the frames'
    extent (from their hotspots) centred, clipped to the sprite"""
    xs, ys = [], []
    for path, hx, hy in frames:
        px = pixels(path, half)
        if half:
            hx, hy = hx // 2, hy // 2
        for (x, y) in px:
            xs.append(x - hx)
            ys.append(y - hy)
    if not xs:
        return 12, 10
    ax = (24 - (max(xs) - min(xs) + 1)) // 2 - min(xs)
    ay = (21 - (max(ys) - min(ys) + 1)) // 2 - min(ys)
    return ax, ay


def sprite(path, hx, hy, ax, ay, half=False):
    """a hires sprite (63 bytes and a pad) and its colour"""
    px = pixels(path, half)
    if half:
        hx, hy = hx // 2, hy // 2
    data = bytearray(64)
    count = {}
    for (x, y), rgb in px.items():
        sx, sy = x - hx + ax, y - hy + ay
        if 0 <= sx < 24 and 0 <= sy < 21:
            data[sy * 3 + (sx >> 3)] |= 0x80 >> (sx & 7)
            c = nearest_c64(rgb)
            count[c] = count.get(c, 0) + 1
    col = max(count, key=lambda c: (count[c], c)) if count else 1
    return bytes(data), (col if col else 1)


def box(path, hx, hy):
    """the frame's opaque pixels' extent from its hotspot: x0, y0, x1, y1
    (inclusive; an empty frame 0, 0, -1, -1)"""
    px = pixels(path)
    if not px:
        return [0, 0, -1, -1]
    xs = [x - hx for x, _ in px]
    ys = [y - hy for _, y in px]
    return [min(xs), min(ys), max(xs), max(ys)]


def union(boxes):
    b = [x for x in boxes if x[2] >= x[0]]
    if not b:
        return [0, 0, -1, -1]
    return [min(x[0] for x in b), min(x[1] for x in b),
            max(x[2] for x in b), max(x[3] for x in b)]


def lava_char(path):
    """a lava frame in a multicolour character's "11" pixels, centred"""
    px = pixels(path)
    if not px:
        return bytes(8)
    w = max(x for x, _ in px) + 1
    h = max(y for _, y in px) + 1
    ox = (8 - w) // 2
    oy = (8 - h) // 2
    data = bytearray(8)
    for (x, y) in px:
        mx = (x + ox) >> 1          # (2 pixels to the multicolour's)
        yy = y + oy
        if 0 <= mx < 4 and 0 <= yy < 8:
            data[yy] |= 3 << (6 - 2 * mx)
    return bytes(data)


# --- the element names -----------------------------------------------------

def elem_names(uqm, n):
    gs = read(os.path.join(uqm, "src/uqm/gamestr.h"))
    counts = dict((m.group(1), int(m.group(2))) for m in
                  re.finditer(r"#define (\w+)_STRING_COUNT\s+(\d+)", gs))
    base = 0
    for m in re.finditer(r"(\w+)_STRING_BASE\s*=\s*(\w+)_STRING_BASE\s*\+",
                         gs):
        if m.group(1) == "ELEMENTS":
            break
    # the enum's order: each base is the one before plus its count
    order = re.findall(r"^\s*(\w+)_STRING_BASE\s*=", gs, re.M)
    for nm in order:
        if nm == "ELEMENTS":
            break
        base += counts[nm]
    txt = read(os.path.join(uqm, "content/base/gamestrings.txt"))
    entries = re.split(r"^#\([^)]*\)\s*\n", txt, flags=re.M)[1:]
    names = []
    for i in range(n):
        s = entries[base + i].strip().upper()
        s = "".join(ch if 32 <= ord(ch) < 96 else " " for ch in s)
        names.append(s)
    return base, names


def creature_data(uqm):
    """lander.c's CreatureData: (Attributes, ValueAndHitPoints), the
    constants from lifeform.h"""
    lf = read(os.path.join(uqm, "src/uqm/planets/lifeform.h"))
    env = {}
    for m in re.finditer(r"^#define (\w+) (.+)$", lf, re.M):
        try:
            env[m.group(1)] = eval(m.group(2).split("//")[0]
                                   .replace("(BYTE)", ""), {}, env)
        except Exception:
            pass
    src = read(os.path.join(uqm, "src/uqm/planets/lander.c"))
    body = re.search(r"const LIFEFORM_DESC CreatureData\[\] =\s*\{(.*?)\n\};",
                     src, re.S).group(1)
    out = []
    for m in re.finditer(r"\{([^{}]*),\s*MAKE_BYTE \((\d+), (\d+)\)\}",
                         body):
        attr = eval(m.group(1), {}, env)
        out.append((attr, int(m.group(2)) | int(m.group(3)) << 4))
    return out


def carr(name, data, per=16, typ="ph_u8", row=0):
    """a table; row: its rows' length (a 2-D one: braced, as cc65 needs)"""
    out = ["const %s %s = {" % (typ, name)]
    if row:
        for i in range(0, len(data), row):
            r = data[i: i + row]
            if row <= per:
                out.append("    { " + ", ".join(str(x) for x in r) + " },")
                continue
            out.append("    {")
            for j in range(0, row, per):
                out.append("        " + ", ".join(str(x) for x in
                                                 r[j: j + per]) + ",")
            out.append("    },")
    else:
        for i in range(0, len(data), per):
            out.append("    " + ", ".join(str(x) for x in data[i: i + per])
                       + ",")
    out.append("};")
    return out


def main():
    uqm, hist, dst = sys.argv[1:]
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    pv = plan_defines(os.path.join(here, "data/plan64.h"))
    ntypes = pv["NUMBER_OF_PLANET_TYPES"]
    # the world types' names: plan64.h's first block (not its aliases)
    blk = read(os.path.join(here, "data/plan64.h"))
    blk = blk[blk.index("/* the world types"):]
    blk = blk[: blk.index("\n\n")]
    tname = {}
    for m in re.finditer(r"^#define (\w+)_WORLD\s+(\d+)", blk, re.M):
        if not re.match(r"(FIRST|LAST|NUMBER_OF)_", m.group(1)):
            tname.setdefault(int(m.group(2)),
                             m.group(1).lower().replace("_", ""))
    rmp = read(os.path.join(uqm, "content/uqm.rmp"))
    L = [l.split() for l in read(hist).split("\n") if l.startswith("H ")]
    hists = dict((int(f[1]), np.array([float(x) for x in f[3:]]))
                 for f in L)

    # the gas giants (ORBIT's turning planet, game/orbsph64.c; not landed
    # on): MakeGasGiant's band values (32, 96, 160, 224) alike
    gas = dict((int(m.group(2)), m.group(1).lower())
               for m in re.finditer(r"^#define (\w+)_GAS_GIANT\s+(\d+)",
                                    read(os.path.join(here, "data/plan64.h")),
                                    re.M)
               if m.group(1) not in ("FIRST", "LAST"))
    gname = {"blu": "blue", "cya": "cyan", "grn": "green", "gry": "grey",
             "ora": "orange", "pur": "purple", "red": "red", "vio": "violet",
             "yel": "yellow"}
    for t, g in gas.items():
        tname[t] = gname[g] + "gas"
        h = np.zeros(256)
        for b in (32, 96, 160, 224):
            h[b] = 1.0
        hists.setdefault(t, h)

    terrain = []
    for t in range(ntypes):
        if t not in hists:
            terrain.append([[0] * 5] * 3)
            continue
        h = hists[t]
        w = h / h.sum() + 1e-4      # (every elevation a little)
        rgbs = terrain_rgb(uqm, rmp, tname[t])
        # (a gas giant's cuts between its bands)
        steps = [64, 128, 192] if t in gas else None
        terrain.append([list(fit3(rgbs[v], w, steps)) for v in range(3)])

    lroot = os.path.join(uqm, "content/base/lander")
    lander = ani(os.path.join(lroot, "lander.ani"))
    groups = [
        ("LANDER", lander[0:16], False),
        ("SHOT", lander[16:32], False),
        ("EXPL", lander[46:56], False),
        ("QUAKE", ani(os.path.join(lroot, "hazard/quake.ani")), False),
        ("LIGHT", ani(os.path.join(lroot, "hazard/lightning.ani"))[:10],
         True),
        ("CAN", ani(os.path.join(lroot, "bio/lifecan.ani")), False),
    ]
    spr, col, defs, boxes = [], [], [], []
    for name, frames, half in groups:
        ax, ay = anchor(frames, half)
        defs.append("#define LS_%-8s %3d  /* %2d frames */"
                    % (name, len(spr), len(frames)))
        defs.append("#define LS_%s_N %d" % (name, len(frames)))
        defs.append("#define LS_%s_AX %d" % (name, ax))
        defs.append("#define LS_%s_AY %d" % (name, ay))
        for path, hx, hy in frames:
            d, c = sprite(path, hx, hy, ax, ay, half)
            spr.append(d)
            # (the lander white: seen on every ground, not one of its
            # colours)
            col.append(1 if name in ("LANDER", "EXPL") else c)
            boxes.append(box(path, hx, hy))
    defs.append("#define LS_COUNT %d" % len(spr))

    life_res = dict((int(m.group(1)), m.group(2)) for m in re.finditer(
        r"^graphics\.life\.(\d+) = GFXRES:(\S+)", rmp, re.M))
    nlife = pv["NUM_CREATURE_TYPES"] + pv["NUM_SPECIAL_CREATURE_TYPES"]
    life, life_col, life_ax, life_box, life_x2 = [], [], [], [], []
    for i in range(nlife):
        frames = ani(os.path.join(uqm, "content", life_res[i]))
        if len(frames) != 4:
            sys.exit("mklander: life %d has %d frames" % (i, len(frames)))
        ub = union([box(p, x, y) for p, x, y in frames])
        life_box.append(ub)
        # wider or taller than a sprite: halved, shown expanded
        half = ub[2] - ub[0] + 1 > 24 or ub[3] - ub[1] + 1 > 21
        life_x2.append(1 if half else 0)
        ax, ay = anchor(frames, half)
        cs = {}
        for path, hx, hy in frames:
            d, c = sprite(path, hx, hy, ax, ay, half)
            life.append(d)
            cs[c] = cs.get(c, 0) + 1
        life_col.append(max(cs, key=lambda c: (cs[c], c)))
        life_ax.append((ax, ay))

    lava_frames = ani(os.path.join(lroot, "hazard/lavaspot.ani"))
    lava = [lava_char(p) for p, _, _ in lava_frames]
    lava_box = [box(p, x, y) for p, x, y in lava_frames]

    ebase, names = elem_names(uqm, pv["NUMBER_OF_ELEMENTS"])
    blob, offs = [], []
    for s in names:
        offs.append(len(blob))
        blob += [ord(ch) for ch in s] + [0]

    out = ["/* lander64.h - the lander's data (UQM's content: the planets'",
           " * colour tables, the lander's .ani files, gamestrings.txt), generated by",
           " * tools/mklander.py: do not edit. */",
           "#ifndef LANDER64_DATA_H", "#define LANDER64_DATA_H", ""]
    out += defs
    out += ["#define LND_LIFE_TYPES %d" % nlife,
            "#define LND_LAVA_N %d" % len(lava),
            "#define LND_ELEM_BASE %d   /* ELEMENTS_STRING_BASE */" % ebase,
            ""]
    # (LANDER64_TERRAIN: the terrains alone, ORBIT's game/orbtopo64.c)
    out.append("/* [type][cold, normal, hot]: t1, t2, the colours below, "
               "between, above */")
    out.append("#if defined (LANDER64_DATA) || defined (LANDER64_TERRAIN)")
    # (LND_START_SEGS: LANDER's, game/lander64.c: the tables only its
    # start uses, in its start parts, prg.cfg ENTDATA and LNDLATE)
    out += ["#ifdef LND_START_SEGS",
            "#pragma rodata-name (push, \"ENTDATA\")", "#endif"]
    out.append("const ph_u8 lnd_terrain[%d][3][5] = {" % ntypes)
    for t in range(ntypes):
        out.append("    { " + ", ".join(
            "{ %s }" % ", ".join(str(x) for x in v) for v in terrain[t])
            + " },  /* %s */" % tname.get(t, "gas giant"))
    out.append("};")
    out += ["#ifdef LND_START_SEGS", "#pragma rodata-name (pop)", "#endif"]
    out += ["#else",
            "extern const ph_u8 lnd_terrain[%d][3][5];" % ntypes,
            "#endif", "", "#ifdef LANDER64_DATA"]
    # the sprites: on the C64 (LNDSPR_AT) not here but in data/lndspr.bin,
    # lnd_spr's then lnd_life's, where the VIC shows them
    out += ["#ifdef LNDSPR_AT",
            "#define lnd_spr ((const ph_u8 (*)[64]) (LNDSPR_AT))",
            "#define lnd_life (lnd_spr + LS_COUNT)",
            "#else"]
    out += carr("lnd_spr[LS_COUNT][64]",
                [b for s in spr for b in s], row=64)
    out += carr("lnd_life[LND_LIFE_TYPES * 4][64]",
                [b for s in life for b in s], row=64)
    out.append("#endif")
    out += carr("lnd_spr_col[LS_COUNT]", col)
    out += carr("lnd_life_col[LND_LIFE_TYPES]", life_col)
    out += carr("lnd_life_anchor[LND_LIFE_TYPES][2]",
                [v for a in life_ax for v in a], typ="ph_s8", row=2)
    out.append("/* 1: halved (wider or taller than a sprite), shown expanded "
               "*/")
    out += carr("lnd_life_x2[LND_LIFE_TYPES]", life_x2)
    cd = creature_data(uqm)
    if len(cd) != nlife:
        sys.exit("mklander: %d CreatureData" % len(cd))
    out.append("/* CreatureData: Attributes, ValueAndHitPoints (lo: the "
               "value, hi: the hit points) */")
    out += carr("lnd_creature[LND_LIFE_TYPES][2]",
                [v for c in cd for v in c], row=2)
    out += ["#ifdef LND_START_SEGS",
            "#pragma rodata-name (push, \"LNDLATERO\")", "#endif"]
    out += carr("lnd_lava[LND_LAVA_N][8]", [b for s in lava for b in s],
                row=8)
    out += ["#ifdef LND_START_SEGS", "#pragma rodata-name (pop)", "#endif"]
    out.append("/* the frames' extents from their hotspots: x0, y0, x1, y1 "
               "(the collisions) */")
    out += carr("lnd_spr_box[LS_COUNT][4]", [v for b in boxes for v in b],
                typ="ph_s8", row=4)
    out += carr("lnd_life_box[LND_LIFE_TYPES][4]",
                [v for b in life_box for v in b], typ="ph_s8", row=4)
    out += carr("lnd_lava_box[LND_LAVA_N][4]",
                [v for b in lava_box for v in b], typ="ph_s8", row=4)
    out += carr("lnd_elem_off[%d]" % len(offs), offs, typ="ph_u16")
    out += carr("lnd_elem_name[%d]" % len(blob), blob, per=24, typ="char")
    out += ["#else",
            "#ifdef LNDSPR_AT",
            "#define lnd_spr ((const ph_u8 (*)[64]) (LNDSPR_AT))",
            "#define lnd_life (lnd_spr + LS_COUNT)",
            "#else",
            "extern const ph_u8 lnd_spr[LS_COUNT][64];",
            "extern const ph_u8 lnd_life[LND_LIFE_TYPES * 4][64];",
            "#endif",
            "extern const ph_u8 lnd_spr_col[LS_COUNT];",
            "extern const ph_u8 lnd_life_col[LND_LIFE_TYPES];",
            "extern const ph_s8 lnd_life_anchor[LND_LIFE_TYPES][2];",
            "extern const ph_u8 lnd_life_x2[LND_LIFE_TYPES];",
            "extern const ph_u8 lnd_creature[LND_LIFE_TYPES][2];",
            "extern const ph_u8 lnd_lava[LND_LAVA_N][8];",
            "extern const ph_s8 lnd_spr_box[LS_COUNT][4];",
            "extern const ph_s8 lnd_life_box[LND_LIFE_TYPES][4];",
            "extern const ph_s8 lnd_lava_box[LND_LAVA_N][4];",
            "extern const ph_u16 lnd_elem_off[%d];" % len(offs),
            "extern const char lnd_elem_name[%d];" % len(blob),
            "#endif", "", "#endif", ""]
    open(dst, "w").write("\n".join(out))
    open(os.path.join(os.path.dirname(dst), "lndspr.bin"), "wb").write(
        bytes(b for s in spr + life for b in s))
    print("mklander: %d terrains, %d sprites, %d creatures, %d lava, "
          "%d names (%d bytes)" % (len(hists), len(spr), nlife, len(lava),
                                   len(names), len(blob)))


main()
