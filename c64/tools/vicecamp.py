#!/usr/bin/env python3
"""vicecamp.py - a campaign battle on the C64 (make vice-camp): boot the
UQM64 D81 in VICE (PAL, warp, a 1581).  The new game's SOLARSYS (Sol)
is stopped in its flight and its main loop's call of ssr_frame patched
to a stub (a breakpoint would stop VICE in its own monitor, not the
remote one); there the encounter is set up
as SOLARSYS's meeting does it (game/main_solarsys.c: ss_keep, bm_off,
the hand-over g_res.u.camp, the switch), with RBF_AUTO (no player: the
CPU on both sides, RBF_AUTO_STEPS steps at most; the escorts as
packed: ESC_RACE, ESC_CREW), escorts and a flagship
build of guns, tracking, point defense and crew pods.  BATTLE loads the
campaign overlay and the ships (the flagship's: r25) from the disk,
fights, writes the results, and switches back to SOLARSYS, which takes
them (camp_back).  Checked (encount.c UninitEncounter):

  - the end: won, lost or not decided; the enemy's ships destroyed;
  - the escorts left: those with crew, each its race;
  - the bounty only on a victory (RACE_SHIP_COST >> 3 a ship);
  - the flagship's crew, CrewEnlisted;
  - SOLARSYS took the result (g_res.battle back to none) and flies on;
    after a loss (for now: a new game) HYPER makes a new game and hands
    it to SOLARSYS, and the result is not taken.

With --solo the game has no escorts: the flagship fights (the r25
overlay, its build from the modules), and its crew must come back less
or equal (CrewEnlisted + 1 is the crew).

--strong: no escorts against 3 Ilwrath of full crew (most often a loss:
for now a new game, HYPER to SOLARSYS, the result not taken).

usage: tools/vicecamp.py [--solo|--strong] D81 SOLARSYS_LBL [SHOT.png]
(run from c64/)
"""
import os
import re
import socket
import subprocess
import sys
import time

PORT = int(os.environ.get("CAMP_PORT", "6512"))
RES_STATE = 0xB680
RES_GAME = 0xB6E0
RES_SWITCH = 0xB200
# offsets (cc65's layout: game/res64.h, game/gstate64.h)
RS_NEXT, RS_PREV, RS_U, RS_GAME_OK, RS_BATTLE = 3, 4, 45, 93, 94
RB_BACK, RB_FLAGS, RB_OVER, RB_KILLED = 44, 45, 46, 47
UG_N_ESCORTS, UG_ESC_RACE, UG_ESC_CREW, UG_RES_UNITS = 2304, 2305, 2317, 2329
UG_CREW, UG_FUEL, UG_MODULES = 788, 790, 844
STUB = 0xFFC0                       # SOLARSYS's TOPRAM, free past $FFBF

ILWRATH = 14
SHIP_COST_ILWRATH = 1000


PROMPT = rb"\(C:\$[0-9a-f]{4}\) $"
_running = [True]


def _read(s, expect, wait):
    """the reply up to a prompt at its end after expect (a regex)"""
    out = b""
    s.settimeout(wait)
    while True:
        try:
            d = s.recv(65536)
        except socket.timeout:
            break
        if not d:
            break
        out += d
        m = re.search(expect, out) if expect else None
        if (m or not expect) and re.search(PROMPT, out[m.end() if m else 0:]):
            break
    return out.decode("latin-1")


def cmd(s, c, wait=2.0):
    """a monitor command and its reply ("x": none, the emulation goes on).
    A command sent while the emulation runs first stops it, with a prompt
    of its own: so the first after "x" syncs on a register dump."""
    if c == "x":
        s.sendall(b"x\n")
        _running[0] = True
        return ""
    if _running[0]:
        s.sendall(b"r\n")
        _read(s, rb"\.;[0-9a-f]{4}", max(wait, 10.0))
        _running[0] = False
        if c == "r":
            s.sendall(b"r\n")
            return _read(s, rb"\.;[0-9a-f]{4}", wait)
    s.sendall(c.encode() + b"\n")
    exp = {"m": rb">C:", "r": rb"\.;[0-9a-f]{4}"}.get(c.split()[0])
    if exp == rb">C:":
        # the whole dump: its last line's address
        a, b = (int(v, 16) for v in c.split()[1:3])
        exp = (">C:%04x" % (a + (b - a) // 16 * 16)).encode()
    return _read(s, exp, wait)


_sock = []


def connect():
    """the monitor's one connection, for the whole run: VICE serves one
    client at a time, and a connection closed before VICE took it stays
    in its queue (CLOSE-WAIT), so after a few the port takes no more"""
    if _sock:
        return _sock[0]
    time.sleep(3)
    err = None
    for _ in range(60):
        try:
            s = socket.create_connection(("127.0.0.1", PORT), timeout=5)
            break
        except OSError as e:
            err = e
            time.sleep(1)
    else:
        sys.exit("vicecamp: no remote monitor (%s)" % err)
    # the first answer: it comes once VICE has taken the connection
    _running[0] = True
    if not re.search(r"\.;[0-9a-f]{4}", cmd(s, "r", wait=30.0)):
        sys.exit("vicecamp: the monitor does not answer")
    _sock.append(s)
    return s


def mem(s, addr, n):
    out = cmd(s, "m %04x %04x" % (addr, addr + n - 1))
    b = []
    for m in re.finditer(r">C:([0-9a-f]{4})((?:\s+[0-9a-f]{2})+)", out):
        b += [int(x, 16) for x in m.group(2).split()[:16]]
    return b[:n]


def poke(s, addr, data):
    cmd(s, "> %04x %s" % (addr, " ".join("%02x" % v for v in data)))


def label(lbl, name):
    for line in open(lbl):
        p = line.split()
        if len(p) == 3 and p[2] == "." + name:
            return int(p[1], 16)
    sys.exit("vicecamp: no %s in %s" % (name, lbl))


def after(lbl, addr):
    """the next code label's address after addr"""
    best = 0x10000
    for line in open(lbl):
        p = line.split()
        if len(p) == 3 and not p[2].startswith(".__"):
            a = int(p[1], 16)
            if addr < a < best:
                best = a
    return best


def main():
    args = sys.argv[1:]
    strong = "--strong" in args
    if strong:
        args.remove("--strong")
    solo = "--solo" in args or strong
    if "--solo" in args:
        args.remove("--solo")
    d81, lbl = args[0], args[1]
    shot = os.path.abspath(args[2] if len(args) > 2 else "camp.png")
    main_lo = label(lbl, "_main")
    main_hi = after(lbl, main_lo)
    ssr_frame = label(lbl, "_ssr_frame")
    ss_keep = label(lbl, "_ss_keep")
    bm_off = label(lbl, "_bm_off")

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    bad = 0
    try:
        # SOLARSYS (4) started by HYPER (3), its game made
        t0 = time.time()
        while True:
            time.sleep(2)
            s = connect()
            r = mem(s, RES_STATE, 96)
            if len(r) == 96 and r[0] == 0x55 and r[RS_NEXT] == 4 \
                    and r[RS_PREV] == 3 and r[RS_GAME_OK]:
                break
            if os.environ.get("CAMP_DEBUG"):
                print("vicecamp: %d s: %s" % (time.time() - t0,
                      " ".join("%02x" % v for v in r[:8]) if r else "-"))
            cmd(s, "x")
            if time.time() - t0 > 300:
                sys.exit("vicecamp: no SOLARSYS")
        cmd(s, "x")
        time.sleep(5)                   # (flying)
        s = connect()
        code = mem(s, main_lo, main_hi - main_lo)
        call = bytes([0x20, ssr_frame & 255, ssr_frame >> 8])
        at = bytes(code).find(call)
        if at < 0 or bytes(code).find(call, at + 1) >= 0:
            sys.exit("vicecamp: no single call of ssr_frame in main")
        at += main_lo
        print("vicecamp: SOLARSYS flying after %d s (warp)"
              % (time.time() - t0))

        # the game: 2 escorts more (a Spathi, an Arilou), the flagship's
        # build, 60 crew
        g = RES_GAME
        poke(s, g + UG_N_ESCORTS, [0 if solo else 3])
        poke(s, g + UG_ESC_RACE + 1, [6, 0])
        poke(s, g + UG_ESC_CREW + 1, [30, 6])
        e0 = mem(s, g + UG_ESC_RACE, 3) + mem(s, g + UG_ESC_CREW, 3)
        print("vicecamp: escorts before: races %s, crews %s"
              % ([v & 0x1F for v in e0[:3]], [v & 0x3F for v in e0[3:]]))
        poke(s, g + UG_CREW, [60, 0])
        mods = mem(s, g + UG_MODULES, 16)
        for i, v in ((15, 11), (14, 9), (13, 10), (0, 10), (3, 12), (4, 13),
                     (1, 3), (2, 3)):
            mods[i] = v
        poke(s, g + UG_MODULES, mods)
        ru0 = mem(s, g + UG_RES_UNITS, 4)
        ru0 = ru0[0] | ru0[1] << 8 | ru0[2] << 16 | ru0[3] << 24
        # the enemy: 3 Ilwrath (one with 5 crew), or 2 with 5 (--solo);
        # RBF_AUTO
        u = RES_STATE + RS_U
        n_en = 2 if solo and not strong else 3
        en_crew = [0, 0, 0] if strong else [5, 5] if solo else [0, 0, 5]
        camp = [n_en, 0] + [ILWRATH] * n_en + [0] * (14 - n_en) + en_crew \
            + [0] * (14 - n_en) + [5, 6, 7][:n_en] + [0] * (14 - n_en) \
            + [4, 2, 0xEE, 0xEE]
        poke(s, u, camp)
        poke(s, RES_STATE + RS_BATTLE, [2])
        poke(s, RES_STATE + RS_NEXT, [1, 4])
        # main_solarsys.c's meeting: ss_keep, bm_off, then the switch
        poke(s, STUB, [0x20, ss_keep & 255, ss_keep >> 8,
                       0x20, bm_off & 255, bm_off >> 8,
                       0x4C, RES_SWITCH & 255, RES_SWITCH >> 8])
        poke(s, at, [0x20, STUB & 255, STUB >> 8])
        cmd(s, "x")
        t1 = time.time()
        shot_mid = re.sub(r"\.png$", "", shot) + "_mid.png"
        mid = False

        # back in SOLARSYS (prev BATTLE, 1), which took the result
        last = None
        while True:
            time.sleep(3)
            s = connect()
            r = mem(s, RES_STATE, 96)
            if len(r) == 96 and r[RS_NEXT] == 4 and r[RS_PREV] in (1, 3) \
                    and r[RS_BATTLE] == 0 and r[RS_GAME_OK]:
                break
            pc = re.search(r"\.;([0-9a-f]{4})", cmd(s, "r"))
            now = (r[RS_NEXT], r[RS_PREV], r[RS_BATTLE],
                   r[RS_U + RB_OVER]) if len(r) == 96 else None
            if not mid and now and now[0] == 1 and now[1] == 4 \
                    and time.time() - t1 > 6:
                cmd(s, 'screenshot "%s" 2' % shot_mid)
                mid = True
            if now != last:
                print("vicecamp: %3d s: next %s prev %s battle %s over %s"
                      " (pc %s)" % ((time.time() - t1,) + (now or (0,) * 4)
                                    + (pc.group(1) if pc else "?",)))
                last = now
            if time.time() - t1 > 600:
                cmd(s, 'screenshot "%s" 2' % shot)
                time.sleep(1)
                sys.exit("vicecamp: no way back to SOLARSYS (pc %s; %s)"
                         % (pc.group(1) if pc else "?", shot))
            cmd(s, "x")
        print("vicecamp: the battle and back in %d s (warp)"
              % (time.time() - t1))
        c = r[RS_U:RS_U + 48]
        over, killed = c[RB_OVER], c[RB_KILLED]
        crews = c[16:16 + n_en]
        n_esc = mem(s, g + UG_N_ESCORTS, 1)[0]
        esc = mem(s, g + UG_ESC_RACE, n_esc) + mem(s, g + UG_ESC_CREW, n_esc)
        crew = mem(s, g + UG_CREW, 2)
        crew = crew[0] | crew[1] << 8
        ru = mem(s, g + UG_RES_UNITS, 4)
        ru = ru[0] | ru[1] << 8 | ru[2] << 16 | ru[3] << 24
        cmd(s, "x")

        lost_route = r[RS_PREV] == 3
        names = {1: "won", 2: "lost", 3: "not decided"}
        print("vicecamp: %s; the enemy's crews %s, %d killed"
              % (names.get(over, "?%02x" % over), crews, killed))
        print("vicecamp: escorts %d (races %s, crews %s), CrewEnlisted %d"
              ", RU %d -> %d" % (n_esc, [v & 0x1F for v in esc[:n_esc]],
                                 [v & 0x3F for v in esc[n_esc:]], crew, ru0,
                                 ru))

        def check(ok, what):
            global_bad[0] += 0 if ok else 1
            if not ok:
                print("vicecamp: FAIL: " + what)
        global_bad = [0]
        check(over in names, "the end recorded")
        check(lost_route == (over == 2), "a loss (only) makes a new game")
        if over == 1:
            check(killed == n_en and crews == [0] * n_en, "won: all killed")
            check(ru == ru0 + n_en * (SHIP_COST_ILWRATH >> 3), "won: bounty")
        else:
            check(killed == sum(1 for v in crews if v == 0), "killed")
            # (a loss: a new game, its own RU)
            check(lost_route or ru == ru0, "no bounty")
        if not lost_route:
            check(crew <= 60, "the flagship's crew")
            check(n_esc <= (0 if solo else 3), "the escorts")
            for i in range(n_esc):
                check(esc[n_esc + i] & 0x3F, "an escort left with no crew")
        bad = global_bad[0]

        # SOLARSYS flies on: a screenshot after a while
        time.sleep(5)
        s = connect()
        cmd(s, 'screenshot "%s" 2' % shot)
        cmd(s, "x")
        time.sleep(1)
        print("vicecamp: %s" % ("FAILED" if bad else "all checks passed"))
    finally:
        vice.terminate()
        try:
            vice.wait(5)
        except subprocess.TimeoutExpired:
            vice.kill()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
