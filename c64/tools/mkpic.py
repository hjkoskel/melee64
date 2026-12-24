#!/usr/bin/env python3
"""mkpic.py - the ships' loading-screen pictures, data/pics/pNN, from the
UQM ships' "big" sprites (frame 0: the ship facing up).

usage: mkpic.py UQM_SHIPS OUT_DIR [PREVIEW.png]

Each picture is multicolour characters (VIC-II multicolour text mode):
a source pixel becomes one multicolour pixel (two hires pixels wide)
and two rows tall, or twice that (k = 2) when the ship is small enough;
the picture is at most 14 x 13 cells and 160 characters (codes 96-255,
which the battle renders into anew after a load).  Colours: black
behind ($D021), two for the whole picture ($D022 / $D023, any of the
16) and one per cell (colour RAM, 0-7); each picture gets the pair, and
each cell its colour, that look closest to the sprite (every pair
tried).  Identical cells share a character; an empty cell is a space.

File (2-byte load address 0, then):
    cols, rows, chars, $D022, $D023
    cols x rows screen codes (32: empty, else 96 + the character)
    cols x rows colour RAM values (8 + the cell's colour)
    the characters' 8-byte patterns, zero-RLE packed (tools/mkgfx.py rle0)
    the description (DESC): a line count, then per line its colour (0-7)
    and its screen codes (at most 38, 0-terminated)
"""
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mkgfx import C64, SHIPS, rle0  # noqa: E402

MAX_COLS, MAX_ROWS, MAX_CHARS = 14, 13, 160

# what the ship does, in ships64 order: (FIRE, DOWN), written from this
# port's race code (game/races/*.c); each wraps to at most 2 lines
DESC = [
    ("HOMING NUCLEAR MISSILE",
     "POINT-DEFENCE LASER SHOOTS DOWN NEAR SHOTS AND FIGHTERS"),
    ("GUN, STRAIGHT AHEAD",
     "B.U.T.T.: A HOMING TORPEDO FIRED BACKWARDS"),
    ("LASER THAT AIMS ITSELF AT A NEAR ENEMY",
     "HYPERJUMP TO A RANDOM SPOT. NO INERTIA"),
    ("TWIN GUNS",
     "FORCE SHIELD: NO DAMAGE FOR A MOMENT"),
    ("DART GUN",
     "GLORY DEVICE: PRESS 3 TIMES TO EXPLODE, HITTING ALL NEAR"),
    ("HELLFIRE: A SHORT FLAME",
     "CLOAK: INVISIBLE UNTIL IT FIRES"),
    ("HOMING PLASMA, WEAKER AS IT AGES",
     "REGENERATE: 4 CREW FOR A FULL BATTERY"),
    ("FUSION BLAST",
     "FIGHTERS: THEY ATTACK, THEN BRING THEIR CREW BACK"),
    ("ACID BUBBLES THAT WANDER TOWARD THE ENEMY",
     "BLAZER: TURN INTO A COMET AND RAM"),
    ("CRYSTAL: HOLD TO FLY, RELEASE TO SHATTER",
     "DOGI: DRONES CHASE THE ENEMY, DRAIN ITS ENERGY"),
    ("MEGAWATT LASER. 3 ZAPSATS SHOOT AT SHOTS",
     "TRACTOR BEAM PULLS THE ENEMY CLOSE"),
    ("HEAVY CANNON, ITS RECOIL PUSHES BOTH SHIPS",
     "FURNACE: BURN CREW FOR ENERGY"),
    ("BLADES: RELEASE TO STOP, THEY CREEP AT THE ENEMY",
     "F.R.I.E.D.: A RING OF FIRE"),
    ("HOLD TO PUMP UP THE SHOT, DAMAGE 2 TO 16",
     "CONFUSION: THE ENEMY TURNS ON ITS OWN"),
    ("X-FORM: TWIN LASERS. Y-WING: HOMING MISSILES",
     "TRANSFORM BETWEEN THE TWO FORMS"),
    ("HOWITZER FROM THE TURRET",
     "+LEFT/RIGHT TURNS THE TURRET, +FIRE SENDS MARINES TO BOARD"),
    ("THREE SHOTS: AHEAD AND TO BOTH SIDES",
     "INSULT FOR ENERGY. HALF THE TIME REBORN"),
    ("LIGHTNING THAT SEEKS THE ENEMY",
     "HARVEST ASTEROIDS FOR ENERGY"),
    ("GLOB, STRAIGHT AHEAD",
     "HELD: THRUST AND TURN MOVE SIDEWAYS AND BACK"),
    ("DAGGER",
     "SONG: ENEMY CREW FLOAT OUT, PICK THEM UP"),
    ("HORN",
     "AFTERBURNER, LEAVING A TRAIL OF NAPALM"),
    ("ANTIMATTER CONE, SHORT RANGE",
     "RETRO JUMP BACKWARDS"),
    ("SIX LANCES",
     "SHIELD: HITS TURN INTO ENERGY"),
    ("LONG LASER. IT WARPS IN CLOSE TO THE ENEMY",
     "LIMPETS STICK TO THE ENEMY AND SLOW IT"),
    ("SPRAY OF SHOTS THAT SLOW DOWN",
     "TONGUE: 12 DAMAGE UP CLOSE"),
    ("THE GUNS FITTED: NOSE, SPREAD, SIDES, TAIL",
     "POINT-DEFENCE LASERS, IF FITTED"),
    ("HUNTING COMETS. 8 GENERATORS KEEP ITS GATE OPEN",
     "SENTINELS RAM. THE BOMB GOES IN THE SHUT GATE"),
]
TEXT_W = 38                 # columns 1..38


def text_lines(fire, down):
    """the description: (colour, line) pairs, FIRE cyan, DOWN yellow"""
    out = []
    for label, text, colour in (("FIRE: ", fire, 3), ("DOWN: ", down, 7)):
        words, line = text.split(), label
        lines = []
        for w in words:
            if len(line) + len(w) + (line != label) > TEXT_W:
                lines.append(line)
                line = " " * len(label)
            line += ("" if line.endswith(" ") else " ") + w
        lines.append(line)
        if len(lines) > 2:
            sys.exit("mkpic: too long: %s" % text)
        out += [(colour, l) for l in lines]
    return out


def dist(a, b):
    # weighted RGB (the eye: green most, blue least)
    return 2 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 3 * (a[2] - b[2]) ** 2


def load(path):
    """the sprite's pixels: None (transparent) or an (r, g, b)"""
    img = Image.open(path).convert("RGBA")
    w, h = img.size
    px = img.load()
    return w, h, [[None if px[x, y][3] < 128 or px[x, y][:3] == (0, 0, 0)
                   else px[x, y][:3] for x in range(w)] for y in range(h)]


def samatra(src):
    """the Sa-Matra: its -sml body and turret, 56 pixels wide (its
    -big picture is 296)"""
    d = os.path.join(src, "samatra")
    body = Image.open(os.path.join(d, "samatra-sml-000.png")).convert("RGBA")
    eye = Image.open(os.path.join(d, "samatra-sml-001.png")).convert("RGBA")
    body.alpha_composite(eye, (40 - 5, 17 - 4))     # the .ani hot spots
    w, h = 56, body.height * 56 // body.width
    img = body.resize((w, h), Image.LANCZOS)
    px = img.load()
    return w, h, [[None if px[x, y][3] < 128 or sum(px[x, y][:3]) < 60
                   else px[x, y][:3] for x in range(w)] for y in range(h)]


def cells_of(w, h, pix, k):
    """the picture's cells: rows x cols lists of 4 x 8 multicolour pixels"""
    cols, rows = -(-k * w // 4), -(-2 * k * h // 8)
    # centred in the cells
    ox, oy = (cols * 4 - k * w) // 2, (rows * 8 - 2 * k * h) // 2
    def at(mx, my):
        sx, sy = (mx - ox) // k if mx >= ox else -1, (my - oy) // (2 * k) if my >= oy else -1
        if 0 <= sx < w and 0 <= sy < h:
            return pix[sy][sx]
        return None
    return cols, rows, [[[at(cx * 4 + x, cy * 8 + y) for y in range(8) for x in range(4)]
                         for cx in range(cols)] for cy in range(rows)]


def convert(w, h, pix):
    for k in (2, 1):
        cols, rows, cells = cells_of(w, h, pix, k)
        if cols <= MAX_COLS and rows <= MAX_ROWS:
            nonempty = sum(1 for r in cells for c in r if any(c))
            if nonempty <= MAX_CHARS:
                break
    colours = sorted({p for r in cells for c in r for p in c if p})
    # each source colour's distance to each C64 colour
    d = {p: [dist(p, C64[i]) for i in range(16)] for p in colours}
    best = None
    for c1 in range(1, 16):
        for c2 in range(c1 + 1, 16):
            err = 0
            for r in cells:
                for c in r:
                    if not any(c):
                        continue
                    err += min(sum(min(d[p][0], d[p][c1], d[p][c2], d[p][c3])
                                   if p else 0 for p in c) for c3 in range(8))
            if best is None or err < best[0]:
                best = (err, c1, c2)
    _, c1, c2 = best
    screen, colram, chars = [], [], []
    index = {}
    for r in cells:
        for c in r:
            if not any(c):
                screen.append(32)
                colram.append(8)
                continue
            c3 = min(range(8), key=lambda c3: sum(
                min(d[p][0], d[p][c1], d[p][c2], d[p][c3]) if p else 0 for p in c))
            pal = [0, c1, c2, c3]
            bits = bytearray(8)
            for i, p in enumerate(c):
                v = 0 if p is None else min(range(4), key=lambda j: d[p][pal[j]])
                bits[i // 4] |= v << (6 - 2 * (i % 4))
            bits = bytes(bits)
            if bits not in index:
                index[bits] = len(chars)
                chars.append(bits)
            screen.append(96 + index[bits])
            colram.append(8 + c3)
    if len(chars) > MAX_CHARS:
        sys.exit("mkpic: %d characters" % len(chars))
    return cols, rows, c1, c2, screen, colram, chars


def preview(pics, path):
    """all pictures as the C64 shows them (a multicolour pixel 2 wide)"""
    W, H = 4 * 14 * 2 + 8, 8 * 13 + 8
    sheet = Image.new("RGB", (5 * W, (len(pics) + 4) // 5 * H), (40, 40, 40))
    for t, (cols, rows, c1, c2, screen, colram, chars) in enumerate(pics):
        bx, by = (t % 5) * W + 4, (t // 5) * H + 4
        for cy in range(rows):
            for cx in range(cols):
                code = screen[cy * cols + cx]
                if code == 32:
                    continue
                bits = chars[code - 96]
                pal = [0, c1, c2, colram[cy * cols + cx] & 7]
                for y in range(8):
                    for x in range(4):
                        col = C64[pal[(bits[y] >> (6 - 2 * x)) & 3]]
                        for dx in range(2):
                            sheet.putpixel((bx + cx * 8 + x * 2 + dx, by + cy * 8 + y), col)
    sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST)
    sheet.save(path)


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    pics = []
    total = 0
    for t, (name, stem) in enumerate(SHIPS):
        if name == "SAMATRA":
            w, h, pix = samatra(src)
        else:
            w, h, pix = load(os.path.join(src, stem + "-big-000.png"))
        p = convert(w, h, pix)
        cols, rows, c1, c2, screen, colram, chars = p
        data = (bytes((0, 0, cols, rows, len(chars), c1, c2)) + bytes(screen)
                + bytes(colram) + rle0(b"".join(chars)))
        lines = text_lines(*DESC[t])
        data += bytes((len(lines),))
        for colour, line in lines:
            data += bytes((colour,)) + bytes(
                ord(c) - 64 if "A" <= c <= "Z" else ord(c) for c in line) + b"\0"
        open(os.path.join(out, "p%02d" % t), "wb").write(data)
        total += -(-len(data) // 254)
        pics.append(p)
        print("p%02d %-10s %2dx%-2d cells %3d chars %4d bytes" % (
            t, name, cols, rows, len(chars), len(data)))
        for colour, line in lines:
            print("      |%-38s|" % line)
    print("mkpic: %d pictures, %d blocks" % (len(pics), total))
    if len(sys.argv) > 3:
        preview(pics, sys.argv[3])


main()
