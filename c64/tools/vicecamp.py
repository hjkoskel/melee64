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

--comm: the hand-over goes to COMM, as SOLARSYS's camp_call makes it
(g_uqm.comm COMM_SHIPS): COMM, a test's (RBF_AUTO), attacks at once and
goes to BATTLE.  --history: as --talk, and at its first response list
the alien's words shown again (history_check).  --talk: COMM converses
with the Ilwrath first (RBF_TALK:
the responses by rule; they stay hostile), then the battle.  A shot of
COMM's screen is taken as it talks (SHOT_comm.png).

--orbit: into Mercury's orbit, ORBIT's music looked at.

--flee: the battle's ships warp in (b64_ship.hyper HYPER_WARP and the
frames left: drawn yellow, moving), then the first of the game's runs
away (its flee set as RUN/STOP sets it, b64_flee): it stops, cycles
UQM's reds (the sprite's colour each frame as render_c64.s ds_flee
has it), warps out (yellow) and is gone; shots along the way
(<SHOT>_warp<n>.png, _flee<n>, _out<n>).  Its hand-over also has
RBF_NO_CLOAK (as COMM sets it for the Ilwrath the probe called): the
Ilwrath never cloaks.  From BATTLE's frames as each
is drawn (plat_flip_request: a breakpoint, BATTLE's code there checked;
its step and its draw's sprite colours agree there, not at the flip in
the raster interrupt, which the next step may have begun by).

usage: tools/vicecamp.py [--solo|--strong] [--comm|--talk|--orbit|--flee]
                         D81 SOLARSYS_LBL [SHOT.png]
(run from c64/)
"""
import os
import re
import socket
import subprocess
import sys
import time



def free_port():
    """a port no one listens on (the system's pick)"""
    t = socket.socket()
    try:
        t.bind(("127.0.0.1", 0))
        return t.getsockname()[1]
    finally:
        t.close()


# each VICE's monitor on a port of its own (CAMP_PORT: a fixed one): a
# VICE started while another still holds its port runs without a
# monitor, silently, and the checks then talk to the old one or to none
_FIXED_PORT = os.environ.get("CAMP_PORT")
# (tools/vicerec.py: the run recorded at the C64's pace, no warp)
RECORD = bool(os.environ.get("VICE_RECORD"))
SLOW = 8 if RECORD else 1          # (its fixed waits: times as long)
PORT = int(_FIXED_PORT) if _FIXED_PORT else free_port()


def stop(vice):
    """VICE out and gone (its port free), the monitor's connection
    closed; the next VICE gets a new port"""
    global PORT
    for s in _sock:
        try:
            s.close()
        except OSError:
            pass
    _sock.clear()
    if vice.poll() is None:
        vice.terminate()
    try:
        vice.wait(10)
    except subprocess.TimeoutExpired:
        vice.kill()
        vice.wait()
    if not _FIXED_PORT:
        PORT = free_port()


RES_STATE = 0xB680
RES_GAME = 0xB6E0
RES_SWITCH = 0xB200
STUB = 0xFFC0                       # SOLARSYS's TOPRAM, free past $FFBF


# the starbase's bitmap screens (game/sbovl64.c sb_scr): their titles
SB_SCREENS = {1: "Starbase", 2: "Outfit Starship", 3: "Shipyard"}


def bm_font():
    """game/sbovl64.c's 3 x 5 font: {its five row bytes: the letter}"""
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "game", "sbovl64.c")).read()
    body = re.search(r"font\[64\]\[5\] =\s*\{(.*?)\n\};", src, re.S).group(1)
    rows = [tuple(int(v, 16) for v in g.split(","))
            for g in re.findall(r"\{([0-9A-Fx,]+)\}", body)]
    f = dict((r, chr(k + 64 if k < 32 else k)) for k, r in enumerate(rows)
             if r != (0x55,) * 5)
    f[(0x55,) * 5] = " "
    return f


def bm_rows(bm, y0, y1):
    """the bitmap's letters (bm_font) on rows y0..y1 ('.' where none)"""
    f = bm_font()
    return ["".join(f.get(tuple(bm[(y * 40 + x) * 8 + 1:(y * 40 + x) * 8
                                   + 6]), ".") for x in range(40))
            for y in range(y0, y1 + 1)]


def history_check(s):
    """--talk: the alien's words again (main_comm.c history: left in the
    response list, the pages by fire): at COMM's first comm_choose, its
    auto_play off for that choice; the window's text noted, a mark put in
    its spare column; left, then fire for each page ('>' in its corner);
    the same text in the end, the mark gone (the window drawn again).
    Then fire picks the first response and auto_play goes on.  Returns 0
    when it passed; the C64 left running"""
    choose = label("comm.lbl", "_comm_choose")
    auto = label("comm.lbl", "_auto_play")
    keys = label("comm.lbl", "_comm_script")
    split = label("comm.lbl", "_comm_split")
    cmd(s, "break exec %04x" % choose)
    t0 = time.time()
    while time.time() - t0 < 120:
        s.sendall(b"x\n")
        _running[0] = True
        out = _read(s, rb"Stop on", 60)
        _running[0] = False
        r = state(s)
        if "Stop on" in out and len(r) == 96 and r[RS_NEXT] == 6:
            break
    else:
        print("vicecamp: FAIL: no response list in COMM")
        return 1
    cmd(s, "delete")
    poke(s, auto, [0])
    cmd(s, "x")
    time.sleep(3)
    s = connect()
    top, bot = (14, 19) if mem(s, split, 1) == [1] else (2, 15)

    def window():
        b = mem(s, 0xC000 + top * 40, (bot - top + 1) * 40)
        return [b[i * 40 + 1:i * 40 + 39] for i in range(bot - top + 1)], b
    before, _ = window()
    poke(s, 0xC000 + top * 40 + 39, [0x18])     # (an X: the mark)
    poke(s, keys, [IN_LEFT, 0])
    at, pages, ok = 1, 0, False
    t0 = time.time()
    while time.time() - t0 < 60:
        cmd(s, "x")
        time.sleep(1)
        s = connect()
        now, raw = window()
        if raw[(bot - top) * 40 + 39] & 0x7F == 0x3E:      # '>': more
            poke(s, keys + at, [IN_FIRE, 0])
            at += 1
            pages += 1
            continue
        if raw[39] & 0x7F != 0x18 and now == before:
            ok = True
            break
    print("vicecamp: the alien's words again (left): %d page%s, %s"
          % (pages + 1, "" if pages == 0 else "s",
             "as before" if ok else "NOT as before"))
    poke(s, auto, [1])
    poke(s, keys + at, [IN_FIRE, 0])
    cmd(s, "x")
    return 0 if ok else 1


def watch_comm(shot, done, limit=120, titles=()):
    """COMM's text screen ($C000) as it runs, until done(res_state): the
    alien's lines seen (rows 2-15, or 14-19 under a portrait: COMM's
    comm_split; the responses are picked at once); a shot (SHOT_comm.png,
    if shot) of the first screen with three lines.  watch_comm.music:
    the looks at a portrait, and those with the music playing (mus_busy:
    the alien's song)"""
    seen, shot_c, t2, slow = [], None, time.time(), False
    split = label("comm.lbl", "_comm_split")
    busy = label("comm.lbl", "_mus_busy")
    sb_scr = label("comm.lbl", "_sb_scr")
    watch_comm.music = [0, 0]
    while time.time() - t2 < limit:
        time.sleep(0.25)
        s = connect()
        r = state(s)
        if len(r) == 96 and done(r):
            if os.environ.get("CAMP_DEBUG"):
                print("vicecamp: %5.1f s: done: next %d prev %d"
                      % (time.time() - t2, r[RS_NEXT], r[RS_PREV]))
            if slow:
                cmd(s, "warp on")
            cmd(s, "x")
            break
        # COMM (started, its loading included) at the C64's pace: the
        # pages seen
        if (len(r) == 96 and r[RS_NEXT] == 6) != slow:
            slow = not slow
            cmd(s, "warp %s" % ("off" if slow else "on"))
        d018 = mem(s, 0xD018, 1)           # (bit 0 reads 1)
        d011 = mem(s, 0xD011, 1)
        if os.environ.get("CAMP_DEBUG") and len(r) != 96:
            print("vicecamp: %5.1f s: the state read %d bytes"
                  % (time.time() - t2, len(r)))
        if os.environ.get("CAMP_DEBUG") and len(r) == 96:
            pc = re.search(r"\.;([0-9a-f]{4})", cmd(s, "r"))
            print("vicecamp: %5.1f s: next %d prev %d d018 %s d011 %s pc %s"
                  % (time.time() - t2, r[RS_NEXT], r[RS_PREV], d018, d011,
                     pc.group(1) if pc else "?"))
        portrait = slow and mem(s, split, 1) == [1]
        if portrait:
            watch_comm.music[0] += 1
            watch_comm.music[1] += mem(s, busy, 1)[0] > 0
        if portrait:                        # (the IRQ's split: either)
            if not d018 or d018[0] & 0xFE not in (0x02, 0x08) or not d011 \
                    or d011[0] & 0x10 != 0x10:
                cmd(s, "x")
                continue
        elif d018 and d018[0] & 0xFE == 0x08 and d011 \
                and d011[0] & 0x30 == 0x30:
            # the starbase's bitmap screens (sbovl64.c sb_scr: set once
            # drawn): a shot of each, once, and its text (rows 0, 22-24)
            t = SB_SCREENS.get(mem(s, sb_scr, 1)[0])
            if t in titles and t not in watch_comm.shots:
                f = re.sub(r"\.png$", "", shot) + "_%s.png" % t.split()[0]
                cmd(s, 'screenshot "%s" 2' % f)
                bm = mem(s, 0xE000, 8000)
                watch_comm.shots[t] = [ln.replace(".", " ").rstrip()
                                       for ln in bm_rows(bm, 0, 0)
                                       + bm_rows(bm, 22, 24)]
                if not any(watch_comm.shots[t]):    # (the menu: buttons)
                    watch_comm.shots[t] = ["(the picture)"]
            cmd(s, "x")
            continue
        elif not d018 or d018[0] & 0xFE != 0x02 or not d011 \
                or d011[0] & 0x30 != 0x10:  # (not COMM's text screen)
            cmd(s, "x")
            continue
        rows = screen_rows(mem(s, 0xC000, 1000))
        win = rows[14:20] if portrait else rows[2:16]
        for t in titles if not portrait else ():
            # a screen by its title (row 0): a shot of it, once
            if rows[0].strip() == t and t not in watch_comm.shots:
                f = re.sub(r"\.png$", "", shot) + "_%s.png" % t.split()[0]
                cmd(s, 'screenshot "%s" 2' % f)
                watch_comm.shots[t] = rows
        for ln in win:
            if ln and ln not in seen:
                seen.append(ln)
        if shot and shot_c is None and sum(1 for ln in win if ln) >= 3:
            shot_c = re.sub(r"\.png$", "", shot) + "_comm.png"
            cmd(s, 'screenshot "%s" 2' % shot_c)
        cmd(s, "x")
    print("vicecamp: COMM's lines: %d%s" % (len(seen), "".join(
        "\n    | " + ln for ln in seen[:14])))
    if watch_comm.music[0]:
        print("vicecamp: the music played in %d of %d looks at a portrait"
              % (watch_comm.music[1], watch_comm.music[0]))
    return seen


FLEE_FRAMES = 131                   # game/battle64.h
FL_COL = [9, 9, 2, 2, 2, 8, 8, 10, 10, 15, 1, 15, 10, 10, 8, 8, 2, 2, 2, 9]


def flee_colour(f):
    """render_c64.s ds_flee: the colour at flee f"""
    return FL_COL[((FLEE_FRAMES - f) >> 1 if f >= 52 else 51 - f) % 20]


def flee_watch(shot, blbl="battlec.lbl", prg="battlec.prg"):
    """--flee (see the top): 0 when it passed; the C64 left running"""
    flip = label(blbl, "_plat_flip_request")
    gb = label(blbl, "_g_battle")
    scol = label(blbl, "_g_spr_col")
    ship0, frame = gb + 1344, gb + 1430
    code = open(prg, "rb").read()
    want = list(code[flip - 0x0801 + 2:flip - 0x0801 + 2 + 8])
    base = re.sub(r"\.png$", "", shot)
    s = connect()
    cmd(s, "break exec %04x" % flip)
    t0 = time.time()
    warp_in = set()
    warp_out = set()
    flee_seen = {}
    bad_col = []
    cloaked = 0
    gone = poked = False
    shots = 0
    last_in = None
    # the shots: as each of these is passed (draws may skip steps)
    at = {"warp": [14, 8, 2], "flee": [130, 100, 60, 30, 5],
          "out": [14, 8, 2]}

    def shoot(kind, v):
        if at[kind] and v <= at[kind][0]:
            while at[kind] and v <= at[kind][0]:
                at[kind].pop(0)
            cmd(s, 'screenshot "%s_%s%d.png" 2' % (base, kind, v))
            return 1
        return 0
    while time.time() - t0 < 300 and not gone:
        s.sendall(b"x\n")
        _running[0] = True
        out = _read(s, rb"Stop on", 60)
        _running[0] = False
        if "Stop on" not in out:
            break
        if mem(s, flip, 8) != want:
            continue                    # (not BATTLE yet)
        fr = mem(s, frame, 1)[0]
        sh = mem(s, ship0, 26)
        col = mem(s, scol, 1)[0] & 15
        active, hyper, boom, flee = sh[4], sh[18], sh[19], sh[21]
        cloaked += mem(s, ship0 + 26 + 16, 1)[0] != 0   # (RBF_NO_CLOAK)
        if not poked:
            if active and hyper & 0x80 and not hyper & 0x40:
                if col != 7:
                    bad_col.append(("in", hyper, col))
                shots += shoot("warp", hyper & 0x3F)
                warp_in.add(hyper)
                last_in = fr
            elif active and not hyper and not boom and last_in is not None \
                    and fr - last_in > 20:
                poke(s, ship0 + 21, [FLEE_FRAMES + 1])     # b64_flee (0)
                poked = fr
                print("vicecamp: flee from frame %d (the warp in: %d"
                      " states seen)" % (fr, len(warp_in)))
            continue
        if not active:
            gone = fr
            break
        if hyper & 0xC0 == 0xC0:
            if col != 7:
                bad_col.append(("out", hyper, col))
            shots += shoot("out", hyper & 0x3F)
            warp_out.add(hyper)
        elif flee and not hyper:
            if col != flee_colour(flee):
                bad_col.append(("flee", flee, col))
            shots += shoot("flee", flee)
            flee_seen[flee] = col
    cmd(s, "delete")
    cmd(s, "x")
    print("vicecamp: warp in %d, flee %d frames (colours %s), warp out %d,"
          " gone at frame %s; %d shots; the Ilwrath cloaked in %d"
          % (len(warp_in), len(flee_seen),
             "".join("%x" % flee_seen[f] for f in sorted(flee_seen,
                                                          reverse=True)),
             len(warp_out), gone, shots, cloaked))
    bad = 0
    for ok, what in ((len(warp_in) >= 5, "the warp in seen"),
                     (poked, "the flee started"),
                     (len(flee_seen) >= 20, "the flee's colours seen"),
                     (not bad_col, "colours: %s" % bad_col[:6]),
                     (len(warp_out) >= 5, "the warp out seen"),
                     (gone, "the ship gone"),
                     (not cloaked, "the Ilwrath cloaked (RBF_NO_CLOAK)")):
        if not ok:
            print("vicecamp: FAIL: " + what)
            bad += 1
    return bad


def music_ok():
    """the alien's song heard in at least half the looks at its
    portrait (watch_comm)"""
    n, on = watch_comm.music
    return n == 0 or 2 * on >= n


watch_comm.shots = {}


def screen_rows(b):
    """the 25 rows of a text screen's codes (the mixed-case set), as
    text (blanks stripped)"""
    out = []
    for y in range(25):
        t = ""
        for c in b[y * 40:y * 40 + 40]:
            c &= 0x7F
            t += chr(c + 96) if 1 <= c <= 26 else chr(c) if 32 <= c < 64 \
                else chr(c) if 65 <= c <= 90 else "@" if c == 0 else "?"
        out.append(t.rstrip())
    return out


def offsets(fields):
    """cc65's offsetof of each "struct.field" (game/res64.h,
    game/gstate64.h): compiled, not copied (a layout's change moves
    them)"""
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "off.c")
        with open(c, "w") as f:
            f.write('#include <stddef.h>\n#include "game/gstate64.h"\n'
                    '#include "game/res64.h"\nconst unsigned o[] = {\n')
            for fl in fields:
                t, m = fl.split(".")
                f.write("offsetof (%s, %s),\n" % (t, m))
            f.write("0 };\n")
        subprocess.run(["cc65", "-t", "c64", "-I.", "-o",
                        os.path.join(d, "off.s"), c], check=True)
        words = re.findall(r"\.word\s+\$([0-9A-Fa-f]+)",
                           open(os.path.join(d, "off.s")).read())
    return [int(w, 16) for w in words[:len(fields)]]


(RS_NEXT, RS_PREV, RS_U, RS_GAME_OK, RS_BATTLE, UG_N_ESCORTS, UG_ESC_RACE,
 UG_ESC_CREW, UG_RES_UNITS, UG_CREW, UG_FUEL, UG_MODULES, UG_COMM) = offsets(
    ["res_state.next", "res_state.prev", "res_state.u", "res_state.game_ok",
     "res_state.battle", "uqm_game.n_escorts", "uqm_game.escort_race",
     "uqm_game.escort_crew", "uqm_game.res_units", "uqm_game.crew_enlisted",
     "uqm_game.fuel", "uqm_game.module_slots", "uqm_game.comm"])
(UG_ACTIVITY, UG_IP_X, UG_IP_PLANET, UG_IN_ORBIT, UG_STATE) = offsets(
    ["uqm_game.activity", "uqm_game.ip_x", "uqm_game.ip_planet",
     "uqm_game.in_orbit", "uqm_game.state"])
(RB_NAME,) = offsets(["res_battle.name"])
STARBASE_AVAILABLE = 485            # data/state64.h (a bit)
START_ENCOUNTER = 0x0400
(RB_BACK, RB_FLAGS, RB_OVER, RB_KILLED) = offsets(
    ["res_battle.back", "res_battle.flags", "res_battle.over",
     "res_battle.killed"])

ILWRATH = 14
IN_LEFT, IN_FIRE = 0x04, 0x10        # (game/input64.h)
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


def _drain(s):
    """what an earlier command's reply left (one that came late)"""
    s.setblocking(False)
    try:
        while s.recv(65536):
            pass
    except OSError:
        pass
    finally:
        s.setblocking(True)


def cmd(s, c, wait=2.0):
    """a monitor command and its reply ("x": none, the emulation goes on).
    A command sent while the emulation runs first stops it, with a prompt
    of its own: so the first after "x" syncs on a register dump."""
    if RECORD and c.startswith("warp on"):
        return ""                   # (a recording: the C64's pace)
    if not _running[0]:
        _drain(s)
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
    """n bytes from addr (a dump that comes short or not from addr: again,
    with longer waits)"""
    for k in range(3):
        out = cmd(s, "m %04x %04x" % (addr, addr + n - 1), wait=2.0 + 4 * k)
        b = []
        at = None
        for m in re.finditer(r">C:([0-9a-f]{4})((?:\s+[0-9a-f]{2})+)", out):
            if at is None:
                at = int(m.group(1), 16)
            b += [int(x, 16) for x in m.group(2).split()[:16]]
        if at == addr and len(b) >= n:
            break
    return b[:n]


def state(s):
    """res_state, from the RAM: $B680 is under the BASIC ROM, which the
    loader may have in as the C64 is stopped (its bytes then read as a
    state that is done)"""
    cmd(s, "bank ram")
    r = mem(s, RES_STATE, 96)
    cmd(s, "bank cpu")
    return r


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


def starbase_route(s, at, lbl, shot, outfit=False):
    """--starbase: into Earth's orbit as SOLARSYS goes (ss_save, the
    world in g_uqm.in_orbit), ORBIT (Sol's generator: the starbase),
    COMM (the commander, no player: RBF_AUTO | RBF_TALK), back out of
    ORBIT into SOLARSYS"""
    g = RES_GAME
    ss_save = label(lbl, "_ss_save")
    bm_off = label(lbl, "_bm_off")
    if outfit:
        # the starbase allied (STARBASE_AVAILABLE): its menu, the check
        a = g + UG_STATE + (STARBASE_AVAILABLE >> 3)
        poke(s, a, [mem(s, a, 1)[0] | 1 << (STARBASE_AVAILABLE & 7)])
        poke(s, RES_STATE + RS_U + RB_NAME, [0, 0, 0, 0])
    poke(s, RES_STATE + RS_U + RB_FLAGS, [6])
    poke(s, RES_STATE + RS_BATTLE, [0])
    poke(s, RES_STATE + RS_NEXT, [5, 4])
    ip_pl, in_or = g + UG_IP_PLANET, g + UG_IN_ORBIT
    stub = [0x20, ss_save & 255, ss_save >> 8,
            0xA9, 3, 0x8D, ip_pl & 255, ip_pl >> 8,       # Earth
            0xA9, 2, 0x8D, in_or & 255, in_or >> 8,       # its moon 1
            0x20, bm_off & 255, bm_off >> 8,
            0x4C, RES_SWITCH & 255, RES_SWITCH >> 8]
    poke(s, STUB, stub)
    poke(s, at, [0x20, STUB & 255, STUB >> 8])
    cmd(s, "x")
    t1 = time.time()
    seen = watch_comm(shot, lambda r: r[RS_NEXT] == 4 and r[RS_PREV] == 5
                      and r[RS_GAME_OK], limit=300,
                      titles=("Starbase", "Outfit Starship", "Shipyard"))
    s = connect()
    r = state(s)
    bad = 0
    if outfit:
        # the overlay's sb_auto against the host's
        nm = r[RS_U + RB_NAME:RS_U + RB_NAME + 4]
        host = subprocess.run(["./test_starbase", "--auto", "400"],
                              stdout=subprocess.PIPE,
                              universal_newlines=True).stdout
        hc = int(re.search(r"crc ([0-9a-f]{4})", host).group(1), 16)
        cc = nm[2] | nm[3] << 8
        print("vicecamp: sb_auto: C64 %s %04x, host %04x (%s)"
              % ("".join(map(chr, nm[:2])), cc, hc, host.strip()))
        if nm[:2] != [ord("S"), ord("B")] or cc != hc:
            print("vicecamp: FAIL: the starbase's rules differ")
            bad += 1
        for t in ("Starbase", "Outfit Starship", "Shipyard"):
            rows = watch_comm.shots.get(t)
            if not rows:
                print("vicecamp: FAIL: no %s screen seen" % t)
                bad += 1
                continue
            print("vicecamp: the %s screen:%s" % (t, "".join(
                "\n    | " + ln for ln in rows if ln)))
    act = mem(s, g + UG_ACTIVITY, 2)
    orb = mem(s, g + UG_IN_ORBIT, 1)
    cmd(s, "x")
    print("vicecamp: back in %d s (warp): next %d prev %d battle %d,"
          " activity %04x, in_orbit %d" % (time.time() - t1, r[RS_NEXT],
                                           r[RS_PREV], r[RS_BATTLE],
                                           act[0] | act[1] << 8, orb[0]))
    for ok, what in ((outfit or len(seen) >= 3, "no conversation seen"),
                     (music_ok(), "no music in the conversation"),
                     (r[RS_NEXT] == 4 and r[RS_PREV] == 5,
                      "not back in SOLARSYS from ORBIT"),
                     (r[RS_BATTLE] == 0, "the hand-over not taken"),
                     (not (act[0] | act[1] << 8) & START_ENCOUNTER,
                      "START_ENCOUNTER left"),
                     (orb[0] == 0, "still in orbit")):
        if not ok:
            print("vicecamp: FAIL: " + what)
            bad += 1
    # SOLARSYS flies on (its main loop reached again): a shot
    time.sleep(8)
    s = connect()
    pc = re.search(r"\.;([0-9a-f]{4})", cmd(s, "r"))
    pc = int(pc.group(1), 16) if pc else 0
    cmd(s, 'screenshot "%s" 2' % shot)
    cmd(s, "x")
    print("vicecamp: SOLARSYS after 8 s: pc %04x" % pc)
    print("vicecamp: %s" % ("FAILED" if bad else "all checks passed"))
    return bad


def orbit_route(s, at, lbl, shot):
    """--orbit: into Mercury's orbit as SOLARSYS goes (as --starbase's),
    ORBIT's scan menu with its music (C64FULLUQMPORT.md section 7.16):
    looked at a second at a time, at the C64's pace, for ORBIT_LOOKS"""
    g = RES_GAME
    ss_save = label(lbl, "_ss_save")
    bm_off = label(lbl, "_bm_off")
    busy = label("orbit.lbl", "_mus_busy")
    poke(s, RES_STATE + RS_U + RB_FLAGS, [6])
    poke(s, RES_STATE + RS_BATTLE, [0])
    poke(s, RES_STATE + RS_NEXT, [5, 4])
    ip_pl, in_or = g + UG_IP_PLANET, g + UG_IN_ORBIT
    stub = [0x20, ss_save & 255, ss_save >> 8,
            0xA9, 1, 0x8D, ip_pl & 255, ip_pl >> 8,       # Mercury
            0xA9, 1, 0x8D, in_or & 255, in_or >> 8,       # the world
            0x20, bm_off & 255, bm_off >> 8,
            0x4C, RES_SWITCH & 255, RES_SWITCH >> 8]
    poke(s, STUB, stub)
    poke(s, at, [0x20, STUB & 255, STUB >> 8])
    cmd(s, "x")
    t1 = time.time()
    while True:                         # ORBIT, its music started
        time.sleep(1)
        s = connect()
        r = state(s)
        on = mem(s, busy, 1)[0] if len(r) == 96 and r[RS_NEXT] == 5 else 0
        cmd(s, "x")
        if on:
            break
        if time.time() - t1 > 120:
            print("vicecamp: FAIL: ORBIT's music never started")
            return 1
    s = connect()
    cmd(s, "warp off")
    cmd(s, "x")
    looks = int(os.environ.get("ORBIT_LOOKS", "10"))
    n = 0
    for i in range(looks):
        time.sleep(1)
        s = connect()
        r = state(s)
        b = mem(s, busy, 1)[0]
        ok = len(r) == 96 and r[RS_NEXT] == 5 and b > 0
        n += ok
        if not ok:                      # (what the look saw)
            pc = re.search(r"\.;([0-9a-f]{4})", cmd(s, "r"))
            print("vicecamp: look %d: next %s, busy %d, pc %s"
                  % (i, r[RS_NEXT] if len(r) == 96 else "?", b,
                     pc.group(1) if pc else "?"))
        if i == looks - 1:
            cmd(s, 'screenshot "%s" 2' % shot)
        cmd(s, "x")
    print("vicecamp: ORBIT: the music played in %d of %d looks"
          % (n, looks))
    bad = 2 * n < looks
    print("vicecamp: %s" % ("FAILED" if bad else "all checks passed"))
    return 1 if bad else 0


def main():
    args = sys.argv[1:]
    orbit = "--orbit" in args
    if orbit:
        args.remove("--orbit")
    strong = "--strong" in args
    if strong:
        args.remove("--strong")
    solo = "--solo" in args or strong
    if "--solo" in args:
        args.remove("--solo")
    history = "--history" in args
    if history:
        args.remove("--history")
    talk = "--talk" in args or history
    if "--talk" in args:
        args.remove("--talk")
    comm = "--comm" in args or talk
    if "--comm" in args:
        args.remove("--comm")
    outfit = "--outfit" in args
    if outfit:
        args.remove("--outfit")
    starbase = "--starbase" in args or outfit
    if "--starbase" in args:
        args.remove("--starbase")
    flee = "--flee" in args
    if flee:
        args.remove("--flee")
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
    talk_bad = 0
    try:
        # SOLARSYS (4) started by HYPER (3), its game made
        t0 = time.time()
        while True:
            time.sleep(2)
            s = connect()
            r = state(s)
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

        g = RES_GAME
        if starbase:
            return starbase_route(s, at, lbl, shot, outfit)
        if orbit:
            return orbit_route(s, at, lbl, shot)

        # the game: 2 escorts more (a Spathi, an Arilou), the flagship's
        # build, 60 crew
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
            + [4, (6 if talk else 2) | (8 if flee else 0), 0xEE, 0xEE]
        poke(s, u, camp)
        if comm:
            # camp_call (PRG_ID_SOLARSYS, COMM_SHIPS): to COMM
            poke(s, g + UG_COMM, [0xFF])
            poke(s, RES_STATE + RS_BATTLE, [0])
            poke(s, RES_STATE + RS_NEXT, [6, 4])
        else:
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
        if flee:
            talk_bad += flee_watch(shot)
        if history:
            talk_bad += history_check(s)
        if comm:
            seen = watch_comm(shot if talk and not history else None,
                              lambda r: r[RS_NEXT] != 6)
            if history:
                pass                # (the conversation cut short there)
            elif talk and len(seen) < 3:
                print("vicecamp: FAIL: no conversation seen")
                talk_bad = 1
            if talk and not music_ok():
                print("vicecamp: FAIL: no music in the conversation")
                talk_bad = 1

        # back in SOLARSYS (prev BATTLE, 1), which took the result
        last = None
        while True:
            time.sleep(3)
            s = connect()
            r = state(s)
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
        bad = global_bad[0] + talk_bad

        # SOLARSYS flies on: a screenshot after a while
        time.sleep(5)
        s = connect()
        cmd(s, 'screenshot "%s" 2' % shot)
        cmd(s, "x")
        time.sleep(1)
        print("vicecamp: %s" % ("FAILED" if bad else "all checks passed"))
    finally:
        stop(vice)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
