#!/usr/bin/env python3
"""mkshots.py - the user manual's screenshots (usermanual/img/*.png),
taken from the game as built: the game's disks (uqm64.d81, uqm64s.d81)
in VICE (PAL, a 1581 with its true drive, the remote monitor on
CAMP_PORT, 6512 by default), driven over the monitor:

  - COMM's menus and conversations by its key script (comm_script, as
    the checks in tools/vicesave.py do), SuperMelee's by melee_script;
  - HYPER, STARMAP, SOLARSYS, ORBIT and LANDER by their input routines
    patched (in_joy, kb_scan made to answer "LDA #value, LDX #0, RTS"):
    the stick moved and the keys pressed as a player would;
  - saved games to start from: test_save's scenarios (hyperspace next to
    Sol, Sol's system) on a save disk made for the run;
  - the orbit and the starbase reached as tools/vicecamp.py does
    (SOLARSYS's main loop sent through a stub into orbit).

The loading runs in warp; each shot is taken at the C64's pace, a few
seconds after its screen is on.  The shots are VICE's (384 x 272, the
border included), doubled (nearest neighbour) if Pillow is there.  The
save disk editor's shot is tools/saveditui.js's (headless Chromium).

Each session is a VICE run of its own; a failed one is reported and the
others go on (the shot it would take is left as it was).

usage (from c64/, after make uqm64.d81 uqm64s.d81 test_save saveditui
deps; or make manual-shots):
    usermanual/tools/mkshots.py [SESSION ...]
sessions: title melee intro hyper solar starbase battle savedit
(none: all).  Set MKSHOTS_KEEP=1 to keep the raw shots' folder.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
C64 = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(C64, "tools"))
os.chdir(C64)
import vicecamp as vc                # noqa: E402  (the monitor's helpers)

OUT = os.path.join(C64, "usermanual", "img")
GAME, STORY = os.path.join(C64, "uqm64.d81"), os.path.join(C64, "uqm64s.d81")

IN_UP, IN_DOWN, IN_LEFT, IN_RIGHT, IN_FIRE = 0x01, 0x02, 0x04, 0x08, 0x10
IN_BACK = 0x20                      # (COMM's script: RUN/STOP)
K_NONE, K_RETURN, K_M, K_STOP = 0xFF, 1, 36, 63     # kb_scan's codes
K_SLASH = 55
SEARCH_KEYS = [10, 42, 41, 29, 10, 60, 20, 14, 39]  # "alpha cen"
MELEE, BATTLE, STARMAP, HYPER, SOLARSYS, ORBIT, COMM, LANDER, SLIDES = \
    range(9)
RES_SWITCH, RES_STATE, RES_GAME = vc.RES_SWITCH, vc.RES_STATE, vc.RES_GAME
(RS_NEXT, RS_PREV, RS_GAME_OK, RS_U, RS_BATTLE) = (
    vc.RS_NEXT, vc.RS_PREV, vc.RS_GAME_OK, vc.RS_U, vc.RS_BATTLE)
LBL = {p: n + ".lbl" for p, n in ((HYPER, "hyper"), (STARMAP, "starmap"),
                                  (SOLARSYS, "solarsys"), (ORBIT, "orbit"),
                                  (LANDER, "lander"), (COMM, "comm"),
                                  (BATTLE, "battlec"), (SLIDES, "slides"),
                                  (MELEE, "melee_u"))}


(UG_N_EVENTS, UG_EVENTS, UG_N_ENC, UG_HYPER_CHECKS) = vc.offsets(
    ["uqm_game.n_events", "uqm_game.events", "uqm_game.n_enc",
     "uqm_game.hyper_checks"])
EV_SIZE = 5                         # ev64 (day, month, year, func)
HYPERSPACE_ENCOUNTER_EVENT = 2


class Failed(Exception):
    pass


def log(msg):
    print("mkshots: " + msg, flush=True)


# --- the session: VICE and its monitor ----------------------------------

class Session:
    def __init__(self, name, tmp):
        self.name, self.tmp = name, tmp
        self.game = os.path.join(tmp, "game.d81")
        shutil.copyfile(GAME, self.game)
        self.script_at = 0              # COMM's keys given in this COMM
        self.vice = None
        self.s = None

    def start(self, disk=None):
        vc._sock.clear()                # (a new VICE: a new connection)
        self.vice = subprocess.Popen(
            ["x64sc", "-pal", "-default", "-warp", "+sound",
             "-drive8type", "1581", "-remotemonitor",
             "-remotemonitoraddress", "ip4://127.0.0.1:%d" % vc.PORT,
             "-autostart", disk or self.game],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.s = vc.connect()
        self.t0 = time.time()

    def stop(self):
        if self.vice:
            self.vice.terminate()
            try:
                self.vice.wait(5)
            except subprocess.TimeoutExpired:
                self.vice.kill()
        vc._sock.clear()

    # the monitor: s is stopped after each of these, go() runs it on
    def go(self):
        vc.cmd(self.s, "x")

    def look(self):
        """stopped, the state read (None while it reads wrong)"""
        self.s = vc.connect()
        r = vc.state(self.s)            # (from the RAM, under the ROMs)
        return r if len(r) == 96 and r[0] == 0x55 else None

    def pc(self):
        m = re.search(r"\.;([0-9a-f]{4})", vc.cmd(self.s, "r"))
        return int(m.group(1), 16) if m else -1

    def warp(self, on):
        vc.cmd(self.s, "warp %s" % ("on" if on else "off"))

    def run(self, seconds, warp=False):
        """the C64 on for seconds (at its pace unless warp), then stopped"""
        self.warp(warp)
        self.go()
        time.sleep(seconds)
        self.look()

    def wait(self, what, pred, limit=180, poll=0.5):
        """the C64 on (in warp) until pred(state) holds; then stopped"""
        self.warp(True)
        t = time.time()
        while time.time() - t < limit:
            self.go()
            time.sleep(poll)
            r = self.look()
            if r and pred(r):
                return r
        raise Failed("%s: not reached in %d s" % (what, limit))

    def wait_prog(self, prg, limit=180, settle=2.0):
        """program prg running, its screen on (the loader blanks it),
        then settle seconds more in warp: stopped"""
        def on(r):
            return r[RS_NEXT] == prg and self.pc() < 0xB180 and \
                vc.mem(self.s, 0xD011, 1)[0] & 0x10
        self.wait("program %d" % prg, on, limit)
        if settle:
            self.run(settle, warp=True)
        r = self.look()
        if not r or r[RS_NEXT] != prg:
            raise Failed("program %d left at once (%s, pc %04x)" % (
                prg, "next %d prev %d" % (r[RS_NEXT], r[RS_PREV]) if r
                else "no state", self.pc()))
        if prg == COMM:
            self.script_at = 0

    def shot(self, name, seconds=3.0):
        """name.png after seconds at the C64's pace"""
        if seconds:
            self.run(seconds)
        raw = os.path.join(self.tmp, name + ".png")
        vc.cmd(self.s, 'screenshot "%s" 2' % raw)
        for _ in range(20):
            if os.path.exists(raw) and os.path.getsize(raw):
                break
            time.sleep(0.25)
        save_shot(raw, os.path.join(OUT, name + ".png"))
        log("%s: %s.png" % (self.name, name))

    def attach(self, d81):
        vc.cmd(self.s, 'attach "%s" 8' % d81)

    # COMM's screens and keys
    def rows(self):
        return vc.screen_rows(vc.mem(self.s, 0xC000, 1000))

    def wait_text(self, text, limit=180):
        """COMM's text screen with a row that has text: stopped"""
        def has(r):
            return r[RS_NEXT] in (COMM, SLIDES) and any(
                text in ln for ln in self.rows() + vc.screen_rows(
                    vc.mem(self.s, 0xC400, 1000)))
        return self.wait("the screen with %r" % text, has, limit)

    def keys(self, keys):
        """COMM's keys (its comm_script, read on from the last given)"""
        a = vc.label(LBL[COMM], "_comm_script")
        vc.poke(self.s, a + self.script_at, list(keys) + [0])
        self.script_at += len(keys)

    def key(self, k, then=1.0):
        """one key to COMM, then a second (warp) for it to act"""
        self.keys([k])
        self.run(then, warp=True)

    # the other programs: their input routines patched
    def stick(self, prg, joy=0, key=K_NONE):
        lbl = LBL[prg]
        vc.poke(self.s, vc.label(lbl, "_in_joy"), [0xA9, joy, 0xA2, 0, 0x60])
        try:
            kb = vc.label(lbl, "_kb_scan")
        except SystemExit:
            kb = None
        if kb:
            vc.poke(self.s, kb, [0xA9, key, 0xA2, 0, 0x60])

    def press(self, prg, joy=0, key=K_NONE, hold=0.3, gap=0.4):
        """the stick (or a key) held, then let go"""
        self.stick(prg, joy, key)
        self.run(hold)
        if os.environ.get("MKSHOTS_DEBUG"):
            log("press %02x %02x: pc %04x, next %d, in_joy %s" % (
                joy, key, self.pc(), (self.look() or [0] * 96)[RS_NEXT],
                vc.mem(self.s, vc.label(LBL[prg], "_in_joy"), 5)))
        self.stick(prg)
        self.run(gap)

    def caught(self, orig, prg, limit=120, settle=2.0):
        """the switch to prg (res_switch trapped before: orig, its bytes)
        caught, res_switch made itself again, then prg's screen on"""
        self.wait("the switch to program %d" % prg, lambda r: self.pc() in
                  (RES_SWITCH, RES_SWITCH + 1, RES_SWITCH + 2), limit)
        r = self.look()
        if r[RS_NEXT] != prg:
            raise Failed("a switch to %d, not %d" % (r[RS_NEXT], prg))
        vc.poke(self.s, RES_SWITCH, orig)
        self.wait_prog(prg, settle=settle)

    def trap(self):
        """res_switch a loop: the next switch waits there"""
        orig = vc.mem(self.s, RES_SWITCH, 3)
        vc.poke(self.s, RES_SWITCH,
                [0x4C, RES_SWITCH & 255, RES_SWITCH >> 8])
        return orig


def peace(ss):
    """no hyperspace encounters (as tools/viceslice.py): the event that
    makes them out of the queue, the encounters gone"""
    g = RES_GAME
    n = vc.mem(ss.s, g + UG_N_EVENTS, 1)[0]
    ev = vc.mem(ss.s, g + UG_EVENTS, n * EV_SIZE)
    keep = [ev[i:i + EV_SIZE] for i in range(0, len(ev), EV_SIZE)
            if ev[i + 4] != HYPERSPACE_ENCOUNTER_EVENT]
    vc.poke(ss.s, g + UG_EVENTS, sum(keep, []) or [0])
    vc.poke(ss.s, g + UG_N_EVENTS, [len(keep)])
    vc.poke(ss.s, g + UG_N_ENC, [0])
    vc.poke(ss.s, g + UG_HYPER_CHECKS, [0])


def texts(ss):
    """the rows of both text screens ($C000, $C400)"""
    return vc.screen_rows(vc.mem(ss.s, 0xC000, 1000)) + \
        vc.screen_rows(vc.mem(ss.s, 0xC400, 1000))


def save_shot(raw, out):
    try:
        from PIL import Image
        im = Image.open(raw)
        im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        im.save(out, optimize=True)
    except ImportError:
        shutil.copyfile(raw, out)


def save_disk(tmp, scenario):
    """a save disk with test_save's scenario in slot 0"""
    s0, ix = os.path.join(tmp, "s0.prg"), os.path.join(tmp, "ix.prg")
    subprocess.run(["./test_save", "-w", scenario, s0, ix], check=True,
                   stdout=subprocess.DEVNULL)
    img = os.path.join(tmp, "saves_%s.d81" % scenario)
    subprocess.run(["c1541", "-format", "uqm64 saves,sv", "d81", img,
                    "-write", s0, "uqmsave.0", "-write", ix, "uqmsaves"],
                   check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return img


def load_game(ss, saves, shots=False):
    """from the title: Load Game from the save disk (slot 0), the game's
    disk back: the program it was saved in starting (stopped there)"""
    ss.wait_text("Load Game")
    ss.key(IN_DOWN)
    ss.key(IN_FIRE)
    ss.wait_text("Insert the save disk")
    if shots:
        ss.shot("insert_save")
    ss.attach(saves)
    ss.run(1)
    ss.key(IN_FIRE)
    ss.wait_text("Load Game")
    if shots:
        ss.shot("load_game")
    ss.key(IN_FIRE)
    ss.wait_text("Insert disk 1")
    ss.attach(ss.game)
    ss.run(1)
    orig = ss.trap()
    ss.keys([IN_FIRE])
    ss.wait("the switch", lambda r: ss.pc() in
            (RES_SWITCH, RES_SWITCH + 1, RES_SWITCH + 2), 120)
    peace(ss)
    vc.poke(ss.s, RES_SWITCH, orig)


# --- the sessions -------------------------------------------------------

def s_title(ss):
    """the title, its menu"""
    ss.start()
    ss.wait_text("Load Game")
    ss.shot("title")


def s_melee(ss):
    """SuperMelee from the title: disk 2 asked for, MELEE's menus, a
    battle (computer against computer)"""
    ss.start()
    ss.wait_text("Load Game")
    ss.key(IN_DOWN)
    ss.key(IN_DOWN)
    ss.key(IN_FIRE)
    ss.wait_text("disk 2")
    ss.shot("insert_disk2")
    ss.attach(STORY)
    ss.run(1)
    ss.keys([IN_FIRE])
    ss.wait_prog(MELEE, settle=3)
    ss.shot("melee_menu")
    # the computer against the computer (as tools/vicemelee.py): its
    # battle, once its ships are loaded
    vc.poke(ss.s, vc.label(LBL[MELEE], "_melee_script"),
            [IN_DOWN, IN_FIRE, IN_FIRE, 0])
    ss.wait("the battle", lambda r: r[RS_NEXT] == BATTLE, 120)

    def fighting(r):
        rows = texts(ss)
        return r[RS_NEXT] == BATTLE and ss.pc() < 0xB180 and not any(
            "loading" in ln.lower() or "ready" in ln.lower() for ln in rows)
    ss.wait("the battle's ships", fighting, 120)
    ss.shot("melee_battle", 4)


def s_intro(ss):
    """a new game: the story disk asked for, the intro's first picture"""
    ss.start()
    ss.wait_text("Load Game")
    ss.key(IN_FIRE)
    ss.wait_text("story disk")
    ss.attach(STORY)
    ss.run(1)
    sl = vc.label(LBL[SLIDES], "_sl_script")
    vc.poke(ss.s, sl, [IN_FIRE, 0])
    split = vc.label(LBL[SLIDES], "_sl_split")
    # (a picture: its split on, its bitmap drawn, as tools/viceslides.py
    # looks; then its subtitle)
    ss.wait("the intro's picture",
            lambda r: r[RS_NEXT] == SLIDES and vc.mem(ss.s, split, 1)[0]
            and any(vc.mem(ss.s, 0xE000 + 320 * 10, 64)), 120)
    ss.shot("intro", 3)


def s_hyper(ss):
    """hyperspace (a saved game next to Sol), the star map, the ship's
    menu and its screens"""
    saves = save_disk(ss.tmp, "hyper")
    ss.start()
    load_game(ss, saves, shots=True)
    ss.wait_prog(HYPER)
    ss.stick(HYPER)
    ss.shot("hyperspace", 4)
    # fire: the star map
    orig = ss.trap()
    ss.stick(HYPER, IN_FIRE)
    ss.caught(orig, STARMAP)
    ss.stick(STARMAP)
    ss.shot("starmap", 3)
    # /: the search by name; "alpha cen" typed (kb_scan's codes), kept
    ss.press(STARMAP, key=K_SLASH)
    for k in SEARCH_KEYS:
        ss.press(STARMAP, key=k, hold=0.1, gap=0.1)
    ss.shot("starmap_search", 1)
    ss.press(STARMAP, key=K_RETURN)
    # RUN/STOP: back; M: the ship's menu
    orig = ss.trap()
    ss.press(STARMAP, key=K_STOP)
    ss.caught(orig, HYPER)
    ss.stick(HYPER, key=K_M)
    ss.wait_text("Flagship")
    ss.script_at = 0                    # (a new COMM: its script anew)
    ss.shot("ship_menu", 1)
    for item, name in ((0, "devices"), (1, "cargo"), (2, "roster")):
        ss.key(IN_FIRE)
        ss.shot(name, 1)
        ss.key(IN_FIRE if name == "cargo" else IN_BACK)
        ss.wait_text("Flagship")
        ss.key(IN_DOWN)
    # Settings (down from Roster: Save, Load, Settings)
    ss.key(IN_DOWN)
    ss.key(IN_DOWN)
    ss.key(IN_FIRE)
    ss.wait_text("Settings")
    ss.shot("settings", 1)


def into_orbit(ss, planet, moon):
    """SOLARSYS flying (stopped): into the orbit of planet's world moon
    (0: the planet) as its main loop goes on (tools/vicecamp.py's stub)"""
    lbl = LBL[SOLARSYS]
    main_lo = vc.label(lbl, "_main")
    main_hi = vc.after(lbl, main_lo)
    ssr = vc.label(lbl, "_ssr_frame")
    ss_save, bm_off = vc.label(lbl, "_ss_save"), vc.label(lbl, "_bm_off")
    code = bytes(vc.mem(ss.s, main_lo, main_hi - main_lo))
    at = code.find(bytes([0x20, ssr & 255, ssr >> 8]))
    if at < 0:
        raise Failed("no call of ssr_frame in SOLARSYS's main")
    at += main_lo
    g = RES_GAME
    vc.poke(ss.s, RES_STATE + RS_U + vc.RB_FLAGS, [0])
    vc.poke(ss.s, RES_STATE + RS_BATTLE, [0])
    vc.poke(ss.s, RES_STATE + RS_NEXT, [ORBIT, SOLARSYS])
    ip_pl, in_or = g + vc.UG_IP_PLANET, g + vc.UG_IN_ORBIT
    vc.poke(ss.s, vc.STUB, [
        0x20, ss_save & 255, ss_save >> 8,
        0xA9, planet, 0x8D, ip_pl & 255, ip_pl >> 8,
        0xA9, moon + 1, 0x8D, in_or & 255, in_or >> 8,
        0x20, bm_off & 255, bm_off >> 8,
        0x4C, RES_SWITCH & 255, RES_SWITCH >> 8])
    vc.poke(ss.s, at, [0x20, vc.STUB & 255, vc.STUB >> 8])


def solar_start(ss):
    saves = save_disk(ss.tmp, "sol")
    ss.start()
    load_game(ss, saves)
    ss.wait_prog(SOLARSYS)
    ss.stick(SOLARSYS)


def s_solar(ss):
    """Sol's system (a saved game), Mercury's orbit, a scan, the landing
    spot, the lander on the surface"""
    solar_start(ss)
    ss.shot("solarsys", 4)
    # into Mercury's orbit
    into_orbit(ss, 1, 0)
    ss.wait_prog(ORBIT, settle=1)
    ss.stick(ORBIT)
    # the planet built and turning (its overlays: some seconds), its
    # music started: the scan menu
    busy = vc.label(LBL[ORBIT], "_mus_busy")
    ss.wait("ORBIT's menu", lambda r: r[RS_NEXT] == ORBIT and
            vc.mem(ss.s, busy, 1)[0], 120)
    ss.stick(ORBIT)
    ss.shot("orbit", 4)
    # (ORBIT's loop is slow while the planet turns: presses of a second)
    # Mineral: the scan, its sweep
    ss.press(ORBIT, IN_FIRE, hold=1, gap=0)
    ss.shot("scan", 3)
    ss.run(6, warp=True)
    # right to Land (Energy, Bio, Land), fire: the spot on the map
    for _ in range(3):
        ss.press(ORBIT, IN_RIGHT, hold=1, gap=1)
    ss.press(ORBIT, IN_FIRE, hold=1, gap=1)
    ss.shot("landing_spot", 2)
    orig = ss.trap()
    ss.press(ORBIT, IN_FIRE, hold=1, gap=0)
    # (its screen on as the lander comes down: no warp after it, the
    # world's dangers would take its crew)
    ss.caught(orig, LANDER, settle=0)
    ss.stick(LANDER)
    ss.shot("lander", 4)


def s_starbase(ss):
    """the starbase (Earth's moon) in Sol: its menu, the outfit, the
    shipyard"""
    solar_start(ss)
    g = RES_GAME
    a = g + vc.UG_STATE + (vc.STARBASE_AVAILABLE >> 3)
    vc.poke(ss.s, a, [vc.mem(ss.s, a, 1)[0] |
                      1 << (vc.STARBASE_AVAILABLE & 7)])
    into_orbit(ss, 3, 1)
    sb = vc.label(LBL[COMM], "_sb_scr")
    ss.wait("the starbase's menu", lambda r: r[RS_NEXT] == COMM and
            vc.mem(ss.s, sb, 1)[0] == 1, 240)
    ss.script_at = 0
    ss.shot("starbase", 3)
    ss.key(IN_DOWN)
    ss.key(IN_FIRE)
    ss.wait("the outfit", lambda r: vc.mem(ss.s, sb, 1)[0] == 2, 60)
    ss.shot("outfit", 2)
    ss.key(IN_BACK)
    ss.wait("the starbase's menu", lambda r: vc.mem(ss.s, sb, 1)[0] == 1, 60)
    ss.key(IN_DOWN)
    ss.key(IN_FIRE)
    ss.wait("the shipyard", lambda r: vc.mem(ss.s, sb, 1)[0] == 3, 60)
    ss.shot("shipyard", 2)


def s_battle(ss):
    """an encounter in Sol's system (three Ilwrath, as tools/vicecamp.py
    makes it, but the player's): the encounter, the conversation, the
    battle"""
    solar_start(ss)
    lbl = LBL[SOLARSYS]
    main_lo = vc.label(lbl, "_main")
    main_hi = vc.after(lbl, main_lo)
    ssr = vc.label(lbl, "_ssr_frame")
    ss_keep, bm_off = vc.label(lbl, "_ss_keep"), vc.label(lbl, "_bm_off")
    code = bytes(vc.mem(ss.s, main_lo, main_hi - main_lo))
    at = main_lo + code.find(bytes([0x20, ssr & 255, ssr >> 8]))
    n = 3
    camp = [n, 0] + [vc.ILWRATH] * n + [0] * (14 - n) + [0] * 14 \
        + [5, 6, 7] + [0] * (14 - n) + [SOLARSYS, 0, 0xEE, 0xEE]
    vc.poke(ss.s, RES_STATE + RS_U, camp)
    vc.poke(ss.s, RES_GAME + vc.UG_COMM, [0xFF])        # COMM_SHIPS
    vc.poke(ss.s, RES_STATE + RS_BATTLE, [0])
    vc.poke(ss.s, RES_STATE + RS_NEXT, [COMM, SOLARSYS])
    vc.poke(ss.s, vc.STUB, [0x20, ss_keep & 255, ss_keep >> 8,
                            0x20, bm_off & 255, bm_off >> 8,
                            0x4C, RES_SWITCH & 255, RES_SWITCH >> 8])
    vc.poke(ss.s, at, [0x20, vc.STUB & 255, vc.STUB >> 8])
    ss.wait_text("You have encountered", 240)
    ss.script_at = 0
    ss.shot("encounter", 2)
    # (the encounter's choice reads its keys twice a press: the stick
    # patched, not the script)
    ss.press(COMM, IN_FIRE, hold=0.5, gap=1)     # Converse
    # the conversation: fire on (more, a reply) until replies are shown
    split = vc.label(LBL[COMM], "_comm_split")
    shot = False
    for _ in range(40):
        ss.run(3)
        r = ss.look()
        if not r or r[RS_NEXT] != COMM:
            break
        rows = ss.rows()
        if not shot and vc.mem(ss.s, split, 1)[0] and \
                sum(1 for ln in rows[14:20] if ln.strip()) >= 2:
            ss.shot("conversation", 0)
            shot = True
        ss.press(COMM, IN_FIRE, hold=0.5, gap=0)
    ss.wait_prog(BATTLE, settle=1, limit=240)
    ss.shot("battle_pick", 2)
    # the first ship (fire), its "READY - PRESS FIRE" once loaded, fire
    ss.press(BATTLE, IN_FIRE, hold=0.5, gap=0.5)
    ss.wait("the battle's READY", lambda r: r[RS_NEXT] == BATTLE and
            any("ready" in ln.lower() for ln in texts(ss)), 120)
    ss.press(BATTLE, IN_FIRE, hold=0.5, gap=0.5)
    ss.wait("the battle", lambda r: r[RS_NEXT] == BATTLE and
            ss.pc() < 0xB180 and not any(
                "ready" in ln.lower() or "loading" in ln.lower()
                for ln in texts(ss)), 120)
    ss.shot("battle", 4)


def s_savedit(ss):
    """the save disk editor (savedit/index.html) in headless Chromium"""
    raw = os.path.join(ss.tmp, "savedit.png")
    subprocess.run(["node", "tools/saveditui.js",
                    os.path.join(ss.tmp, "ui.d81"), raw, "0,1"],
                   check=True, stdout=subprocess.DEVNULL)
    out = os.path.join(OUT, "savedit.png")
    try:                                # (the top: the disk, the slots,
        from PIL import Image           # a slot's first fields)
        im = Image.open(raw)
        im.crop((0, 0, im.width, min(im.height, 1290))).save(
            out, optimize=True)
    except ImportError:
        shutil.copyfile(raw, out)
    log("savedit: savedit.png")


SESSIONS = [("title", s_title), ("melee", s_melee), ("intro", s_intro),
            ("hyper", s_hyper), ("solar", s_solar),
            ("starbase", s_starbase), ("battle", s_battle),
            ("savedit", s_savedit)]


def main():
    want = sys.argv[1:] or [n for n, _ in SESSIONS]
    unknown = set(want) - {n for n, _ in SESSIONS}
    if unknown:
        sys.exit("mkshots: no session %s" % ", ".join(sorted(unknown)))
    for f in (GAME, STORY, "test_save"):
        if not os.path.exists(f):
            sys.exit("mkshots: %s missing: make uqm64.d81 uqm64s.d81 "
                     "test_save" % f)
    os.makedirs(OUT, exist_ok=True)
    failed = []
    for name, fn in SESSIONS:
        if name not in want:
            continue
        tmp = tempfile.mkdtemp(prefix="mkshots_")
        ss = Session(name, tmp)
        t = time.time()
        try:
            fn(ss)
            log("%s: done in %d s" % (name, time.time() - t))
        except (Failed, subprocess.CalledProcessError) as e:
            log("%s: FAILED: %s" % (name, e))
            failed.append(name)
            try:
                if ss.s:
                    f = os.path.join(tmp, "FAILED.png")
                    vc.cmd(ss.s, 'screenshot "%s" 2' % f)
                    log("%s: the screen as it failed: %s" % (name, f))
                    os.environ["MKSHOTS_KEEP"] = "1"
            except Exception:
                pass
        finally:
            ss.stop()
            if os.environ.get("MKSHOTS_KEEP"):
                log("%s: raw shots in %s" % (name, tmp))
            else:
                shutil.rmtree(tmp, ignore_errors=True)
    if failed:
        log("failed: %s" % " ".join(failed))
        return 1
    log("all shots taken (%s)" % OUT)
    return 0


if __name__ == "__main__":
    sys.exit(main())
