#!/usr/bin/env python3
"""ovalcheck.py - game/bm_c64.s's ovals against the whole midpoint walk
(make ovalcheck): bm_oval_large walks a large oval only where a point may
be on the map, jumping the walk's state between (bitmap64.c); each random
oval is drawn by it in a 6502 emulator (tools/m6502.py, from
tools/oval_host.s's binary) and by the whole walk here, over priorities
already in the cells; the bitmap, the colours and the priorities must be
the same.  Its cycles, and the whole walk's on the 6502 for some.

usage: tools/ovalcheck.py oval_host.bin [N]
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import m6502    # noqa: E402

BASE = 0x1000                           # tools/oval_host.cfg
LARGE, WHOLE = 0x1000, 0x1008           # tools/oval_host.s's calls
PRIO, FGS, PR, CX, CY, RX, FRAC = 0x200, 0x600, 0x601, 0x602, 0x604, \
    0x606, 0x608
BITMAP, SCREEN = 0xE000, 0xC000
MAP_W, MAP_H = 256, 200


def whole_walk(bm, scr, prio, cx, cy, rx, frac, fgs, pr):
    """bitmap64.c's walk (the host's bm_oval_core and bm_oval_run)"""
    def dot(x, y):
        if not (0 <= x < MAP_W and 0 <= y < MAP_H):
            return
        c = (y >> 3) * 40 + (x >> 3)
        if prio[c] > pr:
            return
        prio[c] = pr
        scr[c] = fgs | (scr[c] & 15)
        bm[(y >> 3) * 320 + (x & 0xF8) + (y & 7)] |= 0x80 >> (x & 7)
    x, y, d = 0, rx, 1 - rx
    ax, ay = 0, rx * frac
    while x <= y:
        sx, sy = ax >> 8, ay >> 8
        dot(cx + x, cy + sy)
        dot(cx - x, cy + sy)
        dot(cx + x, cy - sy)
        dot(cx - x, cy - sy)
        dot(cx + y, cy + sx)
        dot(cx - y, cy + sx)
        dot(cx + y, cy - sx)
        dot(cx - y, cy - sx)
        if d < 0:
            d += 2 * x + 3
        else:
            d += 2 * (x - y) + 5
            y -= 1
            ay -= frac
        x += 1
        ax += frac


def w16(mem, a, v):
    mem[a] = v & 0xFF
    mem[a + 1] = (v >> 8) & 0xFF


def main():
    code = open(sys.argv[1], "rb").read()
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 3000
    lbl = {}
    for line in open(os.path.splitext(sys.argv[1])[0] + ".lbl"):
        p = line.split()
        if len(p) == 3:
            lbl[p[2].lstrip(".")] = int(p[1], 16)
    osmax = lbl["_bm_osmax"]
    mem = bytearray(65536)
    mem[BASE:BASE + len(code)] = code
    cpu = m6502.CPU(mem)
    rnd = random.Random(64)
    bad = drawn = 0
    big = big_cyc = big_most = 0
    whole_cyc = whole_n = 0
    for i in range(n):
        k = rnd.randrange(4)
        rx = (rnd.randrange(200) if k == 0 else rnd.randrange(8001)
              if k == 1 else 100 + rnd.randrange(2000))
        frac = (112 if rnd.randrange(3) == 0 else 1 + rnd.randrange(255)
                if rnd.randrange(3) == 0 else 224)
        sy = (rx >> 8) * frac + ((rx & 0xFF) * frac >> 8)
        if rnd.randrange(2):
            cx = rnd.randrange(600) - 172
            cy = rnd.randrange(600) - 200
        else:
            cx = 128 + rnd.choice((1, -1)) * rnd.randrange(rx + 300)
            cy = 100 + rnd.choice((1, -1)) * rnd.randrange(sy + 300)
        cx = max(-32000, min(32000, cx))
        cy = max(-32000, min(32000, cy))
        # (bm_oval's: rx 1..8000, the oval not wholly off the map)
        if rx == 0 or cx + rx < 0 or cx - rx >= MAP_W or cy + sy < 0 \
                or cy - sy >= MAP_H:
            continue
        drawn += 1
        fgs, pr = rnd.randrange(16) << 4, rnd.randrange(4)
        prio = bytearray(rnd.randrange(4) for _ in range(1000)) \
            if i & 1 else bytearray(1000)
        bm, scr = bytearray(8000), bytearray([0x10] * 1000)
        mem[PRIO:PRIO + 1000] = prio
        mem[BITMAP:BITMAP + 8000] = bm
        mem[SCREEN:SCREEN + 1000] = scr
        mem[FGS], mem[PR], mem[FRAC] = fgs, pr, frac
        w16(mem, CX, cx)
        w16(mem, CY, cy)
        w16(mem, RX, rx)
        w16(mem, osmax, sy)
        cpu.pc, cpu.sp, cpu.cycles = LARGE, 0xFF, 0
        cpu.run(20 * 10 ** 6)
        c = cpu.cycles
        whole_walk(bm, scr, prio, cx, cy, rx, frac, fgs, pr)
        if (mem[BITMAP:BITMAP + 8000] != bm or mem[SCREEN:SCREEN + 1000]
                != scr or mem[PRIO:PRIO + 1000] != prio):
            bad += 1
            if bad <= 10:
                print("ovalcheck: cx %d cy %d rx %d frac %d: different"
                      % (cx, cy, rx, frac))
        if rx >= 128:
            big += 1
            big_cyc += c
            big_most = max(big_most, c)
            if whole_n < 20:            # (the whole walk: slow here)
                mem[PRIO:PRIO + 1000] = bytearray(1000)
                cpu.pc, cpu.sp, cpu.cycles = WHOLE, 0xFF, 0
                cpu.run(50 * 10 ** 6)
                whole_cyc += cpu.cycles
                whole_n += 1
    print("ovalcheck: %d ovals, %d different; radius 128 on: %d, %.0f cycles"
          " on average, %d at most (the whole walk: %.0f, %d of them)"
          % (drawn, bad, big, big_cyc / max(big, 1), big_most,
             whole_cyc / max(whole_n, 1), whole_n))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
