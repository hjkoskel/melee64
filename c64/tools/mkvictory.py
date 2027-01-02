#!/usr/bin/env python3
"""mkvictory.py - UQM's victory sequences (cutscene/ending/victory1.txt:
the flagship flies into the Sa-Matra, its escape pod out; victory2.txt:
the countdown from the pod, the blast) as the SLIDES program's
animations (game/main_slides.c ANIM, C64FULLUQMPORT.md Phase 9), for
tools/mkslides.py: the story disk's files sa1 and sa2.

The look: UQM's scripts drawn as UQM draws them (intro.c
DoPresentation: DRAW, SAVEBG, RESTBG, the SIS: the flagship's skeleton
with the Chmmr's fit, starbase.c / chmmrc.c), at each of their times.
What stays is the picture (tools/mkslides.py's conversion); what moves
is hardware sprites (multicolour; expanded where an object is large);
where a change is too big for the sprites (the countdown's Sa-Matra
close by, the blast) the picture's changed cells.  The countdown's
digits are two hires sprites the C64 draws (its font in the file).

An animation (loaded at main_slides.c's big buffer; words low byte
first):
  +0  word  the sprites' blocks' offset in the file (64 bytes each)
  +2  byte  $D025, +3 byte $D026 (the sprites' shared colours)
  +4  word  the timer's font's offset (0: no timer), +6 word its X,
  +8  byte  its Y
  +9  the events, each: word its time (PAL frames from the start),
      byte its kind:
    0  the end (its time: the last picture's end)
    1  cells: word n, word its bytes unpacked, n packed bytes
       (tools/mkslides.py pack) of: runs
       (byte cells kept, byte cells changed; 255 0: 255 kept, on; 0 0:
       the end), then each changed cell's 10 bytes (its bitmap's 8,
       its screen colour, its colour RAM's)
    2  sprites: byte n (sprites 0..n-1, the rest off but the timer's),
       then each: byte flags (1 X expanded, 2 Y expanded, 4 X bit 8),
       byte X, byte Y, byte colour, word its block
    3  the timer: byte its value (tenths), byte its colour (0: off)
The timer's font: 13 rows of 6 bytes (its fixed part, the point), 3
bytes of each digit's place (the byte its 3 columns start at), then
for each place and digit 13 rows of 3 bytes.

  tools/mkvictory.py UQM_CONTENT OUT_DIR [PREVIEW_PREFIX]
"""
import io
import math
import os
import sys

import numpy as np
from PIL import Image

import mkslides as ms

FRAME_MS = 20
SHIP_SCALE = 0.9        # (the close flagship in 6 expanded sprites)
SPR_X0, SPR_Y0 = 24, 50
VIS_BOTTOM = 191        # UQM's lines the C64 shows (the picture's 168)
TIMER_BOX = (138, 160, 180, 183)
RAW_MAX = 2048          # a cells event's unpacked bytes, at most
# the Chmmr's fit (chmmrc.c): the drives, the jets, the bomb in module
# slots 0-9; the last 6 the player's (some)
SIS_MODULES = [18, 19, 17, 15, 14, 15, 17, 18, 19, 16, 3, 3, 4, 4, 5, 5]

PAL = np.array(ms.C64_PALETTE, dtype=np.int32)
DIST = ((PAL[:, None, :] - PAL[None, :, :]) ** 2).sum(-1)


def line_of(y):
    """UQM's y: the picture's line (mkslides.py: 200 to 184, 8 cut)"""
    return y * (ms.SCALED / 200.0) - (ms.SCALED - ms.ROWS * 8) // 2


# --- UQM's drawing -------------------------------------------------------

def sis_image(content):
    sk = Image.open(os.path.join(
        content, "cutscene/ending/fs_skeleton-000.png")).convert("RGBA")
    mods = [ln.split()[0] for ln in open(
        os.path.join(content, "ui/outfitmodules.ani")) if ln.strip()]

    def put(piece, x, y):
        m = Image.open(os.path.join(content, "ui", mods[piece]))
        sk.alpha_composite(m.convert("RGBA"), (x, y))
    # (sis.h: DRIVE_TOP, JET_TOP, MODULE_TOP; intro.c MODULE_YOFS_P -79)
    for i in range(11):
        put(1, 33 + i * 12, 65 + 21 - 79)
    for i in range(8):
        put(2, 70 + i * 12, 73 + 21 - 79)
    for i, p in enumerate(SIS_MODULES):
        put(p, 17 + i * 12, 96 + 21 - 79)
    return sk


def steps(content, name, sis=None):
    """the script's pictures: (its time in ms, the background (the
    first full-screen draw), the objects drawn on it: (RGBA, x, y))"""
    d = os.path.join(content, "cutscene/ending")
    ani = [ln.split() for ln in open(os.path.join(d, name + ".ani"))
           if ln.strip()]
    fr = [(Image.open(os.path.join(d, a[0])).convert("RGBA"),
           int(a[3]), int(a[4])) for a in ani]
    bg = None
    objs, saved = [], []
    t = base = 0
    out = []
    for op, arg in ms.entries(os.path.join(d, name + ".txt")):
        w = arg[0].split()
        if op == "RESYNC":
            base = t
        elif op in ("SYNC", "DSYNC"):
            out.append((t, bg, list(objs)))
            t = max(t, base + int(w[0]))
        elif op == "SAVEBG":
            saved = list(objs)
        elif op == "RESTBG":
            objs = list(saved)
        elif op == "DRAW" and w[0].upper() == "SIS":
            x, y, sc, an = map(int, w[1:5])
            sc = sc * SHIP_SCALE
            im = sis.resize((max(1, round(sis.width * sc / 256)),
                             max(1, round(sis.height * sc / 256))),
                            Image.BOX)
            if an:
                im = im.rotate(an, expand=True, resample=Image.BILINEAR)
            objs.append((im, x - im.width // 2, y - im.height // 2))
        elif op == "DRAW":
            i = int(w[0])
            x = int(w[1]) if len(w) > 1 else 0
            y = int(w[2]) if len(w) > 2 else 0
            sc = int(w[3]) if len(w) > 3 else 256
            im, hx, hy = fr[i]
            if im.size == (320, 200) and bg is None:
                bg = im
                continue
            if sc != 256:
                im = im.resize((max(1, round(im.width * sc / 256)),
                                max(1, round(im.height * sc / 256))),
                               Image.BOX)
                hx, hy = round(hx * sc / 256), round(hy * sc / 256)
            objs.append((im, x - hx, y - hy))
    out.append((t, bg, list(objs)))
    return out


def flatten(bg, objs):
    im = bg.copy() if bg else Image.new("RGBA", (320, 200), (0, 0, 0, 255))
    for o, x, y in objs:
        im.paste(o, (x, y), o)
    return im


# --- the picture's cells ---------------------------------------------------

def cells_of(im):
    b = io.BytesIO()
    im.convert("RGB").save(b, "PNG")
    b.seek(0)
    d, look = ms.convert(b)
    n = ms.ROWS * ms.COLS
    bmp, scr, col = d[:n * 8], d[n * 8:n * 9], d[n * 9:]
    return [bmp[i * 8:i * 8 + 8] + bytes([scr[i], col[i]])
            for i in range(n)], look


def delta(prev, cur):
    """an event 1's unpacked bytes (the module's doc)"""
    n = len(cur)
    runs, data = bytearray(), bytearray()
    i = 0
    while i < n:
        j = i
        while j < n and cur[j] == prev[j]:
            j += 1
        if j == n:
            break
        k = j
        while k < n and cur[k] != prev[k] and k - j < 255:
            k += 1
        sk = j - i
        while sk > 254:
            runs += bytes([255, 0])
            sk -= 255
        runs += bytes([sk, k - j])
        for q in range(j, k):
            data += cur[q]
        i = k
    return bytes(runs + bytes([0, 0]) + data)


# --- sprites ---------------------------------------------------------------

class Spr:
    """a sprite: its place, expansion, its pixels (21 x 12: RGB, alpha)"""
    def __init__(self, x, y, xe, ye, rgb, a):
        self.x, self.y, self.xe, self.ye = x, y, xe, ye
        self.rgb, self.a = rgb, a
        self.colour = 1
        self.block = None


def crop_alpha(im):
    bb = im.getchannel("A").point(lambda v: 255 if v >= 128 else 0)\
        .getbbox()
    return bb


def layout(im, x0, y0, max_n, min_scale=0.8):
    """an object (RGBA at UQM's x0, y0) as sprites, or None"""
    bb = crop_alpha(im)
    if not bb:
        return []
    im = im.crop(bb)
    x0 += bb[0]
    y0 += bb[1]
    scale = 1.0
    while scale >= min_scale - 1e-6:
        w = im.width * scale
        h = im.height * scale
        for xe, ye in ((0, 0), (1, 1)):
            pw = 4 if xe else 2             # UQM's pixels a sprite's
            lh = 2 if ye else 1             # lines a sprite's row
            sw = max(1, math.ceil(w / pw))
            sh = max(1, round(h * ms.SCALED / 200.0 / lh))
            cols = math.ceil(sw / 12)
            rows = math.ceil(sh / 21)
            ly0 = line_of(y0)
            vis = []
            for r in range(rows):
                top = ly0 + r * 21 * lh
                if top >= line_of(VIS_BOTTOM) or top + 21 * lh <= 0:
                    continue
                for c in range(cols):
                    left = x0 + c * 12 * pw
                    if left >= 320 or left + 12 * pw <= 0:
                        continue
                    vis.append((c, r))
            if len(vis) > max_n:
                continue
            # the pixels: premultiplied, box-scaled
            a = np.asarray(im, dtype=np.float64) / 255.0
            pre = a[:, :, :3] * a[:, :, 3:4]
            pm = Image.fromarray(np.uint8(np.concatenate(
                [pre, a[:, :, 3:4]], 2) * 255 + 0.5), "RGBA")
            pm = pm.resize((sw, sh), Image.BOX)
            p = np.asarray(pm, dtype=np.float64) / 255.0
            alpha = p[:, :, 3]
            rgb = np.where(alpha[:, :, None] > 0,
                           p[:, :, :3] / np.maximum(alpha, 1e-6)[:, :, None],
                           0) * 255
            canvas = np.zeros((rows * 21, cols * 12, 3))
            cal = np.zeros((rows * 21, cols * 12), dtype=bool)
            canvas[:sh, :sw] = rgb
            cal[:sh, :sw] = alpha >= 0.5
            out = []
            for c, r in vis:
                x = SPR_X0 + round(x0) + c * 12 * pw
                y = SPR_Y0 + round(ly0) + r * 21 * lh
                if x < 0 or y < 0 or y > 255:
                    continue
                out.append(Spr(x, y, xe, ye,
                               canvas[r * 21:r * 21 + 21, c * 12:c * 12 + 12],
                               cal[r * 21:r * 21 + 21, c * 12:c * 12 + 12]))
            return out
        scale -= 0.05
        im = im.resize((max(1, round(im.width * 0.95)),
                        max(1, round(im.height * 0.95))), Image.BOX)
    return None


def nearest_idx(rgb):
    d = ((rgb[..., None, :] - PAL[None, None, :, :]) ** 2).sum(-1)
    return d.argmin(-1)


def colours(sprites):
    """the shared colours (best over all), each sprite's own"""
    hs = []
    for s in sprites:
        idx = nearest_idx(s.rgb)[s.a]
        hs.append(np.bincount(idx.ravel(), minlength=16))
    if not hs:
        return 11, 12
    H = np.array(hs)
    best = None
    for m1 in range(16):
        for m2 in range(m1 + 1, 16):
            mab = np.minimum(DIST[:, m1], DIST[:, m2])
            errs = np.stack([H @ np.minimum(mab, DIST[:, c])
                             for c in range(16)], 1)
            e = errs.min(1).sum()
            if best is None or e < best[0]:
                best = (e, m1, m2, errs.argmin(1))
    _, m1, m2, own = best
    for s, c in zip(sprites, own):
        s.colour = int(c)
    return m1, m2


def block_of(s, m1, m2):
    pal = [m1, s.colour, m2]            # %01, %10, %11
    out = bytearray()
    for r in range(21):
        for bx in range(3):
            b = 0
            for k in range(4):
                x = bx * 4 + k
                v = 0
                if s.a[r, x]:
                    rgb = s.rgb[r, x]
                    v = 1 + min(range(3), key=lambda i: (
                        (PAL[pal[i]] - rgb) ** 2).sum())
                b = b << 2 | v
            out.append(b)
    return bytes(out + b"\0")


# --- the timer (victory2) ----------------------------------------------------

def lit(rgb):
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    m = rgb.max(-1)
    return (m > 120) & ~((abs(r - 64) < 40) & (abs(g - 64) < 40))


def timer_font(frames):
    """the digits' shapes (the tenths' place, every digit shown), the
    places, the point: the font's bytes, the sprites' X, Y, the colour
    by value"""
    x0, y0, x1, y1 = TIMER_BOX
    masks = {}
    for t, im in frames:
        if t > 10000 or t % 100:
            continue
        a = np.asarray(im.convert("RGB"), dtype=np.int32)[y0:y1, x0:x1]
        masks[100 - t // 100] = lit(a)
    # the columns lit: the places' starts
    allm = np.zeros_like(masks[100])
    for m in masks.values():
        allm |= m
    fixed = np.ones_like(masks[100])
    for m in masks.values():
        fixed &= m
    cols = np.where(allm.any(0))[0]
    rows = np.where(allm.any(1))[0]
    top, bot = rows.min(), rows.max() + 1
    # places: groups of columns lit (not the point's)
    var = allm & ~fixed
    vc = np.where(var.any(0))[0]
    groups = []
    for c in vc:
        if groups and c - groups[-1][-1] <= 2:
            groups[-1].append(c)
        else:
            groups.append([c])
    places = [(g[0], g[-1] + 1) for g in groups if len(g) > 3]
    for g in groups:                    # (the point, where not lit
        if len(g) <= 3:                 # always: fixed)
            fixed[:, g[0]:g[-1] + 1] |= allm[:, g[0]:g[-1] + 1]
    assert len(places) == 3, places
    gw = max(b - a for a, b in places)
    lines = 13
    src_rows = [top + min(bot - top - 1, int(round(i * 200.0 / ms.SCALED)))
                for i in range(lines)]
    left = cols.min()

    def rowbits(m, c0, c1):
        """13 rows of 48 bits: the mask's columns c0..c1 at their place"""
        out = []
        for sy in src_rows:
            v = 0
            for c in range(c0, c1):
                if m[sy, c]:
                    v |= 1 << int(47 - (c - left))
            out.append(v)
        return out
    base = rowbits(fixed, 0, fixed.shape[1])
    font = bytearray()
    for v in base:
        font += v.to_bytes(6, "big")
    glyph = {}
    for val, m in masks.items():
        d = val % 10
        if d not in glyph:
            a, b = places[2]
            glyph[d] = [[m[sy, c] for c in range(a, a + gw)]
                        for sy in src_rows]
    assert len(glyph) == 10
    offs = []
    for a, b in places:
        offs.append(int((a - left) // 8))
    font += bytes(offs)
    for (a, b), off in zip(places, offs):
        for d in range(10):
            for r in range(lines):
                v = 0
                for k, on in enumerate(glyph[d][r]):
                    if on:
                        v |= 1 << int(47 - (a - left + k))
                bs = v.to_bytes(6, "big")
                assert not any(bs[:off]) and not any(bs[off + 3:]), \
                    "a digit over 3 bytes"
                font += bs[off:off + 3]
    x = int(SPR_X0 + x0 + left)
    y = int(SPR_Y0 + round(line_of(y0 + top)))
    return bytes(font), x, y


def timer_colour(im):
    x0, y0, x1, y1 = TIMER_BOX
    a = np.asarray(im.convert("RGB"), dtype=np.int32)[y0:y1, x0:x1]
    m = lit(a)
    if not m.any():
        return 0
    rgb = a[m].mean(0)
    return int(((PAL - rgb) ** 2).sum(-1).argmin())


# --- the animations --------------------------------------------------------

class Anim:
    def __init__(self):
        self.events = []        # (frame, kind, payload)
        self.blocks = []
        self.bix = {}
        self.sprites = []       # (event index, [Spr])
        self.raw_max = 0
        self.cells = [bytes(10)] * (ms.ROWS * ms.COLS)
        self.looks = []

    def at(self, ms_t):
        return int(round(ms_t / FRAME_MS))

    def pic(self, t, im):
        """the cells changed, in parts of at most RAW_MAX unpacked
        bytes (the C64's buffer), each an event at the same time"""
        c, look = cells_of(im)
        ch = [i for i in range(len(c)) if c[i] != self.cells[i]]
        part = list(self.cells)
        k = 0
        while k < len(ch):
            j = k
            cur = list(part)
            while j < len(ch):
                cur[ch[j]] = c[ch[j]]
                if len(delta(part, cur)) > RAW_MAX:
                    cur[ch[j]] = part[ch[j]]
                    break
                j += 1
            d = delta(part, cur)
            z = ms.pack(d)
            assert ms.unpack(z, len(d)) == d
            self.raw_max = max(self.raw_max, len(d))
            self.events.append([self.at(t), 1,
                                len(z).to_bytes(2, "little")
                                + len(d).to_bytes(2, "little") + z])
            part = cur
            k = j
        self.cells = c
        self.looks.append(look)

    def spr(self, t, sprites):
        self.events.append([self.at(t), 2, sprites])

    def timer(self, t, val, colour):
        self.events.append([self.at(t), 3, bytes([val, colour])])

    def build(self, timer=None):
        allspr = [s for e in self.events if e[1] == 2 for s in e[2]]
        m1, m2 = colours(allspr)
        for e in self.events:
            if e[1] != 2:
                continue
            b = bytearray([len(e[2])])
            for s in e[2]:
                data = block_of(s, m1, m2)
                if data not in self.bix:
                    self.bix[data] = len(self.blocks)
                    self.blocks.append(data)
                b += bytes([s.xe | s.ye << 1 | (4 if s.x > 255 else 0),
                            s.x & 255, s.y, s.colour])
                b += self.bix[data].to_bytes(2, "little")
            e[2] = bytes(b)
        body = bytearray()
        for f, k, p in self.events:
            body += f.to_bytes(2, "little") + bytes([k]) + p
        font = b""
        tx = ty = 0
        if timer:
            font, tx, ty = timer
        head = 9
        font_at = head + len(body) if font else 0
        blk_at = head + len(body) + len(font)
        out = (blk_at.to_bytes(2, "little") + bytes([m1, m2])
               + font_at.to_bytes(2, "little") + tx.to_bytes(2, "little")
               + bytes([ty]) + body + font + b"".join(self.blocks))
        return bytes(out), (m1, m2)


def victory1(content):
    """the flagship to the Sa-Matra, the pod out: the picture, then
    sprites"""
    a = Anim()
    sis = sis_image(content)
    st = steps(content, "victory1", sis)
    a.pic(0, st[0][1])
    fails = 0
    prev = None
    for k, (t, bg, objs) in enumerate(st[:-1]):
        # a new look every other step (8 a second), the places at each
        # (the last look moved by its object's centre)
        sp = []
        now = []
        for i, (o, x, y) in enumerate(reversed(objs)):  # (the last in
            cx = x + o.width / 2.0                      # front)
            cy = line_of(y + o.height / 2.0)
            if k % 2 and prev and len(prev) == len(objs):
                pcx, pcy, ps = prev[i]
                s = []
                for q in ps:
                    n = Spr(q.x + round(cx - pcx), q.y + round(cy - pcy),
                            q.xe, q.ye, q.rgb, q.a)
                    if 0 <= n.y <= 255 and n.x >= 0:
                        s.append(n)
                now.append((pcx, pcy, ps))
            else:
                s = layout(o, x, y, 8 - len(sp))
                if s is None:
                    fails += 1
                    s = []
                now.append((cx, cy, s))
            sp += s[:8 - len(sp)]
        prev = now
        a.spr(t, sp)
    a.events.append([a.at(st[-1][0]), 0, b""])
    return a, fails


def victory2(content):
    """the countdown: the cockpit, the Sa-Matra going (cells while
    near, then sprites), the digits, the blast (cells)"""
    a = Anim()
    st = steps(content, "victory2")
    frames = [(t, flatten(bg, objs)) for t, bg, objs in st]
    font = timer_font(frames)
    # B: the window without the Sa-Matra (9.5 s: a dot), the digits out
    x0, y0, x1, y1 = TIMER_BOX
    imB = dict(frames)[9500].convert("RGB")
    nb = np.asarray(imB, dtype=np.int32).copy()
    box = nb[y0:y1, x0:x1]
    m = lit(box)
    bgc = np.median(box[~m], 0)
    box[m] = bgc
    nb[y0:y1, x0:x1] = box
    B = nb

    def no_digits(im):
        n = np.asarray(im.convert("RGB"), dtype=np.int32).copy()
        n[y0:y1, x0:x1] = B[y0:y1, x0:x1]
        return n

    def img(n):
        return Image.fromarray(np.uint8(n), "RGB")
    state = None                # "B", or the time of the cells shown
    last_d = -10000
    val = col = None
    fails = 0
    for t, im in frames[:-1]:
        n = no_digits(im)
        full = t >= 13000
        if full:
            if col:
                a.timer(t, 0, 0)
                col = 0
            a.spr(t, [])
            a.pic(t, im)
            state = t
            continue
        v = max(0, 100 - t // 100)
        c = timer_colour(im)
        diff = np.abs(n - B).sum(-1) > 24
        diff[y0:y1, x0:x1] = False
        sp = None
        if diff.any():
            rgba = np.dstack([n, np.where(diff, 255, 0)])
            sp = layout(Image.fromarray(np.uint8(rgba), "RGBA"), 0, 0, 6,
                        min_scale=0.87)
        else:
            sp = []
        if sp is not None:
            if state != "B":
                a.pic(t, img(B))
                state = "B"
            a.spr(t, sp)
        elif t == 0 or t >= 12000 or t - last_d >= 300:
            a.spr(t, [])
            a.pic(t, img(n))
            state = t
            last_d = t
        else:
            fails += 1
        if (v, c) != (val, col):
            a.timer(t, v, c)
            val, col = v, c
    a.events.append([a.at(frames[-1][0]), 0, b""])
    return a, fails, font


def simulate(data, times):
    """the C64's screen (320 x 200 RGB) at the times (frames): the
    file as game/main_slides.c plays it"""
    blk_at = int.from_bytes(data[0:2], "little")
    m1, m2 = data[2], data[3]
    font_at = int.from_bytes(data[4:6], "little")
    tx = int.from_bytes(data[6:8], "little")
    ty = data[8]
    n = ms.ROWS * ms.COLS
    cells = [bytes(10)] * n
    sprites = []
    timer = (0, 0)
    shots = {}
    i = 9

    def screen():
        im = np.zeros((200, 320, 3), dtype=np.uint8)
        for c in range(n):
            cy, cx = divmod(c, ms.COLS)
            d = cells[c]
            cols = [0, d[8] >> 4, d[8] & 15, d[9] & 15]
            for y in range(8):
                b = d[y]
                for k in range(4):
                    v = b >> (6 - 2 * k) & 3
                    im[cy * 8 + y, cx * 8 + k * 2:cx * 8 + k * 2 + 2] = \
                        PAL[cols[v]]
        tv, tc = timer
        spr = list(sprites)
        if tc and font_at:
            rows = bytearray(data[font_at:font_at + 78])
            offs = data[font_at + 78:font_at + 81]
            digs = [tv // 100, tv // 10 % 10, tv % 10]
            for p, d in enumerate(digs):
                g = font_at + 81 + (p * 10 + d) * 39
                for r in range(13):
                    for b in range(3):
                        rows[r * 6 + offs[p] + b] |= data[g + r * 3 + b]
            for y in range(13):
                for x in range(48):
                    if rows[y * 6 + x // 8] >> (7 - x % 8) & 1:
                        X, Y = tx - 24 + x, ty - 50 + y
                        if 0 <= X < 320 and 0 <= Y < 172:
                            im[Y, X] = PAL[tc]
        for fl, x, y, c, bi in reversed(spr):
            x += 256 if fl & 4 else 0
            xe, ye = fl & 1, fl >> 1 & 1
            blk = data[blk_at + bi * 64:blk_at + bi * 64 + 63]
            for r in range(21):
                for px in range(12):
                    v = blk[r * 3 + px // 4] >> (6 - 2 * (px % 4)) & 3
                    if not v:
                        continue
                    rgb = PAL[[0, m1, c, m2][v]]
                    for dy in range(1 + ye):
                        Y = y - 50 + r * (1 + ye) + dy
                        for dx in range(2 * (1 + xe)):
                            X = x - 24 + px * 2 * (1 + xe) + dx
                            if 0 <= X < 320 and 0 <= Y < 172:
                                im[Y, X] = rgb
        return im
    while True:
        f = int.from_bytes(data[i:i + 2], "little")
        k = data[i + 2]
        i += 3
        for t in times:
            if t not in shots and t < f:
                shots[t] = screen()
        if k == 0:
            break
        if k == 1:
            ln = int.from_bytes(data[i:i + 2], "little")
            rn = int.from_bytes(data[i + 2:i + 4], "little")
            raw = ms.unpack(data[i + 4:i + 4 + ln], rn)
            i += 4 + ln
            q2 = raw.index(b"\0\0", 0)
            while q2 % 2:                       # (the runs' end: pairs)
                q2 = raw.index(b"\0\0", q2 + 1)
            q2 += 2
            q = c = 0
            while True:
                sk, cnt = raw[q], raw[q + 1]
                q += 2
                if sk == 0 and cnt == 0:
                    break
                c += sk
                for _ in range(cnt):
                    cells[c] = raw[q2:q2 + 10]
                    q2 += 10
                    c += 1
        elif k == 2:
            cnt = data[i]
            i += 1
            sprites = []
            for _ in range(cnt):
                fl, x, y, c = data[i:i + 4]
                bi = int.from_bytes(data[i + 4:i + 6], "little")
                sprites.append((fl, x, y, c, bi))
                i += 6
        elif k == 3:
            timer = (data[i], data[i + 1])
            i += 2
    for t in times:
        if t not in shots:
            shots[t] = screen()
    return [shots[t] for t in times]


def sheet(ims, path, cols=4):
    h = (len(ims) + cols - 1) // cols
    out = Image.new("RGB", (320 * cols, 200 * h))
    for k, a in enumerate(ims):
        out.paste(Image.fromarray(a), ((k % cols) * 320, (k // cols) * 200))
    out.save(path)


def write(content, outdir, prev=None):
    """sa1, sa2 written: their sizes, their cells' unpacked largest"""
    a1, f1 = victory1(content)
    a2, f2, font = victory2(content)
    sizes = []
    for k, (an, tm) in enumerate(((a1, None), (a2, font)), 1):
        data, mc = an.build(tm)
        with open(os.path.join(outdir, "sa%d" % k), "wb") as f:
            f.write(bytes([0, 0x60]) + data)
        nspr = sum(1 for e in an.events if e[1] == 2)
        npic = sum(1 for e in an.events if e[1] == 1)
        print("mkvictory: sa%d: %d bytes (%d pictures' cells, %d sprite "
              "steps, %d blocks; the largest cells %d bytes; shared "
              "colours %d %d)" % (k, len(data), npic, nspr, len(an.blocks),
                                  an.raw_max, mc[0], mc[1]))
        sizes.append((len(data) + 2, an.raw_max))
        if prev:
            last = max(e[0] for e in an.events)
            ts = [round(last * q / 11.0) for q in range(12)]
            sheet(simulate(data, ts), "%s%d.png" % (prev, k))
    if f1 or f2:
        print("mkvictory: steps left out: %d, %d" % (f1, f2))
    return sizes


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    write(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3
          else None)


if __name__ == "__main__":
    main()
