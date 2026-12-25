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
  lnd_at: &lnd_obj_pool[i] after lnd_at_init.

usage: tools/lndcheck.py lnd_host.bin lnd_host.lbl
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import m6502    # noqa: E402

BASE = 0x1000                           # tools/lnd_host.cfg's
(LD_COPY, REL_X, BM_SET, BM_MEETS, RAND_MOD, AT, AT_INIT, BM_NEAR,
 NODE_SCAN, OBJ_STEP) = (BASE + 8 * i for i in range(10))  # lnd_host.s's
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


def main():
    h = Host(open(sys.argv[1], "rb").read())
    lab = labels(sys.argv[2])
    bad = (ld_copy(h, lab) + rel_x(h) + boxes(h, lab) + near(h, lab)
           + node_scan(h, lab) + obj_step(h) + rand_mod(h) + at(h))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
