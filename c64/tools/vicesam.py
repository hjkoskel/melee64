#!/usr/bin/env python3
"""vicesam.py - the last battle on the C64 (make vice-samatra,
C64FULLUQMPORT.md Phase 9): the game's D81 and a save disk with a game in slot 0
(test_save -w samatra: in the Sa-Matra's system, the Chmmr's bomb
aboard), in VICE (PAL, warp, a 1581 with its true drive).
The harness is tools/vicesave.py's (res_switch caught as a loop).

  1. the title: Load Game, slot 0; the switch to SOLARSYS caught and
     made COMM's as ORBIT calls it at the Sa-Matra (IN_LAST_BATTLE,
     COMM_SHIPS, in orbit at its moon), no escorts, a test's RBF_AUTO
     (COMM attacks at once, the computer flies both sides);
  2. COMM's switch to BATTLE: the Sa-Matra's (the race 23, IN_LAST_BATTLE)
     with its ship 26; on the screen: its body's characters, its
     generators and gate, no planet, no asteroids (races/samatra.c);
  3. its generators destroyed (poked): the gate shut (its count 0); the
     flagship put at the gate: the battle won, the switch back to ORBIT
     with RB_WON;
  4. ORBIT: the end begins (WON_LAST_BATTLE, COMM_ENDING): SLIDES (a
     test's: no story disk, on at once), then COMM;
  5. COMM: the outtakes, disk 2 asked for and put in, the credits
     (fire ends them), the game disk asked for and put in, the title (no
     game): from a saved game to the end's title.

usage: tools/vicesam.py GAME_D81 STORY_D81 COMM_LBL BATTLE_LBL [SHOT.png]
(run from c64/)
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

RES_STATE, RES_GAME = vc.RES_STATE, vc.RES_GAME
IN_DOWN, IN_FIRE = vs.IN_DOWN, vs.IN_FIRE
PRG_BATTLE, PRG_SOLARSYS, PRG_ORBIT, PRG_COMM, PRG_SLIDES = 1, 4, 5, 6, 8
COMM_SHIPS, COMM_ENDING = 0xFF, 0xFB
IN_LAST_BATTLE, WON_LAST_BATTLE = 1, 5
RBF_AUTO, RB_WON = 2, 1
SAMATRA_SHIP, B64_SAMATRA = 23, 26
CHMMR_BOMB_STATE = 657              # data/state64.h (2 bits)
EL_WEAPON, EF_RACE = 4, 0x20
K_GEN, K_GATE, K_BODY, K_COMET, K_SENT = 1, 2, 3, 4, 5
B64_F_NO_ARENA, B64_F_BOMB = 1, 2
(RB_N, RB_RACE, RB_CREW) = vc.offsets(
    ["res_battle.n", "res_battle.race", "res_battle.crew"])
(UG_ACTIVITY,) = vc.offsets(["uqm_game.activity"])
(RS_SWITCHES,) = vc.offsets(["res_state.switches"])


def boffsets(fields):
    """cc65's offsetof / sizeof in the battle's structs (battle64.h)"""
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "off.c")
        with open(c, "w") as f:
            f.write('#include <stddef.h>\n#include "game/battle64.h"\n'
                    'const unsigned o[] = {\n')
            for fl in fields:
                if fl.startswith("sizeof "):
                    f.write("sizeof (%s),\n" % fl[7:])
                else:
                    t, m = fl.split(".")
                    f.write("offsetof (%s, %s),\n" % (t, m))
            f.write("0 };\n")
        subprocess.run(["cc65", "-t", "c64", "-I.", "-o",
                        os.path.join(d, "off.s"), c], check=True)
        words = re.findall(r"\.word\s+\$([0-9A-Fa-f]+)",
                           open(os.path.join(d, "off.s")).read())
    return [int(w, 16) for w in words[:len(fields)]]


(B_SHIP, B_FLAGS, B_WINNER, B_PLANET, B_XS, EL_SIZE, SH_SIZE, XS_SIZE,
 XS_R, S_TYPE, S_ELEM, S_ACTIVE, S_CREW, E_TYPE, E_SIDE, E_FLAGS, E_AUX,
 E_X, E_Y, E_PX, E_PY, E_VEL, VEL_SIZE) = boffsets(
    ["b64_battle.ship", "b64_battle.flags", "b64_battle.winner",
     "b64_battle.planet", "b64_battle.xs", "sizeof b64_element",
     "sizeof b64_ship", "sizeof b64_xship", "b64_xship.r", "b64_ship.type",
     "b64_ship.elem", "b64_ship.active", "b64_ship.crew",
     "b64_element.type", "b64_element.side", "b64_element.flags",
     "b64_element.aux", "b64_element.x", "b64_element.y",
     "b64_element.px", "b64_element.py", "b64_element.vel",
     "sizeof ph_velocity"])
N_EL = 32

bad = [0]


def check(ok, what):
    if not ok:
        print("vicesam: FAIL: %s" % what)
        bad[0] += 1


def battle(s, gb):
    """g_battle's elements and ships as bytes"""
    return vc.mem(s, gb, B_XS + 2 * XS_SIZE + 1)


def parts(b):
    """the Sa-Matra's elements by kind: {kind: [element index]}"""
    out = {}
    for i in range(N_EL):
        e = b[i * EL_SIZE:]
        if e[E_TYPE] == EL_WEAPON and e[E_SIDE] == 1 \
                and e[E_FLAGS] & EF_RACE:
            out.setdefault(e[E_AUX], []).append(i)
    return out


def any_switch(orig, limit=120 * vc.SLOW):
    """the next switch caught, whatever its program"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.5)
        s = vc.connect()
        if vs.pc(s) in (vc.RES_SWITCH, vc.RES_SWITCH + 1, vc.RES_SWITCH + 2):
            r = vs.state(s)
            g = vc.mem(s, RES_GAME, vs.SV_GAME)
            vc.poke(s, vc.RES_SWITCH, orig)
            return s, r, g
        vc.cmd(s, "x")
    sys.exit("vicesam: no switch")


STUB = 0x0100                       # (the stack's bottom: not reached)


def trap_at(s, n):
    """res_switch caught at its entry with g_res.switches n (a later
    switch than the next): a loop in a stub while the count is n, the
    first instructions (sei, cld, ldx #$FF) after it"""
    orig = vc.mem(s, vc.RES_SWITCH, 3)
    sw = RES_STATE + RS_SWITCHES
    vc.poke(s, STUB, [0xAD, sw & 255, sw >> 8, 0xC9, n, 0xF0, 0xF9,
                      0x78, 0xD8, 0xA2, 0xFF,
                      0x4C, (vc.RES_SWITCH + 4) & 255,
                      (vc.RES_SWITCH + 4) >> 8])
    vc.poke(s, vc.RES_SWITCH, [0x4C, STUB & 255, STUB >> 8])
    return orig


def wait_trap(orig, limit=120 * vc.SLOW):
    """the switch trap_at waits for: the monitor stopped in its loop,
    the state read, res_switch made itself again"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.5)
        s = vc.connect()
        if STUB <= vs.pc(s) < STUB + 7:
            r = vs.state(s)
            g = vc.mem(s, RES_GAME, vs.SV_GAME)
            vc.poke(s, vc.RES_SWITCH, orig)
            vc.cmd(s, "r pc=%04x" % vc.RES_SWITCH)
            return s, r, g
        vc.cmd(s, "x")
    sys.exit("vicesam: no switch")


def header(name):
    """a #define or a byte table of data/samatra64.h"""
    h = open("data/samatra64.h").read()
    m = re.search(r"#define %s (-?\d+)" % name, h)
    if m:
        return int(m.group(1))
    m = re.search(r"%s\[\d+\] = \{([^}]*)\}" % name, h)
    return [int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+",
                                          m.group(1))]


def body_cells(s, blbl):
    """the body's cells (sam_map's not blank): in g_bgchar as the map
    has them; on the screen shown as it, or a soft sprite's character
    (96.., 176..: the generators turning on it)"""
    smap = header("sam_map")
    r0, c0, cols = header("SAM_R0"), header("SAM_C0"), header("SAM_COLS")
    dyn = header("SAM_DYN_N")
    bg = vc.mem(s, vc.label(blbl, "_g_bgchar"), 32 * 25)
    d018 = vc.mem(s, 0xD018, 1)[0]
    scr = vc.mem(s, 0xC000 + (d018 >> 4) * 0x400, 1000)
    in_bg = on_scr = cells = 0
    for i, c in enumerate(smap):
        if c:
            row, col = r0 + i // cols, c0 + i % cols
            cells += 1
            in_bg += bg[row * 32 + col] == c
            k = scr[row * 40 + col]
            on_scr += k == c or 96 <= k < 96 + dyn or 176 <= k < 176 + dyn
    return in_bg, on_scr, cells


def race_files():
    """the race overlays' names, by ship type (tools/mkovl.sh RACES)"""
    t = open("tools/mkovl.sh").read()
    return re.search(r'RACES="([^"]*)"', t).group(1).split()


def slots_check(s, blbl, b):
    """each side's race code in its slot as its file for that slot
    (R<nn>A, R<nn>B: the game disk has only R<nn>A, relocated for slot 1
    by battlec, game/reloc_c64.s), but for its variables (the writable
    segments, ovlc/<race>.map)"""
    ss = vc.mem(s, vc.label(blbl, "_g_side_slot"), 2)
    races = race_files()
    for side in (0, 1):
        ty, slot = ship(b, side)[S_TYPE], ss[side]
        want = open("ovlc/R%02d%s" % (ty, "AB"[slot]), "rb").read()[2:]
        base = 0xEBC0 if slot else 0xE000
        got = vc.mem(s, base, len(want))
        rw = []
        for m in re.finditer(r"^(R?DATA|R?BSS)\s+([0-9A-F]{6})\s+"
                             r"([0-9A-F]{6})", open("ovlc/%s.map"
                             % races[ty]).read(), re.M):
            rw.append((int(m.group(2), 16) - 0xE000,
                       int(m.group(3), 16) - 0xE000))
        bad = [i for i in range(len(want)) if got[i] != want[i]
               and not any(a <= i <= e for a, e in rw)]
        print("vicesam: side %d: %s (R%02d%s) in slot %d, %d bytes, "
              "variables %s; %d differ" % (side, races[ty], ty, "AB"[slot],
                                          slot, len(want), rw, len(bad)))
        check(not bad, "slot %d's code not its file's (at %s)"
              % (slot, ["$%04X" % (base + i) for i in bad[:8]]))
    check(ss[0] != ss[1], "both sides in one slot")


def look(s, gb, t):
    """on for t s (warp), the flagship's crew kept: stopped again"""
    b = battle(s, gb)
    fs = ship(b, 0)
    if fs[S_ACTIVE] and fs[S_CREW] < 40:
        vc.poke(s, gb + B_SHIP + S_CREW, [40])
    vc.cmd(s, "x")
    time.sleep(t)
    return vc.connect()


def park(s, gb, b):
    """the flagship in the arena's corner, stopped"""
    e = ship(b, 0)[S_ELEM] * EL_SIZE
    vc.poke(s, gb + e + E_X, [600 & 255, 600 >> 8, 500 & 255, 500 >> 8])
    vc.poke(s, gb + e + E_PX, [600 >> 4, 500 >> 4])
    vc.poke(s, gb + e + E_VEL, [0] * VEL_SIZE)


def ship(b, side):
    return b[B_SHIP + side * SH_SIZE:]


def main():
    d81, sd81, clbl, blbl = sys.argv[1:5]
    shot = os.path.abspath(sys.argv[5] if len(sys.argv) > 5 else "sam.png")
    gb = vc.label(blbl, "_g_battle")
    tmp = tempfile.mkdtemp(prefix="vicesam")
    img = os.path.abspath("uqm64_sam.d81")
    shutil.copyfile(d81, img)
    story = os.path.join(tmp, "story.d81")
    shutil.copyfile(sd81, story)
    s0, ix = os.path.join(tmp, "s0.prg"), os.path.join(tmp, "ix.prg")
    subprocess.run(["./test_save", "-w", "samatra", s0, ix], check=True,
                   stdout=subprocess.DEVNULL)
    saves = vs.save_disk(tmp, [(s0, "uqmsave.0"), (ix, "uqmsaves")])

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        # 1. Load Game; HYPER's switch made COMM's, at the Sa-Matra
        s, rows = vs.wait_screen("Load Game")
        orig = vs.title_load(s, clbl, img, saves)
        s, r, g = vs.wait_switch(orig, PRG_SOLARSYS)
        u = RES_STATE + vc.RS_U
        vc.poke(s, RES_STATE + vc.RS_NEXT, [PRG_COMM, PRG_ORBIT])
        vc.poke(s, RES_STATE + vc.RS_BATTLE, [0])
        vc.poke(s, RES_GAME + vc.UG_COMM, [COMM_SHIPS])
        vc.poke(s, RES_GAME + UG_ACTIVITY, [IN_LAST_BATTLE, 0])
        vc.poke(s, RES_GAME + vc.UG_N_ESCORTS, [0])
        vc.poke(s, RES_GAME + vc.UG_IN_ORBIT, [2])     # (its moon)
        k = vc.UG_STATE + (CHMMR_BOMB_STATE >> 3)
        vc.poke(s, RES_GAME + k, [g[k] | 3 << (CHMMR_BOMB_STATE & 7)])
        vc.poke(s, u + RB_N, [0])
        vc.poke(s, u + vc.RB_BACK, [PRG_ORBIT])
        vc.poke(s, u + vc.RB_FLAGS, [RBF_AUTO])
        print("vicesam: the redirect at switch %d" % r[RS_SWITCHES])
        vc.cmd(s, "x")

        # 2. COMM's switch to BATTLE (the next after this one)
        orig = trap_at(s, r[RS_SWITCHES] + 1)
        vc.cmd(s, "x")
        s, r, g = wait_trap(orig)
        u = r[vc.RS_U:]
        print("vicesam: COMM's switch: next %d, prev %d, comm %02x, "
              "activity %04x, over %d" % (r[vc.RS_NEXT], r[vc.RS_PREV],
                                         g[vc.UG_COMM], g[UG_ACTIVITY]
                                         | g[UG_ACTIVITY + 1] << 8,
                                         u[vc.RB_OVER]))
        print("vicesam:   switches %d, battle %d, crew %d, n %d, race %d"
              % (r[RS_SWITCHES], r[vc.RS_BATTLE],
                 g[vc.UG_CREW] | g[vc.UG_CREW + 1] << 8, u[RB_N],
                 u[RB_RACE]))
        if r[vc.RS_NEXT] != PRG_BATTLE:
            sys.exit("vicesam: not to BATTLE")
        print("vicesam: COMM to BATTLE after %d s: %d ship(s), race %d, "
              "activity %d" % (time.time() - t0, u[RB_N], u[RB_RACE],
                               g[UG_ACTIVITY]))
        check(u[RB_N] == 1 and u[RB_RACE] == SAMATRA_SHIP
              and g[UG_ACTIVITY] == IN_LAST_BATTLE, "not the Sa-Matra's")
        vc.cmd(s, "x")

        # the battle: its ship in (warp: short looks, the flagship's crew
        # kept up between them)
        t1 = time.time()
        while time.time() - t1 < 120 * vc.SLOW:
            time.sleep(0.5)
            s = vc.connect()
            r = vs.state(s)
            if r[vc.RS_NEXT] == PRG_BATTLE and vs.pc(s) < 0xB200:
                b = battle(s, gb)
                if ship(b, 1)[S_ACTIVE] and ship(b, 1)[S_TYPE] == B64_SAMATRA \
                        and vc.mem(s, 0xD015, 1)[0]:
                    break
                # (here too: on a busy host a look is long, and the
                # flagship died before it was parked: the battle lost)
                fs = ship(b, 0)
                if fs[S_ACTIVE] and fs[S_TYPE] == 25 and fs[S_CREW] < 40:
                    vc.poke(s, gb + B_SHIP + S_CREW, [40])
            vc.cmd(s, "x")
        else:
            sys.exit("vicesam: no Sa-Matra in play")
        orig = vs.trap(s)               # (BATTLE runs: its end caught)
        slots_check(s, blbl, battle(s, gb))
        s = look(s, gb, 0.3)
        b = battle(s, gb)
        p = parts(b)
        sm = ship(b, 1)
        in_bg, on_scr, cells = body_cells(s, blbl)
        print("vicesam: in the battle after %d s: flags %d, planet %d "
              "(its element %d), crew %d; parts %s; the body's %d cells: "
              "%d in the background, %d on the screen"
              % (time.time() - t0, b[B_FLAGS], b[B_PLANET], sm[S_ELEM],
                 sm[S_CREW], {k: len(v) for k, v in sorted(p.items())},
                 cells, in_bg, on_scr))
        check(b[B_FLAGS] == B64_F_NO_ARENA | B64_F_BOMB, "the flags")
        check(b[B_PLANET] == sm[S_ELEM], "its element not the middle")
        check(sm[S_CREW] == 1, "its crew")
        check(len(p.get(K_GEN, [])) == 8 and len(p.get(K_GATE, [])) == 1
              and len(p.get(K_BODY, [])) == 2, "its parts")
        check(all(b[i * EL_SIZE + E_TYPE] not in (2, 3)
                  for i in range(N_EL)), "a planet or an asteroid")
        check(in_bg == cells and on_scr == cells,
              "its body not on the screen")
        vc.cmd(s, 'screenshot "%s" 2' % shot)

        # 3. its generators gone: the gate shuts (the flagship, flown by
        # the computer at the Sa-Matra, parked away from it meanwhile)
        for i in p.get(K_GEN, []):
            vc.poke(s, gb + i * EL_SIZE + E_TYPE, [0])
        park(s, gb, b)
        s = look(s, gb, 0.15)
        b = battle(s, gb)
        n_gen = b[B_XS + XS_SIZE + XS_R + K_GEN]
        print("vicesam: the generators destroyed: counted %d, comets %d, "
              "sentinels %d; winner %02x" % (
                  n_gen, b[B_XS + XS_SIZE + XS_R + K_COMET],
                  b[B_XS + XS_SIZE + XS_R + K_SENT], b[B_WINNER]))
        check(n_gen == 0, "the generators still counted")
        check(b[B_WINNER] == 0xFF, "the battle ended before the gate")
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_shut.png"))
        gate = parts(b)[K_GATE][0] * EL_SIZE
        fs = ship(b, 0)
        print("vicesam: side 0's ship: type %d, crew %d" % (fs[S_TYPE],
                                                            fs[S_CREW]))
        check(fs[S_TYPE] == 25 and fs[S_CREW], "not the flagship")
        e = fs[S_ELEM] * EL_SIZE
        vc.poke(s, gb + e + E_PX, b[gate + E_PX:gate + E_PX + 2])
        vc.poke(s, gb + e + E_X, b[gate + E_X:gate + E_Y + 2])
        vc.cmd(s, "x")
        s, r, g = vs.wait_switch(orig, PRG_ORBIT)
        u = r[vc.RS_U:]
        print("vicesam: BATTLE to ORBIT after %d s: over %d, activity %d"
              % (time.time() - t0, u[vc.RB_OVER], g[UG_ACTIVITY]))
        check(u[vc.RB_OVER] == RB_WON, "the battle not won")

        # 4. ORBIT: on to the end
        vc.cmd(s, "x")
        t1 = time.time()
        while time.time() - t1 < 120 * vc.SLOW:
            time.sleep(1)
            s = vc.connect()
            r = vs.state(s)
            g = vc.mem(s, RES_GAME, max(UG_ACTIVITY, vc.UG_COMM) + 2)
            if r[vc.RS_NEXT] == PRG_COMM and g[vc.UG_COMM] == COMM_ENDING:
                break
            vc.cmd(s, "x")
        print("vicesam: ORBIT to COMM after %d s: comm %02x, activity %d"
              % (time.time() - t0, g[vc.UG_COMM], g[UG_ACTIVITY]))
        check(r[vc.RS_NEXT] == PRG_COMM and g[vc.UG_COMM] == COMM_ENDING
              and g[UG_ACTIVITY] == WON_LAST_BATTLE, "not the end")
        print("vicesam: the switches: prev %d (SLIDES 8)" % r[vc.RS_PREV])
        check(r[vc.RS_PREV] == PRG_SLIDES, "not through SLIDES")
        vc.cmd(s, "x")

        # 5. the outtakes, the credits, the title
        t1 = time.time()
        titles = set()
        skipped = False
        at = 0                          # (this COMM's keys so far)
        asked = [False, False]
        while time.time() - t1 < 600 * vc.SLOW:
            time.sleep(0.25)
            s = vc.connect()
            rows = vc.screen_rows(vc.mem(s, 0xC000, 1000))
            # a screen's title: words (not $C000 as another program
            # loads)
            t = rows[0].strip()
            if re.fullmatch(r"[A-Z(&][A-Za-z0-9 &.,'()/-]+", t) \
                    and len(re.findall(r"[A-Za-z]", t)) >= 3 \
                    and not re.search(r"(.)\1\1\1", t):
                titles.add(t)
            joined = " ".join(rows)
            if "Load Game" in joined:
                break
            # the disks: 2 for the credits, then the game's again
            for i, (ask, disk) in enumerate((("Insert disk 2", story),
                                             ("Insert disk 1", img))):
                if ask in joined and not asked[i]:
                    vs.attach(s, disk)
                    vs.script(s, clbl, [IN_FIRE], at)
                    at += 1
                    asked[i] = True
            # (the credits cut short once 8 of their screens were seen,
            # while a line of theirs is in the bottom row: their end
            # scrolls 25 blank lines first, so the key cannot outlive
            # them, the C64 stopped while it is looked at; a late key
            # answered the disk 1 prompt with disk 2 still in, and the
            # disk was then swapped during the load that followed)
            if len(titles) >= 8 and asked[0] and not skipped \
                    and rows[24].strip() and "Insert" not in joined:
                vs.script(s, clbl, [IN_FIRE], at)
                at += 1
                skipped = True
            vc.cmd(s, "x")
        else:
            check(False, "no title after the end")
        r = vs.state(s)
        print("vicesam: the title after %d s: game_ok %d, %d screens' "
              "titles seen" % (time.time() - t0, r[vc.RS_GAME_OK],
                               len(titles)))
        print("vicesam: the titles: %s" % "; ".join(sorted(titles)))
        check(r[vc.RS_GAME_OK] == 0 and len(titles) >= 8,
              "not the outtakes and the title")
        check(asked == [True, True], "the disks not asked for")
        vc.cmd(s, "x")
    finally:
        vc.stop(vice)
    if bad[0]:
        sys.exit("vicesam: %d failures" % bad[0])
    print("vicesam: all checks passed (%d s)" % (time.time() - t0))


if __name__ == "__main__":
    main()
