#!/usr/bin/env python3
"""mkhyper.py - the hyperspace program's data from UQM's pictures
(C64FULLUQMPORT.md section 7.3): data/hyper64.h.

For the simulation (HYPER64_SIM_DATA, game/hyper64.c):
  - the flagship's mask in hyperspace (ships/flagship/hyperspace.ani,
    frames 0..15), exactly: a star, a globe or a portal is touched when
    its centre pixel is in it (as in UQM); for touching a circle, each
    row counts from its leftmost to its rightmost pixel (game/hyper64.c
    mask_circle finds them; a row with a gap counts as whole, the tool
    reports how many pixels that adds; no row may be empty);
  - the radius of each star's and portal's image (nav/hyperstars.ani,
    nav/quasispace.ani): the current star's glow and an open portal
    collide with the whole image in UQM, a circle here.

For the display (HYPER64_GFX_DATA, game/hyrender64.c), C64 sprites:
  - the flagship's 34 frames, hires, expanded (2x2 px), scaled 0.44;
  - hyperstars' 32 frames (18 stars, 5 portal sizes, 9 globe frames)
    and QuasiSpace's 6, multicolour: "01" dark (the shared colour 1,
    black), "10" the sprite's colour, "11" bright (shared colour 2,
    white); the globe and the Arilou world the other way round (their
    dark body the sprite's colour, black).  Stars and portals are expanded (4x2 px per pixel) and
    scaled 0.75, the globe is not (2x1 px) and scaled 0.9;
  - each sprite's hot spot, display pixels from its top left corner;
  - a 3x5 font for the panel as multicolour characters: "11" ink (the
    cell's colour) on "10" paper (the shared background colour 2), so
    that sprites with the background priority pass behind the panel.

usage: tools/mkhyper.py UQM_CONTENT_BASE OUT.h
"""
import os
import sys

from PIL import Image

SHIP_SCALE = 0.44
STAR_SCALE = 0.75
GLOBE_SCALE = 0.9


def ani(path):
    """[(png, hot x, hot y)] of a .ani file"""
    out = []
    d = os.path.dirname(path)
    for line in open(path):
        f = line.split()
        if len(f) >= 5:
            out.append((os.path.join(d, f[0]), int(f[3]), int(f[4])))
    return out


def rgba(png):
    return Image.open(png).convert("RGBA")


def classify(p):
    """a source pixel: None (clear), 1 dark, 2 body, 3 bright"""
    r, g, b, a = p
    if a < 128:
        return None
    lum = (r * 3 + g * 6 + b) / 10
    if lum < 50:
        return 1
    if lum > 190 and max(r, g, b) - min(r, g, b) < 70:
        return 3
    return 2


def sample(im, hot, scale, gx, gy, cw, ch, cx, cy):
    """the classes of the source pixels under grid cell (gx, gy), whose
    cells are cw x ch display pixels and whose hot spot is at display
    (cx, cy); the source is scaled by scale"""
    hx, hy = hot
    x0 = (gx * cw - cx) / scale + hx
    x1 = ((gx + 1) * cw - cx) / scale + hx
    y0 = (gy * ch - cy) / scale + hy
    y1 = ((gy + 1) * ch - cy) / scale + hy
    w, h = im.size
    counts = [0, 0, 0, 0]
    n = 0
    sx = x0
    # sample on a 4x4 sub-grid of the cell
    for i in range(4):
        for j in range(4):
            px = int(x0 + (x1 - x0) * (i + 0.5) / 4)
            py = int(y0 + (y1 - y0) * (j + 0.5) / 4)
            n += 1
            if 0 <= px < w and 0 <= py < h:
                c = classify(im.getpixel((px, py)))
                counts[0 if c is None else c] += 1
            else:
                counts[0] += 1
    return counts, n


def hires_sprite(png, hot):
    """24x21 hires, expanded: cells 2x2 display px, hot spot at (24, 20)"""
    im = rgba(png)
    rows = []
    for gy in range(21):
        bits = 0
        for gx in range(24):
            counts, n = sample(im, hot, SHIP_SCALE, gx, gy, 2, 2, 24, 20)
            if n - counts[0] >= n * 0.35:
                bits |= 1 << (23 - gx)
        rows += [bits >> 16, (bits >> 8) & 255, bits & 255]
    return rows + [0], (24, 20)


def mc_sprite(png, hot, scale, expanded, swap=False):
    """12x21 multicolour: cells 4x2 (expanded) or 2x1 display px; a cell
    mostly of dark speckles shows only when well covered; swap: dark is
    the sprite's colour and the mid tones the shared one (the globe)"""
    im = rgba(png)
    cw, ch = (4, 2) if expanded else (2, 1)
    cx, cy = (24, 20) if expanded else (12, 10)
    rows = []
    for gy in range(21):
        bits = 0
        for gx in range(12):
            counts, n = sample(im, hot, scale, gx, gy, cw, ch, cx, cy)
            v = 0
            opaque = n - counts[0]
            dark = counts[1] > counts[2] + counts[3]
            if opaque >= n * (0.6 if dark else 0.35):
                if counts[3] >= opaque * 0.3:
                    v = 3
                elif counts[2] >= counts[1]:
                    v = 2
                else:
                    v = 1
                if swap and v in (1, 2):
                    v = 3 - v
            bits |= v << (22 - gx * 2)
        rows += [bits >> 16, (bits >> 8) & 255, bits & 255]
    return rows + [0], (cx, cy)


def spans(png, hot):
    """rows of the mask: (top, [(l, r)]) relative to the hot spot, and the
    pixels the spans add"""
    im = rgba(png)
    w, h = im.size
    hx, hy = hot
    out = []
    extra = 0
    for y in range(h):
        xs = [x for x in range(w) if im.getpixel((x, y))[3] >= 128]
        if xs:
            out.append((min(xs) - hx, max(xs) - hx))
            extra += max(xs) - min(xs) + 1 - len(xs)
        else:
            out.append((1, 0))
    # trim empty rows
    top = -hy
    while out and out[0] == (1, 0):
        out.pop(0)
        top += 1
    while out and out[-1] == (1, 0):
        out.pop()
    return top, out, extra


def bitmask(png):
    """the mask's rows, ceil (w / 8) bytes each, the leftmost pixel in
    bit 7"""
    im = rgba(png)
    w, h = im.size
    out = []
    for y in range(h):
        for bx in range(0, w, 8):
            b = 0
            for x in range(bx, min(bx + 8, w)):
                if im.getpixel((x, y))[3] >= 128:
                    b |= 0x80 >> (x - bx)
            out.append(b)
    return out


def radius(png):
    im = rgba(png)
    bbox = im.getchannel("A").point(lambda a: 255 if a >= 128 else 0) \
        .getbbox()
    if not bbox:
        return 0
    return ((bbox[2] - bbox[0]) + (bbox[3] - bbox[1])) // 4


# the panel font, 3x5 ('#' ink)
FONT = {
    " ": ["...", "...", "...", "...", "..."],
    "0": ["###", "#.#", "#.#", "#.#", "###"],
    "1": [".#.", "##.", ".#.", ".#.", "###"],
    "2": ["###", "..#", "###", "#..", "###"],
    "3": ["###", "..#", ".##", "..#", "###"],
    "4": ["#.#", "#.#", "###", "..#", "..#"],
    "5": ["###", "#..", "###", "..#", "###"],
    "6": ["###", "#..", "###", "#.#", "###"],
    "7": ["###", "..#", ".#.", ".#.", ".#."],
    "8": ["###", "#.#", "###", "#.#", "###"],
    "9": ["###", "#.#", "###", "..#", "###"],
    "A": [".#.", "#.#", "###", "#.#", "#.#"],
    "B": ["##.", "#.#", "##.", "#.#", "##."],
    "C": [".##", "#..", "#..", "#..", ".##"],
    "D": ["##.", "#.#", "#.#", "#.#", "##."],
    "E": ["###", "#..", "##.", "#..", "###"],
    "F": ["###", "#..", "##.", "#..", "#.."],
    "G": [".##", "#..", "#.#", "#.#", ".##"],
    "H": ["#.#", "#.#", "###", "#.#", "#.#"],
    "I": ["###", ".#.", ".#.", ".#.", "###"],
    "J": ["..#", "..#", "..#", "#.#", ".#."],
    "K": ["#.#", "#.#", "##.", "#.#", "#.#"],
    "L": ["#..", "#..", "#..", "#..", "###"],
    "M": ["#.#", "###", "###", "#.#", "#.#"],
    "N": ["##.", "#.#", "#.#", "#.#", "#.#"],
    "O": [".#.", "#.#", "#.#", "#.#", ".#."],
    "P": ["##.", "#.#", "##.", "#..", "#.."],
    "Q": [".#.", "#.#", "#.#", "##.", ".##"],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
    "S": [".##", "#..", ".#.", "..#", "##."],
    "T": ["###", ".#.", ".#.", ".#.", ".#."],
    "U": ["#.#", "#.#", "#.#", "#.#", "###"],
    "V": ["#.#", "#.#", "#.#", "#.#", ".#."],
    "W": ["#.#", "#.#", "###", "###", "#.#"],
    "X": ["#.#", "#.#", ".#.", "#.#", "#.#"],
    "Y": ["#.#", "#.#", ".#.", ".#.", ".#."],
    "Z": ["###", "..#", ".#.", "#..", "###"],
    ".": ["...", "...", "...", "...", ".#."],
    ":": ["...", ".#.", "...", ".#.", "..."],
    "-": ["...", "...", "###", "...", "..."],
    "/": ["..#", "..#", ".#.", "#..", "#.."],
    "'": [".#.", ".#.", "...", "...", "..."],
    "?": ["##.", "..#", ".#.", "...", ".#."],
    "!": [".#.", ".#.", ".#.", "...", ".#."],
    ",": ["...", "...", "...", ".#.", "#.."],
    "(": [".#.", "#..", "#..", "#..", ".#."],
    ")": [".#.", "..#", "..#", "..#", ".#."],
    "+": ["...", ".#.", "###", ".#.", "..."],
}
FONT_ORDER = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.:-/'?!,()+"


def font_char(rows):
    """8 bytes: paper "10", ink "11"; the glyph on rows 1..5, columns 0..2"""
    out = []
    for y in range(8):
        b = 0
        for x in range(4):
            ink = 1 <= y <= 5 and x < 3 and rows[y - 1][x] == "#"
            b |= (3 if ink else 2) << (6 - 2 * x)
        out.append(b)
    return out


def carray(name, ctype, vals, per=16):
    out = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    out.append("};")
    return out


def main():
    base, dst = sys.argv[1:]
    ship = ani(os.path.join(base, "ships/flagship/hyperspace.ani"))
    stars = ani(os.path.join(base, "nav/hyperstars.ani"))
    quasi = ani(os.path.join(base, "nav/quasispace.ani"))
    if len(ship) != 34 or len(stars) != 32 or len(quasi) != 6:
        sys.exit("mkhyper: frame counts %d %d %d" % (len(ship), len(stars),
                                                     len(quasi)))
    L = ["/* hyper64.h - the hyperspace program's data from UQM's pictures,",
         " * generated by tools/mkhyper.py: do not edit. */",
         "#ifndef HYPER64_DATA_H", "#define HYPER64_DATA_H", "",
         "#define HY_SPR_SHIP   0         /* 34 flagship frames */",
         "#define HY_SPR_STARS  34        /* 32 hyperstars frames */",
         "#define HY_SPR_QUASI  66        /* 6 quasispace frames */",
         "#define HY_SPR_COUNT  72",
         "#define HY_FONT_CHARS %d" % len(FONT_ORDER),
         '#define HY_FONT_ORDER "%s"' % FONT_ORDER.replace("'", "\\'"), ""]

    # --- the simulation's data
    ls = []
    extra = 0
    for png, hx, hy in ship[:16]:
        top, rows, e = spans(png, (hx, hy))
        extra += e
        # mask_circle scans each row for its pixels: none may be empty
        assert top == -hy and len(rows) == rgba(png).size[1] \
            and (1, 0) not in rows, png
        ls += rows
    mw, mh, mhx, mhy, moff, mask = [], [], [], [], [], []
    for png, hx, hy in ship[:16]:
        w, h = rgba(png).size
        mw.append(w)
        mh.append(h)
        mhx.append(hx)
        mhy.append(hy)
        moff.append(len(mask))
        mask += bitmask(png)
    srad = [radius(p) for p, _, _ in stars]
    qrad = [radius(p) for p, _, _ in quasi]
    L += ["#ifdef HYPER64_SIM_DATA",
          "/* the flagship's mask, frames 0..15: frame f is hy_mask_w[f] x",
          " * hy_mask_h[f] pixels",
          " * with the hot spot at hy_mask_hx[f], hy_mask_hy[f]; its rows of",
          " * (w + 7) / 8 bytes from hy_mask[hy_mask_off[f]], the leftmost",
          " * pixel in bit 7 */"]
    L += carray("hy_mask_w", "ph_u8", mw)
    L += carray("hy_mask_h", "ph_u8", mh)
    L += carray("hy_mask_hx", "ph_u8", mhx)
    L += carray("hy_mask_hy", "ph_u8", mhy)
    L += carray("hy_mask_off", "ph_u16", moff)
    L += carray("hy_mask", "ph_u8", mask)
    L += ["/* the radius of each image (UQM display px) */"]
    L += carray("hy_star_rad", "ph_u8", srad)
    L += carray("hy_quasi_rad", "ph_u8", qrad)
    L += ["#endif", ""]

    # --- the display's data
    spr, hot = [], []
    for png, hx, hy in ship:
        d, h = hires_sprite(png, (hx, hy))
        spr += d
        hot.append(h)
    for k, (png, hx, hy) in enumerate(stars):
        globe = k >= 23
        d, h = mc_sprite(png, (hx, hy), GLOBE_SCALE if globe else STAR_SCALE,
                         not globe, globe)
        spr += d
        hot.append(h)
    for k, (png, hx, hy) in enumerate(quasi):
        im = rgba(png)
        scale = min(STAR_SCALE, 46.0 / im.size[0], 40.0 / im.size[1])
        d, h = mc_sprite(png, (hx, hy), scale, True, k == 5)
        spr += d
        hot.append(h)
    font = []
    for c in FONT_ORDER:
        font += font_char(FONT[c])
    L += ["#ifdef HYPER64_GFX_DATA",
          "/* 72 sprites of 64 bytes: the flagship (hires, expanded), the",
          " * hyperstars frames and the quasispace frames (multicolour; the",
          " * globe's 23..31 not expanded, the rest expanded) */"]
    L += carray("hy_sprites", "ph_u8", spr)
    L += ["/* the panel font: HY_FONT_ORDER's characters, 8 bytes each */"]
    L += carray("hy_font", "ph_u8", font)
    L += ["#endif", "", "#endif", ""]
    open(dst, "w").write("\n".join(L))
    print("mkhyper: %d sprites, %d span rows (+%d px in gaps), mask %d "
          "bytes, %d glyphs" % (len(spr) // 64, len(ls), extra, len(mask),
                                len(FONT_ORDER)))


main()
