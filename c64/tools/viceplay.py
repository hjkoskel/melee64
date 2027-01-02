#!/usr/bin/env python3
"""viceplay.py - a playthrough on the C64 (make vice-play, C64FULLUQMPORT.md
Phase 9's exit and section 9's vice-play): the release disks (uqm64.d81,
uqm64s.d81) and a blank save disk in one VICE (PAL, warp, a 1581 with its
true drive), from the title to the end's title, the game carried from
each step to the next (no saved game made on the host).

The game's own code plays each step; the input is a player's: the
joystick (each program's in_joy made to answer a byte poked into it),
COMM's keys (comm_script), a key (kb_scan made to answer it).  The debug
jumps (allowed by Phase 9 for speed) are the flights: SOLARSYS is taken
into a world's orbit as its flight would arrive (ss_save, ip_planet,
in_orbit: tools/vicecamp.py's stub), out of the system as at its edge,
and the lander is put on the nodes it is to take.  The battles are
flown by the computer on both sides (RBF_AUTO), the flagship's crew
kept up.

  1. the title: New Game; the intro (SLIDES): the story disk asked for
     and put in, the game's disk again; HYPER makes the game, SOLARSYS
     in Sol;
  2. the starbase (Earth's moon 1): the commander, the first visit
     (STARBASE_VISITED): "ok, I will get radioactives";
  3. Mercury: the lander takes its mineral nodes (radioactives aboard);
  4. the starbase: the radioactives given (RADIOACTIVES_PROVIDED), who
     we are, the Moon base (WILL_DESTROY_BASE);
  5. the Moon: the lander takes the base's node (MOONBASE_DESTROYED,
     MOONBASE_ON_SHIP), the lander's report (COMM);
  6. the starbase: the base was abandoned: the Ilwrath come
     (PROBE_ILWRATH_ENCOUNTER): their conversation, the battle, the
     commander again: the alliance named (STARBASE_AVAILABLE), the
     starbase's menu, left;
  7. Pluto: the lander takes its energy node (FOUND_PLUTO_SPATHI);
     Fwiffo: "join us" (a Spathi escort);
  8. SOLARSYS's ship's menu (fire): Save Game, slot 0, on the save
     disk; out of Sol (its edge): HYPER; its menu (M): Load Game, slot
     0: SOLARSYS again, the game as it was saved;
  9. the end (a debug jump: the story between, checked on the host):
     the Sa-Matra's system and CHMMR_BOMB_STATE 3 put in the game,
     COMM at the Sa-Matra, the battle (its generators destroyed, the
     flagship put in the gate), won: ORBIT, the ending's slides (the
     story disk), COMM's outtakes and credits, the game's disk, the
     title.

usage: tools/viceplay.py GAME_D81 STORY_D81 [SHOT_PREFIX]   (run from c64/)
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc                # noqa: E402
import vicesave as vs                # noqa: E402

RES_STATE, RES_GAME, RES_SWITCH = vc.RES_STATE, vc.RES_GAME, vc.RES_SWITCH
SV_GAME = vs.SV_GAME
P_BATTLE, P_HYPER, P_SOLARSYS, P_ORBIT, P_COMM, P_LANDER, P_SLIDES = \
    1, 3, 4, 5, 6, 7, 8
PNAME = {0: "MELEE", 1: "BATTLE", 2: "STARMAP", 3: "HYPER", 4: "SOLARSYS",
         5: "ORBIT", 6: "COMM", 7: "LANDER", 8: "SLIDES"}
IN_UP, IN_DOWN, IN_LEFT, IN_RIGHT, IN_FIRE, IN_BACK = \
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20
K_RETURN, K_M = 1, 36
ORBR_LAND, ORBR_LEAVE = 3, 4
RBF_AUTO = 2
COMM_SHIPS, COMM_ENDING = 0xFF, 0xFB
IN_LAST_BATTLE, WON_LAST_BATTLE = 1, 5
END_INTERPLANETARY = 0x0800        # (gstate64.h: checked below)
COMM_SLOT = 0x7380
RECORD = vc.RECORD                  # (tools/vicerec.py: make vice-record)
LIMIT = int(os.environ.get("PLAY_LIMIT", "1500" if RECORD else "300"))
# a recording: how long COMM's full pages and choices stay, to be read
READ = float(os.environ.get("PLAY_READ", "2.5" if RECORD else "0"))
ENERGY_SCAN, MINERAL_SCAN = 1, 0
SPATHI_SHIP = 6                     # data/fleet64.h

bad = []
log = []                            # (seconds, what): the steps' times
T0 = [time.time()]


def say(t):
    print("viceplay: %6.1f s: %s" % (time.time() - T0[0], t))
    sys.stdout.flush()


def check(ok, what):
    if not ok:
        say("FAIL: %s" % what)
        bad.append(what)
    return ok


def need(ok, what):
    """a check the rest cannot go on without"""
    if not check(ok, what):
        raise SystemExit("viceplay: stopped: %s" % what)


# --- the layouts (compiled by cc65, not copied) -----------------------------

def coffsets(includes, fields):
    """cc65's offsetof ("struct.field") or sizeof ("sizeof T") with these
    headers"""
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "off.c")
        with open(c, "w") as f:
            f.write("#include <stddef.h>\n")
            for h in includes:
                f.write('#include "%s"\n' % h)
            f.write("const unsigned o[] = {\n")
            for fl in fields:
                if fl.startswith("sizeof "):
                    f.write("sizeof (%s),\n" % fl[7:])
                elif fl.startswith("#"):
                    f.write("%s,\n" % fl[1:])
                else:
                    t, m = fl.split(".")
                    f.write("offsetof (%s, %s),\n" % (t, m))
            f.write("0 };\n")
        subprocess.run(["cc65", "-t", "c64", "-I.", "-o",
                        os.path.join(d, "off.s"), c], check=True)
        words = re.findall(r"\.word\s+\$([0-9A-Fa-f]+)",
                           open(os.path.join(d, "off.s")).read())
    return [int(w, 16) for w in words[:len(fields)]]


GH = ["game/gstate64.h", "game/res64.h", "data/plan64.h"]
UGF = ["state", "activity", "crew_enlisted", "fuel", "cur_star", "ip_planet",
       "in_orbit", "star", "star_index", "star_rainbow", "star_pre",
       "star_name", "n_escorts", "escort_race", "escort_crew", "res_units",
       "landers", "elements", "element_mass", "comm", "day_index",
       "month_index", "year_index", "captain_name", "ship_name"]
UG = dict(zip(UGF, coffsets(GH, ["uqm_game." + f for f in UGF])))
(SZ_STAR64, END_IP, RS_SWITCHES, RS_FAST) = coffsets(
    GH, ["sizeof star64", "#END_INTERPLANETARY", "res_state.switches",
         "res_state.fast"])
LH = ["game/lander64.h"]
LNDF = ["lnd_state.phase", "lnd_state.x", "lnd_state.y", "lnd_state.crew",
        "lnd_state.element_level", "lnd_state.max_element_level",
        "lnd_state.node_gone", "lnd_state.rep_n", "lnd_world.n_nodes",
        "lnd_world.node", "sizeof lnd_node", "sizeof lnd_state"]
(L_PHASE, L_X, L_Y, L_CREW, L_ELEV, L_MAXEL, L_GONE, L_REPN, W_N, W_NODE,
 SZ_NODE, SZ_LND) = coffsets(LH, LNDF)
LP_PLAY = 1
(RB_N, RB_RACE, RB_CREW) = vc.offsets(
    ["res_battle.n", "res_battle.race", "res_battle.crew"])


def state_bits():
    """data/state64.h: {name: (first bit, last bit)}"""
    out, first = {}, {}
    for line in open("data/state64.h"):
        m = re.match(r"#define (END_)?(\w+)\s+(\d+)", line)
        if m:
            if m.group(1):
                out[m.group(2)] = (first[m.group(2)], int(m.group(3)))
            else:
                first[m.group(2)] = int(m.group(3))
    return out


BITS = state_bits()


def flag(g, name):
    """a game state's value in the game's bytes g"""
    a, b = BITS[name]
    st = g[UG["state"]:]
    return sum(((st[i >> 3] >> (i & 7)) & 1) << (i - a)
               for i in range(a, b + 1))


def set_flag(s, name, v):
    a, b = BITS[name]
    for i in range(a, b + 1):
        at = RES_GAME + UG["state"] + (i >> 3)
        old = vc.mem(s, at, 1)[0]
        bit = 1 << (i & 7)
        vc.poke(s, at, [old | bit if (v >> (i - a)) & 1 else old & ~bit])


def enum_names(race):
    """a script's phrases (commsrc/<race>/strings.h): {value: name}"""
    src = open(os.path.join("commsrc", race, "strings.h")).read()
    body = re.search(r"enum\s*\{(.*?)\}", src, re.S).group(1)
    body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body, flags=re.S)
    out, v = {}, 0
    for item in body.split(","):
        item = item.strip()
        if not item:
            continue
        if "=" in item:
            n, e = item.split("=")
            item, v = n.strip(), int(e.strip(), 0)
        out[v] = item
        v += 1
    return out


def overlay_races():
    """each script's overlay by its first word (init_<race>_comm):
    {word: race}"""
    names = sorted(d for d in os.listdir("commsrc")
                   if os.path.isdir(os.path.join("commsrc", d))
                   and d != "stamp")
    out = {}
    for i, n in enumerate(names):
        b = open("commovl/obj/s%02d.bin" % i, "rb").read()
        out[b[0] | b[1] << 8] = n
    return out


OVL_RACE = overlay_races()


# --- the C64 ------------------------------------------------------------------

def lbl(prg, name):
    return vc.label(prg + ".lbl", name)


def game(s):
    vc.cmd(s, "bank ram")
    g = vc.mem(s, RES_GAME, SV_GAME)
    vc.cmd(s, "bank cpu")
    return g


def gword(g, f, n=2):
    return sum(g[UG[f] + i] << (8 * i) for i in range(n))


def running(s, prg):
    """prg's code running (not the switch, the loader)"""
    r = vs.state(s)
    return r and r[vc.RS_NEXT] == prg and vs.pc(s) < 0xB200


def flies(s, prg, tries=6):
    """prg running, by one of a few samples (its code under the KERNAL,
    its IRQ's music, may hold the PC at one): the monitor left stopped"""
    for _ in range(tries):
        if running(s, prg):
            return s
        s = run(0.5)
    return None


def wait_prog(prg, limit=LIMIT, what=None):
    """prg running: the monitor left stopped"""
    t0 = time.time()
    last = None
    while time.time() - t0 < limit:
        time.sleep(0.3)
        s = vc.connect()
        r = vs.state(s)
        now = (r[vc.RS_NEXT], r[vc.RS_PREV]) if r else None
        if now != last and now:
            log.append((time.time() - T0[0], "%s from %s" % (
                PNAME.get(now[0], now[0]), PNAME.get(now[1], now[1]))))
            last = now
        if r and r[vc.RS_NEXT] == prg and vs.pc(s) < 0xB200:
            return s
        vc.cmd(s, "x")
    diag(vc.connect())
    need(False, what or "no %s" % PNAME[prg])


def word(b, at):
    return b[at] | b[at + 1] << 8


def settle(prg, limit=LIMIT):
    """prg running, COMM's messages on the way read (a report, a drone's
    warning): the monitor left stopped"""
    t0 = time.time()
    while time.time() - t0 < limit:
        s = vc.connect()
        r = vs.state(s)
        if r and r[vc.RS_NEXT] == prg and vs.pc(s) < 0xB200:
            return s
        if prg != P_COMM and r and r[vc.RS_NEXT] == P_COMM \
                and vs.pc(s) < 0xB200:
            w = [ln.strip() for ln in rows_c000(s) if ln.strip()]
            say("COMM on the way: %s" % " / ".join(w[:3]))
            vc.cmd(s, "x")
            converse(ON_WAY, lambda r, s: r[vc.RS_NEXT] != P_COMM)
            continue
        vc.cmd(s, "x")
        time.sleep(0.3)
    diag(vc.connect())
    need(False, "no %s" % PNAME[prg])


def diag(s):
    """what the C64 does (a failure's report)"""
    r = vs.state(s)
    g = game(s)
    say("diag: next %s prev %s, pc %04x, comm %02x, camp n %d race %d, "
        "activity %04x" % (PNAME.get(r[vc.RS_NEXT]), PNAME.get(
            r[vc.RS_PREV]), vs.pc(s), g[UG["comm"]], r[vc.RS_U + RB_N],
            r[vc.RS_U + RB_RACE], gword(g, "activity")))
    for ln in rows_c000(s):
        if ln.strip():
            print("    | " + ln)
    shot(s, "diag")


def shot(s, name):
    vc.cmd(s, 'screenshot "%s_%s.png" 2' % (SHOT[0], name))


def run(t):
    """the C64 on for t s"""
    s = vc.connect()
    vc.cmd(s, "x")
    time.sleep(t)
    return vc.connect()


# --- the input ---------------------------------------------------------------

def patch(s, a, v):
    """a routine at a made to answer v (lda #v, ldx #0, rts): its
    operand only once it is that; else the whole, with the CPU out of
    the routine (stopped in it, it would go on in the middle of an
    instruction)"""
    if vc.mem(s, a, 5) == [0xA9, vc.mem(s, a + 1, 1)[0], 0xA2, 0x00, 0x60]:
        vc.poke(s, a + 1, [v])
        return s
    for _ in range(100):
        if not in_routine(s, a, 32):
            vc.poke(s, a, [0xA9, v, 0xA2, 0x00, 0x60])
            return s
        vc.cmd(s, "x")
        time.sleep(0.03)
        s = vc.connect()
    need(False, "the CPU never out of the routine at %04x" % a)


def in_routine(s, a, n):
    """the CPU in a..a+n, or in a call made from there (a return address
    into it on the stack: in_joy's first instruction is jsr pusha, which
    would return into the patch's middle)"""
    m = re.search(r"\.;([0-9a-f]{4}) ([0-9a-f]{2}) ([0-9a-f]{2}) "
                  r"([0-9a-f]{2}) ([0-9a-f]{2})", vc.cmd(s, "r"))
    if not m:
        return True
    pc, sp = int(m.group(1), 16), int(m.group(5), 16)
    if a <= pc < a + n:
        return True
    st = vc.mem(s, 0x0100 + sp + 1, 0xFF - sp) if sp < 0xFF else []
    return any(a <= (st[i] | st[i + 1] << 8) + 1 < a + n
               for i in range(len(st) - 1))


def joy(s, prg, v):
    """prg's in_joy answers v"""
    return patch(s, lbl(prg, "_in_joy"), v)


def press(prg, v, hold=0.25, gap=0.35):
    """the joystick v held a moment, then let go"""
    s = joy(vc.connect(), prg, v)
    s = run(hold)
    joy(s, prg, 0)
    return run(gap)


def key(s, prg, k):
    """prg's kb_scan answers k (0xFF: none, as it was: its code back)"""
    return patch(s, lbl(prg, "_kb_scan"), k)


CS = vc.label("comm.lbl", "_comm_script")
CS_I = CS + 24                      # (script_i, script_up: after it)


def slides_end():
    """SLIDES' RAM's end (its BSS, slides.map)"""
    for ln in open("slides.map"):
        m = re.match(r"BSS\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s", ln)
        if m:
            return int(m.group(2), 16)
    return 0xFFFF


def comm_keys(s, keys):
    """COMM's keys, from the first (its read index set back)"""
    vc.poke(s, CS, list(keys) + [0])
    vc.poke(s, CS_I, [0, 0])


def comm_window_more(s):
    """the alien's window full, waiting for fire ('>' in its corner); not
    on the starbase's screens (sbovl64.c sb_scr: their colours at $C000
    may read as '>')"""
    if vc.mem(s, lbl("comm", "_sb_scr"), 1)[0]:
        return False
    bot = 19 if vc.mem(s, lbl("comm", "_comm_split"), 1) == [1] else 15
    return vc.mem(s, 0xC000 + bot * 40 + 39, 1)[0] & 0x7F == 0x3E


def rows_c000(s):
    return vc.screen_rows(vc.mem(s, 0xC000, 1000))


# --- COMM: a conversation played -------------------------------------------

missed = [0]                        # (choices found by their screen)
ALL_PICKS = []                      # (race, response): every choice
ON_WAY = []                         # the prefs of COMM's on the way


def read_wait(s):
    """(a recording) 1 while a page or a choice waits its READ seconds
    to be read (it is the one the screen shows): the emulation let go on
    """
    scr = bytes(vc.mem(s, 0xC000, 1000))
    now = time.time()
    if read_wait.scr != scr:
        read_wait.scr, read_wait.t = scr, now
    if now - read_wait.t < READ:
        vc.cmd(s, "x")
        return 1
    read_wait.scr = None
    return 0


read_wait.scr = None
read_wait.t = 0.0


def converse(prefs, done, limit=LIMIT, on_choice=None, idle=None):
    """COMM's conversations until done(state, game) (the monitor left
    stopped then): at each choice, the first of prefs on offer (a
    script's phrase names), else a goodbye, else the first not chosen
    before, else the first; fire for each full window.  Returns the
    responses chosen, (race, name) each"""
    choose = lbl("comm", "_comm_choose")
    n_resp = lbl("comm", "_comm_n_resp")
    refs = lbl("comm", "_comm_resp_ref")
    picked = []
    last = [time.time()]
    s = vc.connect()
    vc.cmd(s, "break exec %04x" % choose)
    t0 = time.time()
    try:
        while time.time() - t0 < limit:
            time.sleep(0.2)
            s = vc.connect()
            r = vs.state(s)
            if r and done(r, s):
                return picked
            if not r or r[vc.RS_NEXT] != P_COMM or vs.pc(s) >= 0xB200:
                vc.cmd(s, "x")
                continue
            at = vs.pc(s) == choose
            if not at and time.time() - last[0] > 0.8 \
                    and vc.mem(s, n_resp, 1)[0]:
                # (the list up, its first marked: in comm_choose's loop,
                # its breakpoint missed)
                bot = 19 if vc.mem(s, lbl("comm", "_comm_split"),
                                   1) == [1] else 15
                scr = vc.mem(s, 0xC000 + (bot + 1) * 40,
                             (24 - bot) * 40)
                if any(scr[y * 40 + 1] & 0x7F == 0x3E
                       for y in range(24 - bot)):
                    at = True
                    missed[0] += 1
            if at:
                if READ:                # (a recording: the choices read)
                    vc.cmd(s, "x")
                    time.sleep(READ)
                last[0] = time.time()
                n = vc.mem(s, n_resp, 1)[0]
                rr = vc.mem(s, refs, 2 * n)
                w = vc.mem(s, COMM_SLOT, 2)
                race = OVL_RACE.get(w[0] | w[1] << 8, "?")
                names = enum_names(race) if race != "?" else {}
                offer = [names.get(rr[2 * i] | rr[2 * i + 1] << 8, "?")
                         for i in range(n)]
                k = None
                for p in prefs:
                    if p in offer:
                        k = offer.index(p)
                        break
                if k is None:
                    byes = [i for i, o in enumerate(offer)
                            if re.search(r"bye|goodbye|leave", o)]
                    fresh = [i for i, o in enumerate(offer)
                             if (race, o) not in picked]
                    k = byes[0] if byes else fresh[0] if fresh else 0
                picked.append((race, offer[k]))
                ALL_PICKS.append((race, offer[k]))
                say("  %s: %s  [%s]" % (race, offer[k], " ".join(offer)))
                if on_choice:
                    on_choice(s, race, offer[k])
                comm_keys(s, [IN_DOWN] * k + [IN_FIRE])
            elif comm_window_more(s):
                if not (READ and read_wait(s)):
                    comm_keys(s, [IN_FIRE])
            elif idle:
                idle(s)
            vc.cmd(s, "x")
        diag(vc.connect())
        need(False, "the conversation did not end (%s)" % picked[-3:])
    finally:
        s = vc.connect()
        vc.cmd(s, "delete")


def left_comm(prg):
    return lambda r, s: r[vc.RS_NEXT] != P_COMM


# --- SOLARSYS: the flights' jumps --------------------------------------------

def ss_main_call():
    """SOLARSYS's main loop's call of ssr_frame (tools/vicecamp.py)"""
    s = vc.connect()
    lo = lbl("solarsys", "_main")
    hi = vc.after("solarsys.lbl", lo)
    f = lbl("solarsys", "_ssr_frame")
    code = bytes(vc.mem(s, lo, hi - lo))
    at = code.find(bytes([0x20, f & 255, f >> 8]))
    need(at >= 0, "no call of ssr_frame in SOLARSYS's main")
    return lo + at


def ss_flying(limit=LIMIT):
    """SOLARSYS running its flight (its game made): the monitor stopped"""
    t0 = time.time()
    while time.time() - t0 < limit:
        s = vc.connect()
        r = vs.state(s)
        if r and r[vc.RS_NEXT] == P_COMM and vs.pc(s) < 0xB200:
            # (a message on the way: the drone's at Earth; read)
            w = rows_c000(s)
            say("COMM on the way: %s" % " / ".join(
                ln.strip() for ln in w[14:17] if ln.strip()))
            vc.cmd(s, "x")
            converse(ON_WAY, lambda r, s: r[vc.RS_NEXT] != P_COMM)
            continue
        if r and r[vc.RS_NEXT] == P_SOLARSYS and vs.pc(s) < 0xB200 \
                and r[vc.RS_GAME_OK]:
            s = run(2)
            if running(s, P_SOLARSYS):
                return s
            continue
        vc.cmd(s, "x")
        time.sleep(0.3)
    diag(vc.connect())
    need(False, "SOLARSYS does not fly")


def to_orbit(planet, orbit):
    """SOLARSYS (flying) into a world's orbit as the flight arrives:
    ss_save, the world (ip_planet, in_orbit), bm_off, the switch"""
    s = ss_flying()
    at = ss_main_call()
    g = RES_GAME
    ss_save = lbl("solarsys", "_ss_save")
    bm_off = lbl("solarsys", "_bm_off")
    vc.poke(s, RES_STATE + vc.RS_BATTLE, [0])
    vc.poke(s, RES_STATE + vc.RS_NEXT, [P_ORBIT, P_SOLARSYS])
    ip_pl, in_or = g + UG["ip_planet"], g + UG["in_orbit"]
    stub = [0x20, ss_save & 255, ss_save >> 8,
            0xA9, planet, 0x8D, ip_pl & 255, ip_pl >> 8,
            0xA9, orbit, 0x8D, in_or & 255, in_or >> 8,
            0x20, bm_off & 255, bm_off >> 8,
            0x4C, RES_SWITCH & 255, RES_SWITCH >> 8]
    vc.poke(s, vc.STUB, stub)
    vc.poke(s, at, [0x20, vc.STUB & 255, vc.STUB >> 8])
    vc.cmd(s, "x")


# --- ORBIT and LANDER ---------------------------------------------------------

def orbit_menu(s):
    """ORBIT's scan menu up (its music on, the world turning: main_orbit.c
    planet's orb_sp.shown, the report and the menu next; not a world's:
    a minute at most; a moment more)"""
    busy = lbl("orbit", "_mus_busy")
    shown = lbl("orbit", "_orb_sp")             # (its first byte)
    t0 = time.time()
    while time.time() - t0 < 120 + LIMIT * RECORD:
        s = settle(P_ORBIT)
        if vc.mem(s, busy, 1)[0] and (vc.mem(s, shown, 1)[0]
                                      or time.time() - t0 > 60):
            return run(1.5)
        vc.cmd(s, "x")
        time.sleep(0.5)
    need(False, "no ORBIT menu")


def orbit_item(item):
    """ORBIT's scan menu: right to item (from the first), fire"""
    for _ in range(item):
        press("orbit", IN_RIGHT)
    return press("orbit", IN_FIRE)


def elem_cats():
    """data/plan64.h plan_elem_cat: each element's category"""
    src = open("data/plan64.h").read()
    body = re.search(r"plan_elem_cat\[NUMBER_OF_ELEMENTS\] = \{(.*?)\}",
                     src, re.S).group(1)
    return [int(v) for v in re.findall(r"\d+", body)]


ELEM_CAT = elem_cats()
RADIOACTIVE = 6
LANDER_LEAST = 4                    # (crew: below it, back to the ship)


def radioactive_first(nd):
    """(the order nodes are taken in) a mineral node's: radioactive
    ones first"""
    return 0 if ELEM_CAT[nd[3]] == RADIOACTIVE else 1


def land(take, what, order=None):
    """from ORBIT's menu: Land, the spot (the map's middle), LANDER: the
    nodes take(node) picks taken (the lander put on each), then back
    (RETURN): ORBIT.  Returns the nodes taken (scan, type, amount)"""
    s = orbit_menu(vc.connect())
    orbit_item(ORBR_LAND)
    press("orbit", IN_FIRE)                     # (the spot)
    s = wait_prog(P_LANDER, what="no LANDER (%s)" % what)
    lnd, lw = lbl("lander", "_lnd"), lbl("lander", "_lnd_w")
    t0 = time.time()
    while True:
        vc.cmd(s, "bank ram")
        st = vc.mem(s, lnd, SZ_LND)
        vc.cmd(s, "bank cpu")
        if st[L_PHASE] == LP_PLAY:
            break
        need(time.time() - t0 < 120 * vc.SLOW,
             "the lander did not land (%s)" % what)
        s = run(0.5)
    vc.cmd(s, "bank ram")
    n = vc.mem(s, lw + W_N, 1)[0]
    nodes = vc.mem(s, lw + W_NODE, n * SZ_NODE)
    vc.cmd(s, "bank cpu")
    nodes = [nodes[i * SZ_NODE:(i + 1) * SZ_NODE] for i in range(n)]
    want = [i for i, nd in enumerate(nodes) if take(nd)]
    if order:
        want.sort(key=lambda i: order(nodes[i]))
    say("LANDER (%s): %d nodes, %d to take; crew %d" % (
        what, n, len(want), st[L_CREW]))
    shot(s, "lander_" + what.split()[0].lower())
    got = []
    for i in want:
        nd = nodes[i]
        vc.cmd(s, "bank ram")
        st = vc.mem(s, lnd, SZ_LND)
        if st[L_PHASE] != LP_PLAY or st[L_CREW] < LANDER_LEAST:
            vc.cmd(s, "bank cpu")
            break
        if st[L_GONE + i]:
            vc.cmd(s, "bank cpu")
            continue
        x, y = nd[1] << 2, nd[2] << 2
        vc.poke(s, lnd + L_X, [x & 255, x >> 8, y & 255, y >> 8])
        vc.cmd(s, "bank cpu")
        for _ in range(6):
            s = run(0.4)
            vc.cmd(s, "bank ram")
            st = vc.mem(s, lnd, SZ_LND)
            vc.cmd(s, "bank cpu")
            if st[L_GONE + i] or st[L_PHASE] != LP_PLAY \
                    or st[L_CREW] < LANDER_LEAST:
                break               # (a disaster may strike again soon)
        if st[L_GONE + i]:
            got.append((nd[0] >> 5, nd[3], nd[5]))
        if word(st, L_ELEV) >= word(st, L_MAXEL) \
                and nd[0] >> 5 == MINERAL_SCAN:
            break
    vc.cmd(s, "bank ram")
    st = vc.mem(s, lnd, SZ_LND)
    vc.cmd(s, "bank cpu")
    say("LANDER (%s): %d taken, minerals %d/%d, crew %d, phase %d" % (
        what, len(got), st[L_ELEV] | st[L_ELEV + 1] << 8,
        st[L_MAXEL] | st[L_MAXEL + 1] << 8, st[L_CREW], st[L_PHASE]))
    if st[L_PHASE] == LP_PLAY:
        key(s, "lander", K_RETURN)              # (back to the ship)
        vc.cmd(s, "x")
    return got


def leave_orbit():
    """ORBIT's menu: Leave; SOLARSYS flies again"""
    s = orbit_menu(vc.connect())
    orbit_item(ORBR_LEAVE)
    return ss_flying()


# --- the steps ----------------------------------------------------------------

def cargo(g):
    return [g[UG["elements"] + 2 * i] | g[UG["elements"] + 2 * i + 1] << 8
            for i in range(8)]


def step_intro(img, story):
    s, rows = vs.wait_screen("Load Game")
    say("the title")
    shot(s, "title")
    comm_keys(s, [IN_FIRE])                     # New Game
    vc.cmd(s, "x")
    slb = "slides.lbl"
    script = vc.label(slb, "_sl_script")
    presses = [0]

    def fire(s):
        vc.poke(s, script + presses[0], [IN_FIRE, 0])
        presses[0] += 1
    s = wait_prog(P_SLIDES)
    # (COMM's RAM as it left it: where SLIDES' own does not reach, its
    # buffer for the ending's animations above)
    if CS_I > slides_end():
        need(vc.mem(s, CS_I, 1) == [1], "COMM's key index not after "
             "comm_script (CS_I)")
    t0 = time.time()
    asked = [False, False]
    while time.time() - t0 < LIMIT:
        s = vc.connect()
        r = vs.state(s)
        if r and r[vc.RS_NEXT] != P_SLIDES:
            break
        rs = vc.screen_rows(vc.mem(s, 0xC400, 1000))
        if not asked[0] and any("story disk" in ln for ln in rs):
            say("SLIDES asks for the story disk")
            vs.attach(s, story)
            s = run(1)
            fire(s)
            asked[0] = True
        elif asked[0] and not asked[1] and any("game disk" in ln
                                               for ln in rs):
            say("SLIDES: the intro over, the game's disk asked for")
            shot(s, "intro_end")
            vs.attach(s, img)
            s = run(1)
            fire(s)
            asked[1] = True
        vc.cmd(s, "x")
        time.sleep(0.5)
    check(asked == [True, True], "the intro's disks not asked for")
    s = ss_flying()
    g = game(s)
    say("SOLARSYS in %s %s: day %d.%d.%d, crew %d, fuel %d, landers %d, "
        "RU %d" % (bytes(g[UG["star_pre"]:UG["star_pre"] + 8]).split(b"\0")[0]
                   .decode("latin-1"),
                   bytes(g[UG["star_name"]:UG["star_name"] + 15])
                   .split(b"\0")[0].decode("latin-1"),
                   g[UG["day_index"]], g[UG["month_index"]],
                   gword(g, "year_index"), gword(g, "crew_enlisted"),
                   gword(g, "fuel", 4), g[UG["landers"]],
                   gword(g, "res_units", 4)))
    shot(s, "sol")
    vc.cmd(s, "x")
    return g


def visit_starbase(prefs, what, battle=None):
    """SOLARSYS into the starbase's orbit (Earth, its moon 1): ORBIT,
    COMM (the commander, ...; its menu, if allied: left), back: SOLARSYS
    flies"""
    to_orbit(3, 2)
    s = wait_prog(P_COMM, what="no COMM at the starbase (%s)" % what)
    say("the starbase (%s): COMM" % what)
    picks = []
    sb_scr = lbl("comm", "_sb_scr")
    menu = [0]

    def idle(s):
        # the starbase's menu (its bitmap: sbovl64.c sb_scr 1): Leave
        # (up from Talk: the fifth)
        if not menu[0] and vc.mem(s, sb_scr, 1) == [1] \
                and vc.mem(s, 0xD011, 1)[0] & 0x30 == 0x30:
            shot(s, "starbase_menu")
            say("the starbase's menu: Leave")
            comm_keys(s, [IN_UP, IN_FIRE])
            menu[0] = 1
    while True:
        picks += converse(prefs, lambda r, s: r[vc.RS_NEXT] != P_COMM,
                          idle=idle)
        s = vc.connect()
        r = vs.state(s)
        if r[vc.RS_NEXT] == P_BATTLE and battle:
            battle(s)
            s = wait_prog(P_COMM, what="not back in COMM after the battle")
            continue
        break
    s = ss_flying()
    visit_starbase.menu = menu[0]
    return s, game(s), picks


def starbase_menu_leave(s, race, name):
    """(converse's on_choice) nothing: the menu is left by keys"""


def ship_menu():
    """SOLARSYS's ship's menu (fire): COMM, its "Flagship" screen.  A
    message that comes first (the Ur-Quan drone's warning: when, the
    game's clock decides) is paged through; the menu follows in the same
    COMM.  Returns the monitor stopped at the menu and the game as it
    was at the switch"""
    for _ in range(3):
        s = ss_flying()                 # (its flight's loop reads fire)
        orig = vs.trap(s)
        vc.cmd(s, "x")
        press("solarsys", IN_FIRE)
        s, r, g1 = vs.wait_switch(orig, P_COMM)
        vc.cmd(s, "x")
        t0 = time.time()
        said = False
        while time.time() - t0 < 120 * vc.SLOW:
            time.sleep(0.5)
            s = vc.connect()
            r = vs.state(s)
            if not r or r[vc.RS_NEXT] != P_COMM:
                break                   # (back in SOLARSYS: again)
            rows = rows_c000(s)
            if any("Flagship" in ln for ln in rows):
                return s, g1
            if comm_window_more(s):
                if not said:
                    say("COMM before the menu: %s" % " / ".join(
                        ln.strip() for ln in rows[14:17] if ln.strip()))
                    said = True
                if READ and read_wait(s):
                    continue
                comm_keys(s, [IN_FIRE])
            vc.cmd(s, "x")
        vc.cmd(vc.connect(), "x")
    diag(vc.connect())
    need(False, "no ship's menu")


def fight(s):
    """COMM's switch to BATTLE: the computer flies both sides (RBF_AUTO),
    the flagship's crew kept up; at BATTLE's end RBF_AUTO off again"""
    u = RES_STATE + vc.RS_U
    fl = vc.mem(s, u + vc.RB_FLAGS, 1)[0]
    r = vs.state(s)
    say("BATTLE: %d ship(s), race %d" % (r[vc.RS_U + RB_N],
                                          r[vc.RS_U + RB_RACE]))
    vc.poke(s, u + vc.RB_FLAGS, [fl | RBF_AUTO])
    gb = lbl("battlec", "_g_battle")
    import vicesam as vm
    # BATTLE's switch caught (the resident switch's entry): RBF_AUTO off
    # before COMM starts, else COMM plays itself (main_comm.c auto_play)
    vc.cmd(s, "break exec %04x" % RES_SWITCH)
    t0 = time.time()
    shots = 0
    while time.time() - t0 < LIMIT:
        s = run(0.4)
        r = vs.state(s)
        if r[vc.RS_NEXT] != P_BATTLE or vs.pc(s) == RES_SWITCH:
            break
        if vs.pc(s) < 0xB200:
            b = vm.battle(s, gb)
            fs = vm.ship(b, 0)
            if fs[vm.S_ACTIVE] and fs[vm.S_TYPE] == 25 \
                    and fs[vm.S_CREW] < 10:
                vc.poke(s, gb + vm.B_SHIP + vm.S_CREW, [20])
            if not shots and time.time() - t0 > 1:
                shot(s, "battle")
                shots = 1
    r = vs.state(s)
    over = r[vc.RS_U + vc.RB_OVER]
    say("BATTLE over (%s) in %.1f s%s, %d killed, the enemy's crew "
        "%d; back to %s" % (
            {1: "won", 2: "lost", 3: "not decided"}.get(over, over),
            time.time() - t0, "" if RECORD else " (warp)",
            r[vc.RS_U + vc.RB_KILLED],
            r[vc.RS_U + RB_CREW], PNAME.get(r[vc.RS_NEXT], r[vc.RS_NEXT])))
    check(over == 1, "the battle not won")
    vc.poke(s, u + vc.RB_FLAGS, [vc.mem(s, u + vc.RB_FLAGS, 1)[0]
                                  & ~RBF_AUTO & 255])
    vc.cmd(s, "delete")
    vc.cmd(s, "x")


def end_game(s, r, g, img, story):
    """from a switch caught (the monitor stopped there): the Sa-Matra
    (tools/vicesam.py's steps), the end, the title"""
    import vicesam as vm
    with tempfile.TemporaryDirectory() as d:
        s0, ix = os.path.join(d, "s0.prg"), os.path.join(d, "ix.prg")
        subprocess.run(["./test_save", "-w", "samatra", s0, ix], check=True,
                       stdout=subprocess.DEVNULL)
        h = vs.unpack(open(s0, "rb").read())
    for f, n in (("cur_star", 2), ("star", SZ_STAR64), ("star_index", 1),
                 ("star_rainbow", 1), ("star_pre", 8), ("star_name", 15)):
        vc.poke(s, RES_GAME + UG[f], h[UG[f]:UG[f] + n])
    say("the jump: to %s %s, CHMMR_BOMB_STATE 3 (escorts %d left behind)"
        % (bytes(h[UG["star_pre"]:UG["star_pre"] + 8]).split(b"\0")[0]
           .decode("latin-1"), bytes(h[UG["star_name"]:UG["star_name"] + 15])
           .split(b"\0")[0].decode("latin-1"), g[UG["n_escorts"]]))
    u = RES_STATE + vc.RS_U
    vc.poke(s, RES_STATE + vc.RS_NEXT, [P_COMM, P_ORBIT])
    vc.poke(s, RES_STATE + vc.RS_BATTLE, [0])
    vc.poke(s, RES_GAME + UG["comm"], [COMM_SHIPS])
    vc.poke(s, RES_GAME + UG["activity"], [IN_LAST_BATTLE, 0])
    vc.poke(s, RES_GAME + UG["n_escorts"], [0])
    vc.poke(s, RES_GAME + UG["ip_planet"], [5, 2])
    set_flag(s, "CHMMR_BOMB_STATE", 3)
    vc.poke(s, u + RB_N, [0])
    vc.poke(s, u + vc.RB_BACK, [P_ORBIT])
    vc.poke(s, u + vc.RB_FLAGS, [RBF_AUTO])
    n_sw = r[RS_SWITCHES]
    vc.cmd(s, "x")

    # COMM's switch to BATTLE (the next after this one)
    orig = vm.trap_at(s, n_sw + 1)
    vc.cmd(s, "x")
    s, r, g = vm.wait_trap(orig)
    u0 = r[vc.RS_U:]
    say("COMM at the Sa-Matra, to %s: %d ship(s), race %d" % (
        PNAME.get(r[vc.RS_NEXT]), u0[RB_N], u0[RB_RACE]))
    need(r[vc.RS_NEXT] == P_BATTLE and u0[RB_RACE] == vm.SAMATRA_SHIP,
         "not the Sa-Matra's battle")
    vc.cmd(s, "x")
    gb = lbl("battlec", "_g_battle")
    t1 = time.time()
    while time.time() - t1 < 120 * vc.SLOW:
        time.sleep(0.5)
        s = vc.connect()
        r = vs.state(s)
        if r[vc.RS_NEXT] == P_BATTLE and vs.pc(s) < 0xB200:
            b = vm.battle(s, gb)
            if vm.ship(b, 1)[vm.S_ACTIVE] \
                    and vm.ship(b, 1)[vm.S_TYPE] == vm.B64_SAMATRA \
                    and vc.mem(s, 0xD015, 1)[0]:
                break
            fs = vm.ship(b, 0)
            if fs[vm.S_ACTIVE] and fs[vm.S_TYPE] == 25 \
                    and fs[vm.S_CREW] < 40:
                vc.poke(s, gb + vm.B_SHIP + vm.S_CREW, [40])
        vc.cmd(s, "x")
    else:
        need(False, "no Sa-Matra in play")
    orig = vs.trap(s)
    s = vm.look(s, gb, 0.3)
    b = vm.battle(s, gb)
    p = vm.parts(b)
    shot(s, "samatra")
    say("the Sa-Matra: parts %s" % {k: len(v) for k, v in sorted(
        p.items())})
    for i in p.get(vm.K_GEN, []):
        vc.poke(s, gb + i * vm.EL_SIZE + vm.E_TYPE, [0])
    vm.park(s, gb, b)
    s = vm.look(s, gb, 0.15)
    b = vm.battle(s, gb)
    gate = vm.parts(b)[vm.K_GATE][0] * vm.EL_SIZE
    fs = vm.ship(b, 0)
    e = fs[vm.S_ELEM] * vm.EL_SIZE
    vc.poke(s, gb + e + vm.E_PX, b[gate + vm.E_PX:gate + vm.E_PX + 2])
    vc.poke(s, gb + e + vm.E_X, b[gate + vm.E_X:gate + vm.E_Y + 2])
    # (its crew full: a sentinel's or a comet's hit on the way in would
    # end the battle lost, COMM's game over)
    vc.poke(s, gb + vm.B_SHIP + vm.S_CREW, [40])
    say("its generators destroyed, the flagship in the gate")
    vc.cmd(s, "x")
    s, r, g = vm.any_switch(orig)
    if r[vc.RS_NEXT] != P_ORBIT:
        diag(s)
        need(False, "BATTLE went to %s, not ORBIT (over %d)" % (
            PNAME.get(r[vc.RS_NEXT]), r[vc.RS_U + vc.RB_OVER]))
    say("BATTLE to ORBIT: over %d (1: won)" % r[vc.RS_U + vc.RB_OVER])
    check(r[vc.RS_U + vc.RB_OVER] == 1, "the last battle not won")
    # (no test's flags from here: the ending as a player has it)
    u = RES_STATE + vc.RS_U
    vc.poke(s, u + vc.RB_FLAGS, [0])
    vc.cmd(s, "x")

    # the ending's slides (the story disk), the outtakes, the credits
    # (the story disk), the game's disk, the title
    slb = vc.label("slides.lbl", "_sl_script")
    sl_at = [0]
    asked = []
    titles = set()
    skipped = [False]
    again = [time.time(), 0]
    progs = []
    t1 = time.time()
    while time.time() - t1 < 900 * vc.SLOW:
        time.sleep(0.4)
        s = vc.connect()
        r = vs.state(s)
        if not r or vs.pc(s) >= 0xB200:
            vc.cmd(s, "x")
            continue
        nxt = r[vc.RS_NEXT]
        if not progs or progs[-1] != nxt:
            progs.append(nxt)
            say("the end: %s" % PNAME.get(nxt, nxt))
        if nxt == P_SLIDES:
            rs = vc.screen_rows(vc.mem(s, 0xC400, 1000))
            j = " ".join(rs)
            for w, disk in (("story disk", story), ("game disk", img)):
                if w in j and (nxt, w) not in asked:
                    say("SLIDES asks for the %s" % w)
                    vs.attach(s, disk)
                    vc.poke(s, slb + sl_at[0], [IN_FIRE, 0])
                    sl_at[0] += 1
                    asked.append((nxt, w))
        elif nxt == P_COMM:
            rows = rows_c000(s)
            j = " ".join(rows)
            if "Load Game" in j and not r[vc.RS_GAME_OK]:
                break
            tt = rows[0].strip()
            if re.fullmatch(r"[A-Z(&][A-Za-z0-9 &.,'()/-]+", tt) \
                    and len(re.findall(r"[A-Za-z]", tt)) >= 3 \
                    and not re.search(r"(.)\1\1\1", tt):
                titles.add(tt)
            for w, disk in (("Insert disk 2", story),
                            ("Insert disk 1", img)):
                if w not in j:
                    continue
                if (nxt, w) not in asked:
                    say("COMM: %s" % w)
                    asked.append((nxt, w))
                elif time.time() - again[0] > 8 * vc.SLOW:
                    # (asked again: the disk not taken; logged, as a
                    # player would put it in again)
                    again[1] += 1
                    say("COMM: %s, asked again (%d)" % (w, again[1]))
                    diag(s)
                else:
                    continue
                again[0] = time.time()
                vs.attach(s, disk)
                comm_keys(s, [IN_FIRE])
            if comm_window_more(s) and not (READ and read_wait(s)):
                comm_keys(s, [IN_FIRE])
            if len(titles) >= 8 and (P_COMM, "Insert disk 2") in asked \
                    and not skipped[0] and rows[24].strip() \
                    and "Insert" not in j:
                comm_keys(s, [IN_FIRE])     # (the credits cut short)
                skipped[0] = True
        vc.cmd(s, "x")
    else:
        diag(vc.connect())
        need(False, "no title after the end")
    need(not again[1], "a disk asked for again %d time(s)" % again[1])
    shot(s, "end_title")
    say("the title again: game_ok %d; %d of the outtakes' and credits' "
        "titles seen; the disks asked for: %s" % (
            r[vc.RS_GAME_OK], len(titles), [w for p_, w in asked]))
    check(P_SLIDES in progs, "no ending slides")
    check((P_SLIDES, "story disk") in asked, "SLIDES did not ask for the "
          "story disk")
    check((P_COMM, "Insert disk 1") in asked, "the game's disk not "
          "asked for again")
    check(len(titles) >= 8, "too few of the outtakes and credits")


def main():
    args = sys.argv[1:]
    d81, sd81 = args[0], args[1]
    SHOT[0] = os.path.abspath(args[2] if len(args) > 2 else "play")
    tmp = tempfile.mkdtemp(prefix="viceplay")
    img = os.path.abspath("uqm64_play.d81")
    shutil.copyfile(d81, img)
    story = os.path.join(tmp, "story.d81")
    shutil.copyfile(sd81, story)
    saves = vs.save_disk(tmp, [])
    # (a recording: the C64's speed, its sound into vicerec.py's sink,
    # the picture as it is: no CRT filter, no status bar)
    pace = ["+warp", "-sound", "-sounddev", "pulse", "-soundrate", "44100",
            "-soundbufsize", "150", "-VICIIfilter", "0",
            "+VICIIshowstatusbar"] if RECORD else ["-warp", "+sound"]
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default"] + pace + ["-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    T0[0] = time.time()
    stage = os.environ.get("PLAY_UNTIL", "end")
    try:
        need(END_IP == END_INTERPLANETARY, "END_INTERPLANETARY")
        # 1. the intro
        g = step_intro(img, story)

        # 2. the starbase, the first visit
        s, g, p = visit_starbase(
            ["no_but_well_help0", "need_fuel_mercury", "need_fuel_again",
             "ok_i_will_get_radios"], "first visit")
        say("back in Sol: STARBASE_VISITED %d, fuel %d" % (
            flag(g, "STARBASE_VISITED"), gword(g, "fuel", 4)))
        check(flag(g, "STARBASE_VISITED") == 1, "the starbase not visited")
        check(("comandr", "ok_i_will_get_radios") in p,
              "the radioactives not promised")
        if stage == "starbase":
            return
        # 3. Mercury
        to_orbit(1, 1)
        got = land(lambda nd: nd[0] >> 5 == MINERAL_SCAN, "Mercury",
                   radioactive_first)
        s = leave_orbit()
        g = game(s)
        el = cargo(g)
        say("Mercury: %d nodes taken; the cargo %s" % (len(got), el))
        check(el[6] > 0, "no radioactives aboard")
        if stage == "mercury":
            return

        # 4. the starbase: the radioactives
        s, g, p = visit_starbase(
            ["we_will_transfer_now", "we_will_take_care_of_base",
             "we_are_here_to_help"], "the radioactives")
        say("back in Sol: RADIOACTIVES_PROVIDED %d, WILL_DESTROY_BASE %d, "
            "radioactives %d" % (flag(g, "RADIOACTIVES_PROVIDED"),
                                 flag(g, "WILL_DESTROY_BASE"),
                                 cargo(g)[6]))
        check(flag(g, "RADIOACTIVES_PROVIDED") == 1,
              "the radioactives not given")
        check(flag(g, "WILL_DESTROY_BASE") == 1, "the Moon base not asked")

        # 5. the Moon: the base
        to_orbit(3, 3)
        got = land(lambda nd: nd[0] >> 5 == ENERGY_SCAN, "Moon")
        s = leave_orbit()
        g = game(s)
        say("the Moon: %d taken; MOONBASE_DESTROYED %d, MOONBASE_ON_SHIP "
            "%d" % (len(got), flag(g, "MOONBASE_DESTROYED"),
                    flag(g, "MOONBASE_ON_SHIP")))
        check(flag(g, "MOONBASE_DESTROYED") == 1, "the Moon base stands")
        if stage == "moon":
            return

        # 6. the starbase: the Ilwrath, the alliance
        s, g, p = visit_starbase(
            ["base_was_abandoned", "cook_their_butts", "name_1"],
            "the alliance", battle=fight)
        say("back in Sol: PROBE_ILWRATH_ENCOUNTER %d, STARBASE_AVAILABLE "
            "%d, NEW_ALLIANCE_NAME %d, crew %d, RU %d" % (
                flag(g, "PROBE_ILWRATH_ENCOUNTER"),
                flag(g, "STARBASE_AVAILABLE"), flag(g, "NEW_ALLIANCE_NAME"),
                gword(g, "crew_enlisted"), gword(g, "res_units", 4)))
        check(flag(g, "STARBASE_AVAILABLE") == 1, "no alliance")
        check(("ilwrath" in [r for r, n in p]), "no Ilwrath")
        check(visit_starbase.menu, "the starbase's menu not seen")
        if stage == "alliance":
            return

        # 7. Pluto: Fwiffo
        # (the lander finds his ship: its report, then Fwiffo, COMM's
        # both, as ORBIT goes on)
        ON_WAY[:] = ["hi_there", "what_doing_on_pluto_1",
                     "what_doing_on_pluto_2", "what_doing_on_pluto_3",
                     "what_about_moonbase", "what_about_other_spathi",
                     "how_many_crew", "really_thousands",
                     "full_of_monsters", "join_us"]
        to_orbit(9, 1)
        n0 = len(ALL_PICKS)
        land(lambda nd: nd[0] >> 5 == ENERGY_SCAN, "Pluto")
        s = leave_orbit()
        p = ALL_PICKS[n0:]
        ON_WAY[:] = []
        g = game(s)
        n = g[UG["n_escorts"]]
        esc = [(g[UG["escort_race"] + i] & 0x1F,
                g[UG["escort_crew"] + i] & 0x3F) for i in range(n)]
        say("Pluto: FOUND_PLUTO_SPATHI %d, escorts %s" % (
            flag(g, "FOUND_PLUTO_SPATHI"), esc))
        check(("spathi", "join_us") in p, "Fwiffo not asked")
        check(any(r == SPATHI_SHIP for r, c in esc), "Fwiffo not aboard")
        if stage == "pluto":
            return

        # 8. the ship's menu: Save Game (slot 0, the blank save disk)
        s, g1 = ship_menu()
        say("the ship's menu (fire in SOLARSYS): Save Game, slot 0")
        shot(s, "menu")
        vs.attach(s, saves)
        orig = vs.trap(s)
        comm_keys(s, [IN_DOWN, IN_DOWN, IN_DOWN, IN_FIRE, IN_FIRE, IN_FIRE,
                      IN_FIRE])
        vc.cmd(s, "x")
        s, rows = vs.wait_screen("Insert disk 1")
        say("saved: the game's disk asked for")
        vs.attach(s, img)
        comm_keys(s, [IN_FIRE, IN_BACK])
        vc.cmd(s, "x")
        s, r, g2 = vs.wait_switch(orig, P_SOLARSYS)
        say("back in SOLARSYS: fast loader %d; the game against the one "
            "before the menu: %s" % (r[RS_FAST], vs.diff(g2, g1)))
        check(g2 == g1, "the menu changed the game")
        check(r[RS_FAST] == 1, "the fast loader off after the save")
        vc.cmd(s, "x")

        # out of Sol (at its edge): HYPER
        s = ss_flying()
        a = RES_GAME + UG["activity"]
        act = vc.mem(s, a, 2)
        vc.poke(s, a, [act[0], act[1] | END_INTERPLANETARY >> 8])
        vc.cmd(s, "x")
        s = wait_prog(P_HYPER, what="not out of Sol into HYPER")
        s = run(3)
        s2 = flies(s, P_HYPER)
        need(s2 is not None, "HYPER does not fly")
        s = s2
        g = game(s)
        say("HYPER flies: activity %04x, fuel %d" % (
            gword(g, "activity"), gword(g, "fuel", 4)))
        shot(s, "hyper")

        # its menu (M): Load Game, slot 0: the game as saved
        key(s, "hyper", K_M)
        orig = vs.trap(s)
        vc.cmd(s, "x")
        s, r, g3 = vs.wait_switch(orig, P_COMM)
        vc.cmd(s, "x")
        s, rows = vs.wait_screen("Flagship")
        say("HYPER's menu (M): Load Game, slot 0")
        vs.attach(s, saves)
        for k in [IN_DOWN] * 4 + [IN_FIRE, IN_FIRE, IN_FIRE]:
            comm_keys(s, [k])
            s = run(1.0)
            t1 = time.time()            # (a recording: each key read
            while RECORD and not vc.mem(s, CS_I, 1)[0] \
                    and time.time() - t1 < 60:  # before the next)
                s = run(0.5)
            if os.environ.get("PLAY_DEBUG"):
                say("key %02x:%s" % (k, "".join("\n    | " + ln for ln in
                                                 rows_c000(s) if ln.strip())))
        vc.cmd(s, "x")
        s, rows = vs.wait_screen("Insert disk 1")
        if os.environ.get("PLAY_DEBUG"):
            say("asked:%s" % "".join("\n    | " + ln for ln in rows
                                      if ln.strip()))
        vs.attach(s, img)
        orig = vs.trap(s)
        comm_keys(s, [IN_FIRE])
        vc.cmd(s, "x")
        if os.environ.get("PLAY_DEBUG"):
            s = run(3)
            say("after:%s" % "".join("\n    | " + ln for ln in
                                      rows_c000(s) if ln.strip()))
            vc.cmd(s, "x")
        s, r, g4 = vs.wait_switch(orig, P_SOLARSYS)
        say("loaded, to SOLARSYS: the game against the one saved: %s"
            % vs.diff(g4, g2))
        check(g4 == g2, "the loaded game is not the saved one")
        if stage == "load":
            return

        # 9. the end: the Sa-Matra's system put in the game (its star from
        # the host's scenario), the bomb aboard; the switch made COMM's
        # at the Sa-Matra (tools/vicesam.py)
        end_game(s, r, g4, img, story)
    finally:
        vc.stop(vice)
        say("choices found by the screen (the breakpoint missed): %d"
            % missed[0])
        say("the program switches seen:%s" % "".join(
            "\n    %6.1f s %s" % t for t in log))
    if bad:
        sys.exit("viceplay: %d failures" % len(bad))
    print("viceplay: all checks passed (%d s)" % (time.time() - T0[0]))


SHOT = ["play"]

if __name__ == "__main__":
    main()
