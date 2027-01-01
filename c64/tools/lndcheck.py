#!/usr/bin/env python3
"""lndcheck.py - game/lnd_c64.s's routines against what they are to do
(make lndcheck), run in a 6502 emulator (tools/m6502.py) from
tools/lnd_host.s's binary:

  ld_copy: the playfield's VIEW_ROWS rows of 40 characters of buffer b
    ($C000, $C400) are the map's (LD_ROWS rows of LD_COLS) from column
    ld_cc (wrapping), row ld_cr + r, or 0 off the map's rows; the
    screen's other rows untouched (every ld_cc, rows around the edges);
  lnd_rel_x: game/lander64.c's (x - lnd.x wrapped into -LND_W/2 ..
    LND_W/2 - 1) for every x with lnd.x every 7th;
  bm_set, bm_meets: lander64.c's box test (boxes_meet) on random boxes
    with values in -64..63, places within 127;
  bm_near: bm_dx, bm_dy in -128..127 (then bm_x, bm_y + 128), for
    every pair in -300..300 every 3rd, and the edges;
  node_scan: lander64.c's (the first node from k on not gone, its cell
    in the window, not biological) on random worlds;
  obj_step: lander64.c's (ph_velocity_get_next's step added to x, y;
    1 if it moved) on random elements;
  rand_mod: TFB_Random () % d (d 1..128) on random numbers and edges;
  lnd_at: &lnd_obj_pool[i] after lnd_at_init;
  sprites: main_lander.c's C (sprites, obj_sprite, sprite; model
    below) on random landers, element lists and sprite tables: the
    sprites' registers, the pointers at $C3F8 / $C7F8, the turn;
  lc_scan: lander64.c's (the first element from i on, not a shot, an
    explosion or gone, whose box meets the lander's) on random element
    lists and boxes (values in -64..63), with bm_dx, bm_dy;
  mm_rows: lander64.c masks_meet's loop (a pixel in both masks, b's
    shifted by dx, dy) on random masks, every dx -23..23, dy -20..20;
  ld_ring: lnddraw64.c's (a node's character: a box of ld_rpat's
    pixels, ld_rdot's dot in its middle) on random characters, every
    size, the boxes of each level with "11" dots and the "11" boxes
    with each level's dots;
  ld_fput: lnddraw64.c's (a find's symbol into its four characters: its
    box of ld_rpat's pixels, its pixels "11") on random characters and
    symbols, each level's box.

usage: tools/lndcheck.py lnd_host.bin lnd_host.lbl
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import m6502    # noqa: E402

BASE = 0x1000                           # tools/lnd_host.cfg's
(LD_COPY, REL_X, BM_SET, BM_MEETS, RAND_MOD, AT, AT_INIT, BM_NEAR,
 NODE_SCAN, OBJ_STEP, SPRITES, LC_SCAN, MM_ROWS, LD_RING, LD_FPUT) = (
    BASE + 8 * i for i in range(15))   # lnd_host.s's
MAP, LND, LND_WORLD, POOL = 0x4000, 0x5800, 0x5A00, 0x6000  # its places
LND_X = 2                               # offsetof (lnd_state, x)
L_GONE = 75                             # offsetof (lnd_state, node_gone)
W_N_NODES, W_NODE = 20, 21              # offsetof (lnd_world, ...)
N_SIZE, MAX_NODES, MAP_WIDTH = 6, 96, 242
BOX_A, BOX_B = 0x7000, 0x7004
COLS, ROWS, VIEW = 121, 38, 21          # LD_COLS, LD_ROWS, LD_VIEW_ROWS
LND_W, OBJ_SIZE, MAX_OBJ = 968, 34, 96
CRS = (-30, -21, -20, -19, -1, 0, 1, 9, 16, 17, 18, 36, 37, 38, 50)


def labels(path):
    out = {}
    for line in open(path):
        p = line.split()
        if len(p) == 3:
            out[p[2].lstrip(".")] = int(p[1], 16)
    return out


class Host:
    def __init__(self, code):
        self.mem = bytearray(65536)
        self.mem[BASE:BASE + len(code)] = code
        self.cpu = m6502.CPU(self.mem)

    def call(self, at, a=0, x=0):
        """the call at at with A, X; A, X after it, its cycles"""
        self.mem[8], self.mem[9] = a & 0xFF, x & 0xFF
        cpu = self.cpu
        cpu.pc = at
        cpu.sp = 0xFF
        cpu.cycles = 0
        cpu.run(100000)
        return cpu.a, cpu.x, cpu.cycles - 3 - 3 - 6 - 7


def ld_copy(h, lab):
    mem = h.mem
    rnd = random.Random(64)
    m = [rnd.randrange(1, 256) for _ in range(ROWS * COLS)]
    mem[MAP:MAP + len(m)] = bytes(m)
    bad, total, most, n = 0, 0, 0, 0
    for cr in CRS:
        for cc in range(COLS):
            b = (cc + cr) & 1
            scr = 0xC400 if b else 0xC000
            mem[scr:scr + 1024] = b"\xee" * 1024
            mem[lab["_ld_cc"]] = cc
            mem[lab["_ld_cr"]] = cr & 0xFF
            c = h.call(LD_COPY, b)[2]
            want = bytearray(b"\xee" * 1024)
            for r in range(VIEW):
                row = cr + r
                for col in range(40):
                    want[r * 40 + col] = (m[row * COLS + (cc + col) % COLS]
                                          if 0 <= row < ROWS else 0)
            got = mem[scr:scr + 1024]
            if got != want:
                bad += 1
                if bad <= 5:
                    i = next(i for i in range(1024) if got[i] != want[i])
                    print("lndcheck: ld_copy cc %d cr %d buffer %d: at %d "
                          "(row %d column %d) %02x, not %02x"
                          % (cc, cr, b, i, i // 40, i % 40, got[i], want[i]))
            total += c
            most = max(most, c)
            n += 1
    print("lndcheck: ld_copy: %d views, %d different; %.0f cycles on "
          "average, %d at most" % (n, bad, total / n, most))
    return bad


def rel_x(h):
    bad, n = 0, 0
    for lx in range(0, LND_W, 7):
        h.mem[LND + LND_X] = lx & 0xFF
        h.mem[LND + LND_X + 1] = lx >> 8
        for x in range(LND_W):
            a, xr, _ = h.call(REL_X, x, x >> 8)
            d = x - lx
            if d < -(LND_W >> 1):
                d += LND_W
            elif d >= LND_W >> 1:
                d -= LND_W
            if a | xr << 8 != d & 0xFFFF:
                bad += 1
                if bad <= 5:
                    print("lndcheck: lnd_rel_x x %d lnd.x %d: %d, not %d"
                          % (x, lx, a | xr << 8, d))
            n += 1
    print("lndcheck: lnd_rel_x: %d values, %d different" % (n, bad))
    return bad


def boxes(h, lab):
    rnd = random.Random(65)
    bad, n = 0, 0
    for k in range(40000):
        a = [rnd.randrange(-64, 64) for _ in range(4)]
        b = [rnd.randrange(-64, 64) for _ in range(4)]
        if k & 1:                       # (spans not empty, mostly)
            a[0], a[2] = min(a[0], a[2]), max(a[0], a[2])
            b[0], b[2] = min(b[0], b[2]), max(b[0], b[2])
            a[1], a[3] = min(a[1], a[3]), max(a[1], a[3])
            b[1], b[3] = min(b[1], b[3]), max(b[1], b[3])
        if a[2] < a[0]:                 # (bm_set's callers' test)
            continue
        x, y = rnd.randrange(-127, 128), rnd.randrange(-127, 128)
        if k % 7 == 0:                  # (near: meeting, mostly)
            x, y = rnd.randrange(-12, 13), rnd.randrange(-12, 13)
        h.mem[BOX_A:BOX_A + 4] = bytes(v & 0xFF for v in a)
        h.mem[BOX_B:BOX_B + 4] = bytes(v & 0xFF for v in b)
        h.call(BM_SET, BOX_A, BOX_A >> 8)
        h.mem[lab["_bm_x"]] = x + 128
        h.mem[lab["_bm_y"]] = y + 128
        got = h.call(BM_MEETS, BOX_B, BOX_B >> 8)[0]
        want = int(b[2] >= b[0] and a[0] <= x + b[2] and x + b[0] <= a[2]
                   and a[1] <= y + b[3] and y + b[1] <= a[3])
        if got != want:
            bad += 1
            if bad <= 5:
                print("lndcheck: bm_meets a %s b %s at %d, %d: %d, not %d"
                      % (a, b, x, y, got, want))
        n += 1
    print("lndcheck: bm_meets: %d boxes, %d different" % (n, bad))
    return bad


def near(h, lab):
    vals = sorted(set(list(range(-300, 301, 3)) + [-32768, -257, -256,
                  -129, -128, -127, -1, 0, 1, 127, 128, 255, 256, 32767]))
    bad, n = 0, 0
    for dx in vals:
        for dy in vals:
            for nm, v in (("_bm_dx", dx), ("_bm_dy", dy)):
                h.mem[lab[nm]] = v & 0xFF
                h.mem[lab[nm] + 1] = (v >> 8) & 0xFF
            h.mem[lab["_bm_x"]] = h.mem[lab["_bm_y"]] = 0x55
            a = h.call(BM_NEAR)[0]
            ok = -128 <= dx <= 127 and -128 <= dy <= 127
            if a != int(ok) or (ok and (h.mem[lab["_bm_x"]] != dx + 128
                                        or h.mem[lab["_bm_y"]] != dy + 128)):
                bad += 1
                if bad <= 5:
                    print("lndcheck: bm_near %d, %d: %d" % (dx, dy, a))
            n += 1
    print("lndcheck: bm_near: %d places, %d different" % (n, bad))
    return bad


def node_scan(h, lab):
    rnd = random.Random(67)
    mem = h.mem
    bad, n = 0, 0
    for w in range(300):
        nn = rnd.randrange(0, MAX_NODES + 1)
        gone = [rnd.random() < 0.4 for _ in range(MAX_NODES)]
        nodes = [(rnd.randrange(256) & 0xE0 | rnd.randrange(32) if w & 1
                  else rnd.randrange(3) << 5, rnd.randrange(MAP_WIDTH))
                 for _ in range(MAX_NODES)]
        mem[LND_WORLD + W_N_NODES] = nn
        for k in range(MAX_NODES):
            mem[LND + L_GONE + k] = int(gone[k])
            at = LND_WORLD + W_NODE + N_SIZE * k
            mem[at], mem[at + 1] = nodes[k]
        lo = rnd.randrange(MAP_WIDTH)
        cnt = rnd.choice((12, 13, rnd.randrange(1, 60)))
        mem[lab["_ns_lo"]], mem[lab["_ns_cnt"]] = lo, cnt
        for k in list(range(0, nn + 1, 1 + (w % 5))):
            want = k
            while want < nn:
                x = nodes[want][1]
                d = (x - lo + (MAP_WIDTH if x < lo else 0)) & 0xFF
                if (not gone[want] and d < cnt
                        and nodes[want][0] >> 5 != 2):
                    break
                want += 1
            got = h.call(NODE_SCAN, k)[0]
            at = mem[lab["_ns_node"]] | mem[lab["_ns_node"] + 1] << 8
            if got != want or (want < nn and
                               at != LND_WORLD + W_NODE + N_SIZE * want):
                bad += 1
                if bad <= 5:
                    print("lndcheck: node_scan world %d from %d: %d, not %d"
                          % (w, k, got, want))
            n += 1
    print("lndcheck: node_scan: %d scans, %d different" % (n, bad))
    return bad


def obj_step(h):
    """game/lander64.c's obj_step: physics64.c's ph_velocity_get_next
    (each part: e = error + fract, a byte; d = vector, + incr's low byte
    (signed) and e - 32 if e >= 32; error = e) added to x, y"""
    rnd = random.Random(68)
    mem = h.mem
    o = POOL + 5
    bad, total, n = 0, 0, 0
    for k in range(20000):
        b = bytearray(rnd.getrandbits(8) for _ in range(OBJ_SIZE))
        if k & 1:                       # (the game's: fract, error < 32)
            for f in (12, 14, 16, 18):  # (O_VEL 7 + 5, 7, 9, 11)
                b[f] &= 31
        mem[o:o + OBJ_SIZE] = b
        want = bytearray(b)
        moved = 0
        for c in (0, 2):
            v = 7 + c                   # (O_VEL, the h part 2 on)
            e = (b[v + 9] + b[v + 5]) & 0xFF
            d = b[v + 1] | b[v + 2] << 8
            if e >= 32:
                s = b[v + 13]
                d += s - 256 if s & 0x80 else s
                e -= 32
            d &= 0xFFFF
            want[v + 9], want[v + 10] = e, 0
            p = 3 + c                   # (O_X, O_Y)
            q = (b[p] | b[p + 1] << 8) + d
            want[p], want[p + 1] = q & 0xFF, (q >> 8) & 0xFF
            moved |= d
        a, x, c = h.call(OBJ_STEP, o, o >> 8)
        if mem[o:o + OBJ_SIZE] != want or a != int(moved != 0) or x:
            bad += 1
            if bad <= 5:
                print("lndcheck: obj_step %s: %s %d, not %s %d"
                      % (bytes(b).hex(), bytes(mem[o:o + OBJ_SIZE]).hex(),
                         a, bytes(want).hex(), moved != 0))
        total += c
        n += 1
    print("lndcheck: obj_step: %d elements, %d different; %.0f cycles on "
          "average" % (n, bad, total / n))
    return bad


def rand_mod(h):
    rnd = random.Random(66)
    vals = [0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 0xFFFF, 0x10000]
    vals += [rnd.getrandbits(32) for _ in range(800)]
    bad, total, most, n = 0, 0, 0, 0
    for v in vals:
        h.mem[0x10:0x14] = v.to_bytes(4, "little")
        for d in range(1, 129):
            a, x, c = h.call(RAND_MOD, d)
            if a != v % d or x:
                bad += 1
                if bad <= 5:
                    print("lndcheck: rand_mod %08x %% %d: %d, not %d"
                          % (v, d, a, v % d))
            total += c
            most = max(most, c)
            n += 1
    print("lndcheck: rand_mod: %d remainders, %d different; %.0f cycles on "
          "average, %d at most (with TFB_Random's)" % (n, bad, total / n,
                                                       most))
    return bad


def at(h):
    h.call(AT_INIT)
    bad = 0
    for i in range(MAX_OBJ):
        a, x, _ = h.call(AT, i)
        if a | x << 8 != POOL + OBJ_SIZE * i:
            bad += 1
    print("lndcheck: lnd_at: %d elements, %d different" % (MAX_OBJ, bad))
    return bad


# --- sprites: main_lander.c's C before game/lnd_c64.s took it ----------

HEAD, SPR_COL, LIFE_COL, LIFE_X2, LIFE_ANCHOR = (0x7100, 0x7200, 0x7300,
                                                0x7320, 0x7340)
L_Y, L_OFFSET, L_FACING, L_CREW, L_SHIELD, L_DAMAGE = 4, 6, 8, 26, 27, 28
O_KIND, O_FLAGS, O_NEXT, O_X, O_Y = 0, 1, 2, 3, 5
O_HP, O_FACING, O_FRAME, O_FLASH, O_TYPE = 27, 29, 30, 31, 33
REGS = ("_ld_sx", 8), ("_ld_sy", 8), ("_ld_sc", 8), ("_ld_sxh", 1), \
    ("_ld_sen", 1), ("_ld_sxx", 1), ("_ld_syx", 1)


def s8(v):
    return v - 256 if v & 0x80 else v


def w16(m, a):
    v = m[a] | m[a + 1] << 8
    return v - 0x10000 if v & 0x8000 else v


def sprites_model(m, back, rot, lab):
    """(the registers by REGS' names, the 8 pointers, rot) after the C"""
    r = {k: list(m[lab[k]:lab[k] + n]) for k, n in REGS}
    scr = 0xC7F8 if back else 0xC3F8
    ptr = list(m[scr:scr + 8])
    for k in ("_ld_sxh", "_ld_sen", "_ld_sxx", "_ld_syx"):
        r[k][0] = 0

    def sprite(s, g, x, y, col, big):
        bit = 1 << s
        x = (x + 24) & 0xFFFF
        r["_ld_sx"][s] = x & 0xFF
        if x & 0x100:
            r["_ld_sxh"][0] |= bit
        r["_ld_sy"][s] = y & 0xFF
        r["_ld_sc"][s] = col
        r["_ld_sen"][0] |= bit
        if big:
            r["_ld_sxx"][0] |= bit
            r["_ld_syx"][0] |= bit
        ptr[s] = (64 + g) & 0xFF

    lx, ly = w16(m, LND + LND_X), w16(m, LND + L_Y)

    def rel(x):
        d = x - lx
        if d < -(LND_W >> 1):
            d += LND_W
        elif d >= LND_W >> 1:
            d -= LND_W
        return d

    def obj_sprite(s, o):
        kind, big = m[o + O_KIND], 0
        fr = m[o + O_FRAME]
        if kind == 1:
            t = m[o + O_TYPE]
            if m[o + O_HP]:
                g = (79 + (t << 2) + (fr & 3)) & 0xFF
                col = m[LIFE_COL + t]
                big = m[LIFE_X2 + t]
                ax = s8(m[LIFE_ANCHOR + 2 * t])
                ay = s8(m[LIFE_ANCHOR + 2 * t + 1])
                if m[o + O_FLASH] & 1:
                    col = 1
            else:
                g = 75 + (fr & 3)
                col, ax, ay = m[SPR_COL + g], 11, 10
        elif kind == 2:
            g = (16 + m[o + O_FACING]) & 0xFF
            col, ax, ay = m[SPR_COL + g], 11, 10
        elif kind == 3:
            g = (42 + fr) & 0xFF
            col, ax, ay = m[SPR_COL + g], 11, 10
        elif kind == 5:
            g = (65 + fr) & 0xFF
            col, ax, ay, big = m[SPR_COL + g], -3, 23, 1
        elif kind == 6:
            g = (32 + fr - 46) & 0xFF
            col, ax, ay = m[SPR_COL + g], 10, 7
        else:
            return 0
        if big:
            ax, ay = s8((ax << 1) & 0xFF), s8((ay << 1) & 0xFF)
        x = rel(w16(m, o + O_X)) + 160 - ax
        y = w16(m, o + O_Y) - ly + 135 - ay
        if x <= -48 or x >= 344 or y <= 55 - 42 or y >= 215:
            return 0
        sprite(s, g, x, y, col, big)
        return 1

    if m[LND + L_CREW]:
        g = m[LND + L_FACING] & 0xFF
        col = ((7 if m[LND + L_SHIELD] else 2) if m[LND + L_DAMAGE] & 1
               else m[SPR_COL + g])
        sprite(0, g, 160 - 11, 135 + w16(m, LND + L_OFFSET) - 10, col, 0)
    els = []
    i = m[HEAD]
    while i != 0xFF:
        els.append(POOL + OBJ_SIZE * i)
        i = m[POOL + OBJ_SIZE * i + O_NEXT]
    n = sum(1 for o in els if m[o + O_KIND] != 4 and not m[o + O_FLAGS] & 2)
    skip = 0
    if n > 7:
        skip, rot = rot % n, (rot + 1) & 0xFF
    s = 1
    for o in els:
        if s >= 8:
            break
        if m[o + O_KIND] == 4 or m[o + O_FLAGS] & 2:
            continue
        if skip:
            skip -= 1
            continue
        s += obj_sprite(s, o)
    return r, ptr, rot


def sprites(h, lab):
    m = h.mem
    rnd = random.Random(66)
    h.call(AT_INIT)
    bad, total, most, n = 0, 0, 0, 0
    for k in range(6000):
        for a in range(256):
            m[SPR_COL + a] = rnd.randrange(16)
        for t in range(26):
            m[LIFE_COL + t] = rnd.randrange(16)
            m[LIFE_X2 + t] = rnd.choice((0, 0, 1, 2))
            m[LIFE_ANCHOR + 2 * t] = rnd.randrange(-64, 64) & 0xFF
            m[LIFE_ANCHOR + 2 * t + 1] = rnd.randrange(-64, 64) & 0xFF
        lx, ly = rnd.randrange(LND_W), rnd.randrange(300)
        for a, v in ((LND_X, lx), (L_Y, ly),
                     (L_OFFSET, rnd.choice((0, 0, rnd.randrange(-300, 300))))):
            m[LND + a], m[LND + a + 1] = v & 0xFF, (v >> 8) & 0xFF
        m[LND + L_CREW] = rnd.choice((0, 1, 9))
        m[LND + L_FACING] = rnd.randrange(16)
        m[LND + L_SHIELD] = rnd.choice((0, 1))
        m[LND + L_DAMAGE] = rnd.randrange(4)
        idx = rnd.sample(range(MAX_OBJ), rnd.choice((0, 3, 7, 8, 12, 20)))
        m[HEAD] = idx[0] if idx else 0xFF
        for j, i in enumerate(idx):
            o = POOL + OBJ_SIZE * i
            for b in range(OBJ_SIZE):
                m[o + b] = rnd.randrange(256)
            m[o + O_KIND] = rnd.choice((0, 1, 1, 2, 3, 4, 5, 6, 7))
            m[o + O_FLAGS] = rnd.choice((0, 1, 2, 3, 4))
            m[o + O_NEXT] = idx[j + 1] if j + 1 < len(idx) else 0xFF
            m[o + O_HP] = rnd.choice((0, 3))
            m[o + O_TYPE] = rnd.randrange(26)
            x = (lx + rnd.randrange(-250, 250)) % LND_W
            y = min(299, max(0, ly + rnd.randrange(-120, 120)))
            m[o + O_X], m[o + O_X + 1] = x & 0xFF, x >> 8
            m[o + O_Y], m[o + O_Y + 1] = y & 0xFF, y >> 8
        for name, cnt in REGS:
            for b in range(cnt):
                m[lab[name] + b] = rnd.randrange(256)
        for b in range(8):
            m[0xC3F8 + b] = rnd.randrange(256)
            m[0xC7F8 + b] = rnd.randrange(256)
        back = k & 1
        m[lab["_ld_rot"]] = rnd.randrange(256)
        want = sprites_model(m, back, m[lab["_ld_rot"]], lab)
        c = h.call(SPRITES, back)[2]
        scr = 0xC7F8 if back else 0xC3F8
        got = ({k2: list(m[lab[k2]:lab[k2] + c2]) for k2, c2 in REGS},
               list(m[scr:scr + 8]), m[lab["_ld_rot"]])
        if got != want:
            bad += 1
            if bad <= 5:
                print("lndcheck: sprites case %d: %s, not %s"
                      % (k, got, want))
        total += c
        most = max(most, c)
        n += 1
    print("lndcheck: sprites: %d cases, %d different; %.0f cycles on "
          "average, %d at most" % (n, bad, total / n, most))
    return bad


SPR_BOX, LIFE_BOX, LAVA_BOX = 0x7400, 0x7800, 0x7900


def lc_scan(h, lab):
    m = h.mem
    rnd = random.Random(68)
    h.call(AT_INIT)
    for a in range(SPR_BOX, 0x7D00):
        m[a] = rnd.randrange(-64, 64) & 0xFF
    bad, total, most, n = 0, 0, 0, 0
    for k in range(4000):
        a = sorted(rnd.randrange(-64, 64) for _ in range(2))
        b = sorted(rnd.randrange(-64, 64) for _ in range(2))
        box = [a[0], b[0], a[1], b[1]]
        m[BOX_A:BOX_A + 4] = bytes(v & 0xFF for v in box)
        h.call(BM_SET, BOX_A, BOX_A >> 8)
        lx, ly = rnd.randrange(LND_W), rnd.randrange(300)
        for at, v in ((LND_X, lx), (L_Y, ly)):
            m[LND + at], m[LND + at + 1] = v & 0xFF, v >> 8
        idx = rnd.sample(range(MAX_OBJ), rnd.choice((0, 1, 4, 10, 20)))
        for j, i in enumerate(idx):
            o = POOL + OBJ_SIZE * i
            for c in range(OBJ_SIZE):
                m[o + c] = rnd.randrange(256)
            m[o + O_KIND] = rnd.choice((0, 1, 1, 2, 3, 4, 5, 6, 7))
            m[o + O_FLAGS] = rnd.choice((0, 1, 2, 3))
            m[o + O_NEXT] = idx[j + 1] if j + 1 < len(idx) else 0xFF
            m[o + O_HP] = rnd.choice((0, 3))
            m[o + O_TYPE] = rnd.randrange(26)
            m[o + O_FRAME] = rnd.choice((rnd.randrange(24), rnd.randrange(256)))
            x = (lx + rnd.choice((rnd.randrange(-40, 40),
                                  rnd.randrange(-400, 400)))) % LND_W
            y = ly + rnd.choice((rnd.randrange(-40, 40),
                                 rnd.randrange(-200, 200)))
            m[o + O_X], m[o + O_X + 1] = x & 0xFF, x >> 8
            m[o + O_Y], m[o + O_Y + 1] = y & 0xFF, (y >> 8) & 0xFF
        start = rnd.choice(idx) if idx and k & 1 else (idx[0] if idx
                                                        else 0xFF)
        # the model: lander64.c's lc_scan, obj_box, bm_near, bm_meets
        want, wdx, wdy = 0xFF, 0, 0
        i = start
        while i != 0xFF:
            o = POOL + OBJ_SIZE * i
            kind, fr = m[o + O_KIND], m[o + O_FRAME]
            if kind in (2, 6) or m[o + O_FLAGS] & 2:
                i = m[o + O_NEXT]
                continue
            d = w16(m, o + O_X) - lx
            if d < -(LND_W >> 1):
                d += LND_W
            elif d >= LND_W >> 1:
                d -= LND_W
            dy = w16(m, o + O_Y) - ly
            if -128 <= d <= 127 and -128 <= dy <= 127:
                if kind == 1:
                    at = (LIFE_BOX + 4 * m[o + O_TYPE] if m[o + O_HP]
                          else SPR_BOX + 4 * (75 + (fr & 3)))
                elif kind == 3:
                    at = SPR_BOX + 4 * (42 + fr)
                elif kind == 4:
                    at = LAVA_BOX + 4 * fr
                else:
                    at = SPR_BOX + 4 * (65 + fr)
                q = [s8(m[at + c]) for c in range(4)]
                if (q[2] >= q[0] and box[0] <= d + q[2] and d + q[0] <= box[2]
                        and box[1] <= dy + q[3] and dy + q[1] <= box[3]):
                    want, wdx, wdy = i, d, dy
                    break
            i = m[o + O_NEXT]
        r, _, c = h.call(LC_SCAN, start)
        got = (r, w16(m, lab["_bm_dx"]), w16(m, lab["_bm_dy"]))
        if r != want or (want != 0xFF and got != (want, wdx, wdy)):
            bad += 1
            if bad <= 5:
                print("lndcheck: lc_scan case %d: %s, not %s"
                      % (k, got, (want, wdx, wdy)))
        total += c
        most = max(most, c)
        n += 1
    print("lndcheck: lc_scan: %d lists, %d different; %.0f cycles on "
          "average, %d at most" % (n, bad, total / n, most))
    return bad


MASK_A, MASK_B = 0x7D00, 0x7D40


def mm_rows(h, lab):
    m = h.mem
    rnd = random.Random(69)
    bad, total, most, n = 0, 0, 0, 0
    for k in range(24):
        dens = (0.02, 0.1, 0.4)[k % 3]
        for at in (MASK_A, MASK_B):
            for b in range(63):
                v = 0
                for bit in range(8):
                    v = v << 1 | (rnd.random() < dens)
                m[at + b] = v
        ra = [m[MASK_A + 3 * y] << 16 | m[MASK_A + 3 * y + 1] << 8
              | m[MASK_A + 3 * y + 2] for y in range(21)]
        rb = [m[MASK_B + 3 * y] << 16 | m[MASK_B + 3 * y + 1] << 8
              | m[MASK_B + 3 * y + 2] for y in range(21)]
        for dx in range(-23, 24):
            for dy in range(-20, 21):
                want = 0
                for y in range(max(dy, 0), 21 + dy if dy < 0 else 21):
                    r = rb[y - dy]
                    r = r >> dx if dx >= 0 else (r << -dx) & 0xFFFFFFFF
                    if r & ra[y]:
                        want = 1
                        break
                m[lab["_mm_dx"]], m[lab["_mm_dy"]] = dx & 0xFF, dy & 0xFF
                a, x, c = h.call(MM_ROWS)
                if a != want or x:
                    bad += 1
                    if bad <= 5:
                        print("lndcheck: mm_rows dx %d dy %d: %d, not %d"
                              % (dx, dy, a, want))
                total += c
                most = max(most, c)
                n += 1
    print("lndcheck: mm_rows: %d places, %d different; %.0f cycles on "
          "average, %d at most" % (n, bad, total / n, most))
    return bad


RING_AT = 0x7F00


def ring_model(ch, size, pat, dot):
    """lnddraw64.c ld_ring's (the host's C)"""
    p = bytearray(ch)
    b = 0xFF if size else 0xFC
    y0, y1 = (1 if size else 2), (6 if size == 2 else 5)
    for y in range(y0, y1 + 1):
        p[y] = (p[y] & ~b & 0xFF) | (pat & b)
    b = 0x3C if size else 0x30
    for y in range(y0 + 1, y1):
        p[y] = (p[y] & ~b & 0xFF) | (dot & b)
    return bytes(p)


def ld_ring(h, lab):
    rnd = random.Random(88)
    bad = n = 0
    for size in range(3):
        for pat, dot in ((0x00, 0xFF), (0x55, 0xFF), (0xAA, 0xFF),
                         (0xFF, 0x00), (0xFF, 0x55), (0xFF, 0xAA)):
            for _ in range(50):
                ch = bytes(rnd.getrandbits(8) for _ in range(8))
                h.mem[RING_AT - 1] = h.mem[RING_AT + 8] = 0xA5
                h.mem[RING_AT:RING_AT + 8] = ch
                h.mem[lab["_ld_rsz"]] = size
                h.mem[lab["_ld_rpat"]] = pat
                h.mem[lab["_ld_rdot"]] = dot
                h.call(LD_RING, RING_AT & 0xFF, RING_AT >> 8)
                n += 1
                if (bytes(h.mem[RING_AT:RING_AT + 8])
                        != ring_model(ch, size, pat, dot)
                        or h.mem[RING_AT - 1] != 0xA5
                        or h.mem[RING_AT + 8] != 0xA5):
                    bad += 1
    print("lndcheck: ld_ring: %d characters, %d different" % (n, bad))
    return bad


FPUT_AT = 0x7E00


def fput_model(p, fs, pat):
    """lnddraw64.c ld_fput's (the host's C)"""
    return bytes((p[i] & ~fs[i + 32] & 0xFF) | (pat & fs[i + 32]) | fs[i]
                 for i in range(32))


def ld_fput(h, lab):
    rnd = random.Random(89)
    bad = n = 0
    for pat in (0x00, 0x55, 0xAA):
        for _ in range(100):
            p = bytes(rnd.getrandbits(8) for _ in range(32))
            fs = bytes(rnd.getrandbits(8) for _ in range(64))
            h.mem[FPUT_AT - 1] = h.mem[FPUT_AT + 32] = 0xA5
            h.mem[FPUT_AT:FPUT_AT + 32] = p
            h.mem[lab["_ld_fs"]:lab["_ld_fs"] + 64] = fs
            h.mem[lab["_ld_rpat"]] = pat
            h.call(LD_FPUT, FPUT_AT & 0xFF, FPUT_AT >> 8)
            n += 1
            if (bytes(h.mem[FPUT_AT:FPUT_AT + 32]) != fput_model(p, fs, pat)
                    or h.mem[FPUT_AT - 1] != 0xA5
                    or h.mem[FPUT_AT + 32] != 0xA5):
                bad += 1
    print("lndcheck: ld_fput: %d symbols, %d different" % (n, bad))
    return bad


def main():
    h = Host(open(sys.argv[1], "rb").read())
    lab = labels(sys.argv[2])
    bad = (ld_copy(h, lab) + rel_x(h) + boxes(h, lab) + near(h, lab)
           + node_scan(h, lab) + obj_step(h) + rand_mod(h) + at(h)
           + sprites(h, lab) + lc_scan(h, lab) + mm_rows(h, lab)
           + ld_ring(h, lab) + ld_fput(h, lab))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
