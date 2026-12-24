#!/usr/bin/env python3
"""
mkgfx.py - build MELEE64's battle graphics header (data/gfx64.h) from the
UQM content tree.

Host-only tool (needs Pillow).  Output is a C89 header with:

  * ship rotation sprites: for each MELEE64 ship, the 16 UQM "-med" facing
    frames converted to C64 hires sprites (24x21, 64 bytes per frame incl.
    the pad byte).  Frames are placed at their native size (no resampling,
    so no aspect distortion) and positioned so the UQM .ani hotspot lands
    on the sprite centre (12,10): the ship then rotates in place.
  * ship colours: the most common opaque colour of each ship, mapped to
    the nearest C64 colour.
  * explosion sprites: UQM boom-med frames, centred the same way.
  * ship + explosion sprites are zero-RLE packed (unpacked at start-up).
  * asteroid soft-sprites: UQM asteroid-sml frames as 8x8 1-bit masks,
    drawn by the C64 character soft-sprite layer.

  * per ship, its 16 facings as a file data/ships/sNN.spr (zero-RLE
    packed, with a 2-byte PRG load address of 0): the C64 loads the two
    ships in play from disk.
Usage:  mkgfx.py UQM_CONTENT_BASE OUT_HEADER
"""

import os
import sys
from collections import Counter

try:
    from PIL import Image
except ImportError:
    sys.stderr.write("error: Pillow (PIL) is required: pip install Pillow\n")
    sys.exit(1)

# Must match ships64.c order.
SHIPS = [
    ("HUMAN",    "human/cruiser"),
    ("SPATHI",   "spathi/eluder"),
    ("ARILOU",   "arilou/skiff"),
    ("YEHAT",    "yehat/terminator"),
    ("SHOFIXTI", "shofixti/scout"),
    ("ILWRATH",  "ilwrath/avenger"),
    ("MYCON",    "mycon/podship"),
    ("URQUAN",   "urquan/dreadnought"),
    ("ANDROSYNTH", "androsynth/guardian"),
    ("CHENJESU", "chenjesu/broodhome"),
    ("CHMMR",    "chmmr/avatar"),
    ("DRUUGE",   "druuge/mauler"),
    ("KOHRAH",   "kohrah/marauder"),
    ("MELNORME", "melnorme/trader"),
    ("MMRNMHRM", "mmrnmhrm/xform"),
    ("ORZ",      "orz/nemesis"),
    ("PKUNK",    "pkunk/fury"),
    ("SLYLANDRO", "slylandro/probe"),
    ("SUPOX",    "supox/blade"),
    ("SYREEN",   "syreen/penetrator"),
    ("THRADDASH", "thraddash/torch"),
    ("UMGAH",    "umgah/drone"),
    ("UTWIG",    "utwig/jugger"),
    ("VUX",      "vux/intruder"),
    ("ZOQFOTPIK", "zoqfotpik/stinger"),
    # the campaign's flagship (UQM64, C64FULLUQMPORT.md section 7.11):
    # ship type 25, race code r25 (no SuperMelee ship: B64_NUM_SHIPS)
    ("FLAGSHIP", "flagship/flagship"),
    # the Sa-Matra (C64FULLUQMPORT.md Phase 9): type 26, race code r26;
    # its sprite is the turret (samatra-sml frames 1-10, TURRET), the
    # body is the race's background (tools/mksamatra.py)
    ("SAMATRA", "samatra/samatra"),
]
# ships whose 16 "facings" are an animation: (name, .ani, frames)
TURRET = {"SAMATRA": ("-sml.ani", list(range(1, 11)) * 2)}
# ships with a second form: (ship index, stem); the frames go into the
# race code (data/ships/alt<index>.h), see melee64port.md section 11
ALT = [(8, "androsynth/blazer"), (14, "mmrnmhrm/ywing")]
# sprite colours chosen by hand (the user's choice), C64 colour numbers:
# the Umgah green (5), the Kohr-Ah darker (12, mid grey)
COLOUR = {"UMGAH": 5, "KOHRAH": 12, "SAMATRA": 10}
# collision radii of the first 8 ships, hand-tuned before (~3/4 of the
# sprite extent); the others get 3/4 of theirs
RADIUS8 = [9, 7, 4, 6, 4, 9, 6, 9]

# "pepto" PAL palette - must match c64/vicii.c
C64 = [(0x00, 0x00, 0x00), (0xFF, 0xFF, 0xFF), (0x68, 0x37, 0x2B),
       (0x70, 0xA4, 0xB2), (0x6F, 0x3D, 0x86), (0x58, 0x8D, 0x43),
       (0x35, 0x28, 0x79), (0xB8, 0xC7, 0x6F), (0x6F, 0x4F, 0x25),
       (0x43, 0x39, 0x00), (0x9A, 0x67, 0x59), (0x44, 0x44, 0x44),
       (0x6C, 0x6C, 0x6C), (0x9A, 0xD2, 0x84), (0x6C, 0x5E, 0xB5),
       (0x95, 0x95, 0x95)]


def nearest(rgb):
    return min(range(16), key=lambda i: sum((a - b) ** 2
                                            for a, b in zip(rgb, C64[i])))


def read_ani(path):
    """Return list of (png, hotx, hoty) from a UQM .ani file."""
    out = []
    with open(path) as fh:
        for line in fh:
            f = line.split()
            if len(f) >= 5 and f[0].endswith(".png"):
                out.append((f[0], int(f[3]), int(f[4])))
    return out


def load_pixels(path):
    """Return (w, h, opaque[y][x] bool, colours Counter)."""
    img = Image.open(path)
    trans = img.info.get("transparency")
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    pal_px = img.load() if img.mode == "P" else None
    opaque = []
    cols = Counter()
    for y in range(h):
        row = []
        for x in range(w):
            r, g, b, a = px[x, y]
            on = a >= 128
            if pal_px is not None and isinstance(trans, int):
                on = on and pal_px[x, y] != trans
            if on and (r, g, b) == (0, 0, 0):
                on = False      # black = empty space on the C64 too
            row.append(on)
            if on:
                cols[nearest((r, g, b))] += 1
        opaque.append(row)
    return w, h, opaque, cols


def sprite_frame(path, hx, hy, cx=12, cy=10):
    """Hires sprite (64 bytes) with the hotspot placed at (cx, cy)."""
    w, h, opaque, cols = load_pixels(path)
    data = bytearray(64)
    clipped = 0
    for y in range(h):
        for x in range(w):
            if not opaque[y][x]:
                continue
            sx, sy = x - hx + cx, y - hy + cy
            if 0 <= sx < 24 and 0 <= sy < 21:
                data[sy * 3 + (sx >> 3)] |= 0x80 >> (sx & 7)
            else:
                clipped += 1
    return bytes(data), cols, clipped


def mask8(path, hx, hy):
    """8x8 1-bit mask with the hotspot at (3,3)."""
    w, h, opaque, _ = load_pixels(path)
    data = bytearray(8)
    for y in range(h):
        for x in range(w):
            if opaque[y][x]:
                sx, sy = x - hx + 3, y - hy + 3
                if 0 <= sx < 8 and 0 <= sy < 8:
                    data[sy] |= 0x80 >> sx
    return bytes(data)


def c_array(name, data, per_line=16, static=True):
    s = "%sconst unsigned char %s[%d] = {\n" % ("static " if static else "",
                                               name, len(data))
    for i in range(0, len(data), per_line):
        s += "    " + ", ".join("0x%02x" % b for b in data[i:i + per_line]) + ",\n"
    return s + "};\n"


def rle0(data):
    """zero-run RLE: non-zero bytes literal, 0x00 n = n zero bytes"""
    out = bytearray()
    i = 0
    while i < len(data):
        if data[i]:
            out.append(data[i])
            i += 1
        else:
            n = 0
            while i < len(data) and data[i] == 0 and n < 255:
                n += 1
                i += 1
            out += bytes((0, n))
    return bytes(out)


def radius(frames):
    """Collision radius in display pixels: max distance of a set pixel
    from the sprite centre, over all facings (rounded down)."""
    best = 0
    for f in frames:
        for y in range(21):
            for x in range(24):
                if f[y * 3 + (x >> 3)] & (0x80 >> (x & 7)):
                    d2 = (x - 12) ** 2 + (y - 10) ** 2
                    best = max(best, d2)
    r = 0
    while (r + 1) * (r + 1) <= best:
        r += 1
    return r


def main():
    if len(sys.argv) != 3:
        sys.stderr.write(__doc__)
        sys.exit(2)
    base, out = sys.argv[1], sys.argv[2]
    body = []
    colours, radii = [], []
    outdir = os.path.join(os.path.dirname(out) or ".", "ships")
    os.makedirs(outdir, exist_ok=True)
    for idx, (name, stem) in enumerate(SHIPS):
        all_frames = bytearray()
        d = os.path.join(base, "ships", os.path.dirname(stem))
        ani = read_ani(os.path.join(base, "ships", stem + "-med.ani"))
        if name in TURRET:
            suffix, pick = TURRET[name]
            ani = read_ani(os.path.join(base, "ships", stem + suffix))
            ani = [ani[k] for k in pick]
        if len(ani) < 16:
            raise SystemExit("%s: expected 16 facings" % stem)
        cols = Counter()
        frames = []
        for png, hx, hy in ani[:16]:
            data, c, clipped = sprite_frame(os.path.join(d, png), hx, hy)
            if clipped:
                sys.stderr.write("warning: %s clipped %d px\n" % (png, clipped))
            cols.update(c)
            frames.append(data)
            all_frames += data
        col = cols.most_common(1)[0][0] if cols else 1
        if col in (0, 6, 9, 11):     # too dark on black space
            col = 15
        col = COLOUR.get(name, col)
        colours.append(col)
        r = radius(frames)
        radii.append(RADIUS8[idx] if idx < len(RADIUS8) else (r * 3 + 2) // 4)
        with open(os.path.join(outdir, "s%02d.spr" % idx), "wb") as fh:
            fh.write(bytes((0, 0)) + rle0(bytes(all_frames)))

    for idx, stem in ALT:
        d = os.path.join(base, "ships", os.path.dirname(stem))
        ani = read_ani(os.path.join(base, "ships", stem + "-med.ani"))
        frames = bytearray()
        for png, hx, hy in ani[:16]:
            data, c, clipped = sprite_frame(os.path.join(d, png), hx, hy)
            if clipped:
                sys.stderr.write("warning: %s clipped %d px\n" % (png, clipped))
            frames += data
        with open(os.path.join(outdir, "alt%02d.h" % idx), "w") as fh:
            fh.write("/* auto-generated by tools/mkgfx.py: %s, 16 facings\n"
                     " * (UQM content: CC BY-NC-SA 2.5) - do not edit */\n" % stem)
            fh.write(c_array("alt_frames", bytes(frames)))

    sprites = bytearray()
    body.append("/* sprite colour per ship (ships64.c order) */\n")
    body.append(c_array("gfx_ship_colour", bytes(colours)))
    body.append("/* collision radius per ship, display pixels (copied into\n"
                " * weapons64.c g_ship_radius):\n * "
                + ", ".join(str(r) for r in radii) + " */\n")

    boom = bytearray()
    bd = os.path.join(base, "battle")
    booms = read_ani(os.path.join(bd, "boom-med.ani"))
    for png, hx, hy in booms:
        data, _, _ = sprite_frame(os.path.join(bd, png), hx, hy)
        boom += data
    sprites += boom
    z = rle0(bytes(sprites))
    body.append("/* explosion frames (%d x 64), zero-RLE packed (0x00,n = n zero\n"
                " * bytes): unpacked once into VIC bank 3 (render64.h) */\n"
                % len(booms))
    body.append("#define GFX_BOOM_FRAMES %d\n" % len(booms))
    body.append("#define GFX_SPRITES_SIZE %d\n" % len(sprites))
    body.append(c_array("gfx_boom_z", z))

    ast = bytearray()
    asts = read_ani(os.path.join(bd, "asteroid-sml.ani"))
    for png, hx, hy in asts:
        ast += mask8(os.path.join(bd, png), hx, hy)
    body.append("#define GFX_ASTEROID_FRAMES %d\n" % len(asts))
    body.append(c_array("gfx_asteroid_masks", ast))

    with open(out, "w") as fh:
        fh.write("/* auto-generated by tools/mkgfx.py from the UQM content tree\n"
                 " * (UQM content: CC BY-NC-SA 2.5, see ../uqm/COPYING) - do not edit */\n")
        fh.write("#ifndef GFX64_H\n#define GFX64_H\n\n")
        fh.write("#define GFX_NUM_SHIPS %d\n#define GFX_SHIP_FACINGS 16\n\n" % len(SHIPS))
        fh.write("\n".join(body))
        fh.write("\n#endif /* GFX64_H */\n")
    sys.stderr.write("wrote %s: ships=%d colours=%s radii=%s sprites %d -> %d bytes\n"
                     % (out, len(SHIPS), colours, radii, len(sprites), len(z)))


if __name__ == "__main__":
    main()
