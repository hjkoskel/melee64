#!/usr/bin/env python3
"""
png2c64.py - convert UQM PNG assets to Commodore 64 formats.

UQM ship/graphics PNGs are palette-mode images using a 16-colour palette
whose indices happen to be close to (but not identical to) the C64 palette.
This tool quantises each source pixel to the nearest C64 colour and emits
data in C64-native formats, as C header arrays (for #include into the C89
game code) and/or raw binaries.

Host-only development tool (not C89 - it runs on the build PC).

Sub-commands
------------
  palette            print the UQM->C64 colour mapping
  sprite             PNG frame(s) -> C64 sprite data (hires 24x21 or mc 12x21)
  charset            8x8 glyph PNGs (or one sheet) -> 2 KiB charset ROM
  bitmap             PNG -> C64 screen-RAM image (hires or multicolour)
  ani                list frames of a .ani file in load order

Examples
--------
  ./png2c64.py palette
  ./png2c64.py sprite uqm/content/base/ships/human/cruiser-big-000.png \
        --mode mc --out c64/data/human_cruiser.h --name human_cruiser
  ./png2c64.py charset uqm/content/base/fonts/... --out c64/data/charset.h
"""

import argparse
import glob
import os
import sys

try:
    from PIL import Image
except ImportError:
    sys.stderr.write("error: Pillow (PIL) is required: pip install Pillow\n")
    sys.exit(1)


# ---------------------------------------------------------------------------
#  C64 palette (must match c64/vicii.c vicii_palette)
# ---------------------------------------------------------------------------
C64_PALETTE = [
    (0x00, 0x00, 0x00),  # 0  black
    (0xFF, 0xFF, 0xFF),  # 1  white
    (0x68, 0x37, 0x2B),  # 2  red
    (0x70, 0xA4, 0xB2),  # 3  cyan
    (0x6F, 0x3D, 0x86),  # 4  purple
    (0x58, 0x8D, 0x43),  # 5  green
    (0x35, 0x28, 0x79),  # 6  blue
    (0xB8, 0xC7, 0x6F),  # 7  yellow
    (0x6F, 0x4F, 0x25),  # 8  orange
    (0x43, 0x39, 0x00),  # 9  brown
    (0x9A, 0x67, 0x59),  # A  light red
    (0x44, 0x44, 0x44),  # B  dark grey
    (0x6C, 0x6C, 0x6C),  # C  grey
    (0x9A, 0xD2, 0x84),  # D  light green
    (0x6C, 0x5E, 0xB5),  # E  light blue
    (0x95, 0x95, 0x95),  # F  light grey
]


def nearest_c64(rgb):
    """Return the C64 palette index nearest to an (r,g,b) tuple."""
    best, best_d = 0, None
    for i, c in enumerate(C64_PALETTE):
        d = (rgb[0] - c[0]) ** 2 + (rgb[1] - c[1]) ** 2 + (rgb[2] - c[2]) ** 2
        if best_d is None or d < best_d:
            best, best_d = i, d
    return best


def uqm_palette_map(img):
    """Build a 256-entry LUT: source palette index -> C64 colour index.

    UQM PNGs are palette-mode; index 0 is conventionally transparent.
    Returns (lut, transparent_index) where transparent_index is the source
    palette index used as transparency (from the .ani, or 0).
    """
    pal = img.getpalette()
    if pal is None:
        pal = [0] * 768
    # pad to 256 entries
    pal = list(pal) + [0] * (768 - len(pal))
    lut = []
    for i in range(256):
        r, g, b = pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]
        lut.append(nearest_c64((r, g, b)))
    return lut


# ---------------------------------------------------------------------------
#  C64 data packing
# ---------------------------------------------------------------------------
def pack_hires_row(bits):
    """Pack 24 boolean pixels (MSB-first) into 3 bytes."""
    out = bytearray(3)
    for x in range(24):
        if bits[x]:
            out[x >> 3] |= 0x80 >> (x & 7)
    return out


def pack_mc_row(vals):
    """Pack 12 two-bit colour values into 3 bytes (4 pixels/byte, MSB first).

    Matches the fake VIC-II's MC sprite model (c64/vicii.c draw_sprite).
    NOTE: real-hardware MC sprite geometry is a Phase-1 verification item.
    """
    out = bytearray(3)
    for x in range(12):
        v = vals[x] & 3
        # pixel x occupies bits (7-2*(x%4)) .. within its byte
        shift = 6 - 2 * (x & 3)
        out[x >> 2] |= v << shift
    return out


def resample_to(img, w, h):
    """Scale/crop a palette image to w x h, returning list of C64 colour
    indices per pixel (row-major), with -1 for transparent."""
    im = img.convert("RGBA")
    im = im.resize((w, h), Image.NEAREST)
    px = im.load()
    lut = uqm_palette_map(img)
    # transparency: source palette index 0 (UQM convention)
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 128:
                row.append(-1)
            else:
                # map through the *source* palette index
                # (we converted to RGBA, so re-derive index via nearest)
                row.append(nearest_c64((r, g, b)))
        rows.append(row)
    return rows


def sprite_hires(rows, w=24, h=21):
    """Convert a pixel grid (list of C64 indices, -1=transparent) to C64
    hires sprite data: 21 rows x 3 bytes, 1 bit/pixel, MSB=left."""
    data = bytearray()
    for y in range(h):
        src = rows[y] if y < len(rows) else [-1] * w
        bits = []
        for x in range(w):
            v = src[x] if x < len(src) else -1
            bits.append(1 if v >= 0 else 0)
        data += pack_hires_row(bits)
    return bytes(data)


def sprite_mc(rows, w=12, h=21):
    """Convert to C64 MC sprite data: 21 rows x 3 bytes, 2 bits/pixel.

    Colour values 0..3 map to: 0=transparent/background, 1..3 = the three
    MC sprite colours (sprite colour register + MM0/MM1).  We map source
    C64 colour indices onto 0..3 by grouping.
    """
    data = bytearray()
    for y in range(h):
        src = rows[y] if y < len(rows) else [-1] * w
        vals = []
        for x in range(w):
            v = src[x] if x < len(src) else -1
            if v < 0:
                vals.append(0)
            else:
                # map a 16-colour index into 1..3 (keep some distinction)
                vals.append(1 + (v % 3))
        data += pack_mc_row(vals)
    return bytes(data)


def emit_c_array(name, data, per_line=12):
    lines = []
    lines.append("static const unsigned char %s[] = {" % name)
    for i in range(0, len(data), per_line):
        chunk = data[i:i + per_line]
        lines.append("    " + " ".join("0x%02x," % b for b in chunk))
    lines.append("};")
    lines.append("#define %s_SIZE %d" % (name, len(data)))
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
#  Sub-commands
# ---------------------------------------------------------------------------
def cmd_palette(args):
    print("UQM palette index -> C64 colour (nearest RGB):")
    # Build a representative UQM palette (the one UQM ships use)
    uqm = [
        (0, 0, 0), (0, 0, 168), (0, 168, 0), (0, 168, 168),
        (168, 0, 0), (168, 0, 168), (168, 84, 0), (168, 168, 168),
        (84, 84, 84), (84, 84, 252), (84, 252, 84), (84, 252, 252),
        (252, 84, 84), (252, 84, 252), (252, 252, 84), (252, 252, 252),
    ]
    for i, rgb in enumerate(uqm):
        c = nearest_c64(rgb)
        print("  UQM %2d %-16s -> C64 %2d %s" %
              (i, str(rgb), c, str(C64_PALETTE[c])))


def cmd_sprite(args):
    files = sorted(glob.glob(args.input)) if any(c in args.input for c in "*?[") else [args.input]
    if not files:
        sys.exit("no input files matched: %s" % args.input)
    all_data = []
    for f in files:
        img = Image.open(f)
        if args.mode == "mc":
            rows = resample_to(img, 12, 21)
            data = sprite_mc(rows)
        else:
            rows = resample_to(img, 24, 21)
            data = sprite_hires(rows)
        all_data.append((os.path.basename(f), data))
        sys.stderr.write("converted %s (%d bytes)\n" % (f, len(data)))

    if args.raw:
        with open(args.raw, "wb") as fh:
            for name, data in all_data:
                fh.write(data)
        sys.stderr.write("wrote %s (%d frames x %d bytes)\n" %
                         (args.raw, len(all_data),
                          len(all_data[0][1]) if all_data else 0))

    if args.out:
        with open(args.out, "w") as fh:
            fh.write("/* auto-generated by png2c64.py - do not edit */\n")
            fh.write("#ifndef %s_H\n#define %s_H\n\n" %
                     (args.name.upper(), args.name.upper()))
            names = []
            for name, data in all_data:
                arr = args.name + "_" + sanitize(name)
                names.append(arr)
                fh.write(emit_c_array(arr, data))
            # pointer table + count so host viewers can loop over frames
            fh.write("\nstatic const unsigned char *%s_ptrs[] = {\n" %
                     args.name)
            for arr in names:
                fh.write("    %s,\n" % arr)
            fh.write("};\n")
            fh.write("#define %s_COUNT %d\n" % (args.name, len(names)))
            fh.write("\n#endif\n")
        sys.stderr.write("wrote %s (%d frames)\n" % (args.out, len(names)))
    else:
        for name, data in all_data:
            sys.stdout.buffer.write(data)


def sanitize(name):
    out = []
    for ch in name:
        if ch.isalnum() or ch == "_":
            out.append(ch)
        else:
            out.append("_")
    return "".join(out)


def cmd_charset(args):
    # Placeholder: build a charset from 8x8 glyph images.
    sys.exit("charset sub-command: TODO (Phase 1)")


def cmd_bitmap(args):
    sys.exit("bitmap sub-command: TODO (Phase 1)")


def cmd_ani(args):
    with open(args.ani) as fh:
        for line in fh:
            parts = line.split()
            if len(parts) >= 5:
                fn, trans, cmap, hx, hy = parts[:5]
                print("%s transparent=%s cmap=%s hotspot=(%s,%s)" %
                      (fn, trans, cmap, hx, hy))


def main():
    p = argparse.ArgumentParser(description="UQM PNG -> C64 asset converter")
    sub = p.add_subparsers(dest="cmd")

    sp = sub.add_parser("palette")
    sp.set_defaults(func=cmd_palette)

    sp = sub.add_parser("sprite")
    sp.add_argument("input")
    sp.add_argument("--mode", choices=["hires", "mc"], default="hires")
    sp.add_argument("--out")
    sp.add_argument("--raw")
    sp.add_argument("--name", default="sprite")
    sp.set_defaults(func=cmd_sprite)

    sp = sub.add_parser("charset")
    sp.add_argument("input")
    sp.add_argument("--out")
    sp.set_defaults(func=cmd_charset)

    sp = sub.add_parser("bitmap")
    sp.add_argument("input")
    sp.add_argument("--out")
    sp.set_defaults(func=cmd_bitmap)

    sp = sub.add_parser("ani")
    sp.add_argument("ani")
    sp.set_defaults(func=cmd_ani)

    args = p.parse_args()
    if not hasattr(args, "func"):
        p.print_help()
        sys.exit(1)
    args.func(args)


if __name__ == "__main__":
    main()