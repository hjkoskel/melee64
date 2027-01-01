#!/usr/bin/env python3
"""pncheck.py - SOLARSYS's flight panel picture (game/sspanel_c64.s, the
file spnl) on the C64 against this model of it (make vice-panel): the
trip's disk run to SOLARSYS's first ip_date (the picture drawn; the date
again after the next), the game state and the bitmap read, then
another day set and the date's row read; the model draws the picture
from data/panel64.inc and the state as pn_draw does, and every byte of
its cells (32..39, rows PN_CY..24) and their colours must match, but
the gauges' numbers' cells (ipdraw64.c's font: only some pixels there).
The landers' row above the picture too (sis.c DrawLanders), their
count set to PN_LANDERS (default 10, the most) as the file is run.
PN_SHOT=file.png: a screenshot at the end.

usage: pncheck.py D81 LABELS  (SOLARSYS's: ip_date)
"""
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc                # noqa: E402

PN_CY, CX0, PN_DATE = 9, 32, 22
RES_GAME = 0xB6E0
UG = dict(zip(("drive", "jet", "module", "nesc", "escrace", "day", "landers"),
              vc.offsets(["uqm_game.drive_slots", "uqm_game.jet_slots",
                          "uqm_game.module_slots", "uqm_game.n_escorts",
                          "uqm_game.escort_race", "uqm_game.day_index",
                          "uqm_game.landers"])))
ESC_ROW = [2, 3, 1, 4, 0, 5]


def inc(path):
    """the .inc's constants and its labels' bytes"""
    const, data, cur = {}, {}, None
    for line in open(path):
        line = line.split(";")[0].strip()
        m = re.match(r"(\w+)\s*=\s*(\d+)$", line)
        if m:
            const[m.group(1)] = int(m.group(2))
            continue
        m = re.match(r"(\w+):$", line)
        if m:
            cur = m.group(1)
            data[cur] = []
            continue
        m = re.match(r"\.(byte|lobytes|hibytes)\s+(.*)", line)
        if m and cur:
            if m.group(1) == "byte":
                data[cur] += [int(v) for v in m.group(2).split(",")]
            else:
                data[cur] += [("lo" if m.group(1) == "lobytes" else "hi",
                               v.strip()) for v in m.group(2).split(",")]
    return const, data


def model(c, d, g):
    W, R = c["PN_W"], c["PN_ROWS"]
    rows = 25 - PN_CY
    bm = [[0] * (W * 8) for _ in range(rows * 8)]
    col = [[0] * W for _ in range(rows)]
    for cy in range(R):
        for cx in range(W):
            k = d["pn_map"][cy * W + cx]
            for y in range(8):
                bm[cy * 8 + y][cx * 8:cx * 8 + 8] = [
                    d["pn_cell"][k * 8 + y] >> (7 - b) & 1 for b in range(8)]
            col[cy][cx] = d["pn_ccol"][k]
    for cy in range(R, rows):
        col[cy] = [0x1B] * W

    def or16(x, y, h, l):
        v = h << 8 | l
        for b in range(16):
            if v >> (15 - b) & 1 and x + b < W * 8:
                bm[y][x + b] = 1

    def piece(k, i):
        p = d["pn_piece"][k * 8:k * 8 + 8]
        for r in range(3):
            or16(p[0], p[1] - 3 * i + r, p[2 + 2 * r], p[3 + 2 * r])

    for i in range(11):
        if g["drive"][i] == 1:
            piece(0, i)
            piece(1, i)
    for i in range(8):
        if g["jet"][i] == 2:
            piece(2, i)
            piece(3, i)
    for i in range(16):
        if g["module"][i] < 20:
            piece(g["module"][i] + 1, i)
    for i in range(min(g["nesc"], 12)):
        k = g["escrace"][i] & 0x1F
        if k >= c["PN_NRACES"]:
            continue
        ic = d["pn_icon%d" % k]
        x = 48 if i & 1 else 0
        cy = ESC_ROW[i >> 1] * 2
        for r in (cy, cy + 1):
            for y in range(8):
                bm[r * 8 + y][x:x + 16] = [0] * 16
            col[r][x >> 3] = col[r][(x >> 3) + 1] = ic[0] << 4
        for n in range(ic[2]):
            or16(x, cy * 8 + ic[1] + n, ic[3 + 2 * n], ic[4 + 2 * n])
    return bm, col


def lander_row(n):
    """the landers' row (UQM: 3 x 3 each, 2 apart, centred at 32): its
    64 x 8 pixels, its 8 colours"""
    bm = [[0] * 64 for _ in range(8)]
    n = min(n, 10)
    x = 32 - (5 * n - 2) // 2 if n else 0
    for _ in range(n):
        bm[3][x + 1] = 1
        for y in (4, 5):
            bm[y][x:x + 3] = [1, 1, 1]
        x += 5
    return bm, [0x1B] + [0x10] * 6 + [0x1B]


def run_to(s, addr, times=1):
    """the C64 run until it executes addr (times calls), then stopped
    there (a fixed wait failed under a busy host: warp is slower)"""
    vc.cmd(s, "break exec %04x" % addr)
    for _ in range(times):
        s.sendall(b"x\n")
        vc._running[0] = True
        out = vc._read(s, rb"Stop on", 120)
        vc._running[0] = False
        if "Stop on" not in out:
            sys.exit("pncheck: never at $%04x" % addr)
    vc.cmd(s, "delete")


def main():
    d81, lbl = sys.argv[1], sys.argv[2]
    lab = {}
    for line in open(lbl):
        p = line.split()
        lab[p[2].lstrip(".")] = int(p[1], 16)
    c, d = inc(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "data", "panel64.inc"))
    v = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        s = vc.connect()
        # SOLARSYS running (res64.h RES_STATE: the switches 2 or more, the
        # program 4), at its panel file's unpacking (pn_load): the landers
        # set
        vc.cmd(s, "break exec %04x" % lab["_pn_unpack"])
        t0 = time.time()
        while True:
            s.sendall(b"x\n")
            vc._running[0] = True
            out = vc._read(s, rb"Stop on", 200)
            vc._running[0] = False
            if "Stop on" not in out or time.time() - t0 > 200:
                sys.exit("pncheck: no SOLARSYS")
            st = vc.state(s)
            if st[5] >= 2 and st[3] == 4:
                break
        vc.cmd(s, "delete")
        nland = int(os.environ.get("PN_LANDERS", "10"))
        vc.cmd(s, "bank ram")
        vc.poke(s, RES_GAME + UG["landers"], [nland])
        vc.cmd(s, "bank cpu")
        # the panel drawn: at the flight's first ip_date
        run_to(s, lab["_ip_date"])
        vc.cmd(s, "bank ram")
        gs = vc.mem(s, RES_GAME, 2300)
        bmp = vc.mem(s, 0xE000, 8000)
        scr = vc.mem(s, 0xC000, 1000)
        # another day in flight: the main loop's ip_date draws it
        day = gs[UG["day"]] % 28 + 1
        vc.poke(s, RES_GAME + UG["day"], [day])
        vc.cmd(s, "bank cpu")
        run_to(s, lab["_ip_date"], 2)       # (the new day drawn)
        vc.cmd(s, "bank ram")
        dbm = vc.mem(s, 0xE000 + PN_DATE * 320 + CX0 * 8, 64)
        if os.environ.get("PN_SHOT"):       # (a screenshot, PNG)
            vc.cmd(s, 'screenshot "%s" 2' % os.environ["PN_SHOT"])
    finally:
        vc.stop(v)
    g = dict(drive=gs[UG["drive"]:UG["drive"] + 11],
             jet=gs[UG["jet"]:UG["jet"] + 8],
             module=gs[UG["module"]:UG["module"] + 16],
             nesc=gs[UG["nesc"]], escrace=gs[UG["escrace"]:UG["escrace"] + 12])
    bm, col = model(c, d, g)
    W, R = c["PN_W"], c["PN_ROWS"]
    # (the gauges' numbers; the date's row, ip_date's)
    skip = {(1, x) for x in (2, 3, 4, 5)} | {(R - 1, x) for x in (2, 3, 4, 5)} \
        | {(22 - PN_CY, x) for x in range(W)}
    bad = 0
    for cy in range(25 - PN_CY):
        for cx in range(W):
            if (cy, cx) in skip:
                continue
            a = (PN_CY + cy) * 320 + (CX0 + cx) * 8
            got = [[bmp[a + y] >> (7 - b) & 1 for b in range(8)]
                   for y in range(8)]
            want = [bm[cy * 8 + y][cx * 8:cx * 8 + 8] for y in range(8)]
            gc, wc = scr[(PN_CY + cy) * 40 + CX0 + cx], col[cy][cx]
            if got != want or gc != wc:
                bad += 1
                if bad <= 8:
                    print("pncheck: cell row %d column %d differs (colour "
                          "$%02X, the model's $%02X)" % (cy, cx, gc, wc))
                    for y in range(8):
                        print("   %s  %s" % ("".join(".#"[v] for v in got[y]),
                                             "".join(".#"[v] for v in want[y])))
    # the landers' row
    lbm, lcol = lander_row(nland)
    for cx in range(W):
        a = (PN_CY - 1) * 320 + (CX0 + cx) * 8
        got = [[bmp[a + y] >> (7 - b) & 1 for b in range(8)] for y in range(8)]
        want = [lbm[y][cx * 8:cx * 8 + 8] for y in range(8)]
        gc = scr[(PN_CY - 1) * 40 + CX0 + cx]
        if got != want or gc != lcol[cx]:
            bad += 1
            print("pncheck: the landers' row, column %d differs (colour $%02X,"
                  " the model's $%02X)" % (cx, gc, lcol[cx]))
            for y in range(8):
                print("   %s  %s" % ("".join(".#"[v] for v in got[y]),
                                     "".join(".#"[v] for v in want[y])))
    # the date's digits: 2 of the day, on the panel's row (the font's
    # columns of the first two cells)
    ink = [sum(bin(b).count("1") for b in dbm[c * 8:c * 8 + 8])
           for c in range(8)]
    if sum(ink) < 20:
        bad += 1
        print("pncheck: day %d: no date drawn (%s)" % (day, ink))
    print("pncheck: escorts %d, landers %d, modules %s: %s" % (
        g["nesc"], nland, [m for m in g["module"] if m < 20],
        "%d cells differ" % bad if bad else "the C64 draws the model's panel"))
    sys.exit(1 if bad else 0)


main()
