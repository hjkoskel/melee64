#!/usr/bin/env python3
"""vicemelee.py - SuperMelee from UQM64's title on the C64 (make
vice-melee; C64FULLUQMPORT.md section 7.1), in VICE:

  1. the game's disk (disk 1): the title, Super Melee (COMM's
     comm_script: Down, Down, Fire); its prompt for disk 2;
  2. disk 2 put in (the monitor's attach), fire: MELEE from disk 2, its
     mode screen with the way back;
  3. MELEE's menu (its melee_script): CPU vs CPU, fire, fire: MELEE64's
     BATTLE from disk 2 (its ships, race files and loading pictures
     there; battle_u: the ships warp in, b64_ship.hyper HYPER_WARP and
     the frames left, drawn yellow: warp_watch), its frames moving; a
     shot (SHOT_melee.png); its end, back
     to MELEE (up to 30 s with warp: the fleets are random), else cut
     short (the resident's switch, next MELEE, as its end does);
  4. back in MELEE; disk 1 put in; RUN/STOP (MELEE_STOP): the game's
     disk found, COMM's title again, no game.

usage: tools/vicemelee.py GAME_D81 STORY_D81 COMM_LBL MELEE_LBL BATTLE_LBL
(run from c64/)
"""
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc                # noqa: E402  (its monitor helpers)
import vicesave as vs                # noqa: E402

IN_DOWN, IN_LEFT, IN_FIRE = 0x02, 0x04, 0x10
MELEE_STOP = 0x80                    # game/game64.c
PRG_MELEE, PRG_BATTLE, PRG_COMM = 0, 1, 6
(RS_GAME_OK,) = vc.offsets(["res_state.game_ok"])

bad = [0]


def check(ok, what):
    if not ok:
        print("vicemelee: FAIL: %s" % what)
        bad[0] += 1


def screens(s):
    """the rows of both text screens ($C000, $C400: MELEE's menu is on
    either)"""
    return (vc.screen_rows(vc.mem(s, 0xC000, 1000))
            + vc.screen_rows(vc.mem(s, 0xC400, 1000)))


def wait_prg(prg, text=None, limit=120):
    """the program prg running (res_state.next), a text screen with a
    row that has text (any case); the monitor left stopped"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.5)
        s = vc.connect()
        r = vs.state(s)
        if r and r[vc.RS_NEXT] == prg:
            rows = screens(s)
            if text is None or any(text.lower() in ln.lower()
                                   for ln in rows):
                return s, r, rows
        vc.cmd(s, "x")
    s = vc.connect()
    r = vs.state(s)
    rows = screens(s)
    print("vicemelee: at %04x: next %s prev %s, the screen:%s"
          % (vs.pc(s), r and r[vc.RS_NEXT], r and r[vc.RS_PREV],
             "".join("\n    | " + ln for ln in rows if ln)))
    vc.cmd(s, 'screenshot "%s" 2' % os.path.abspath("SHOT_melee_fail.png"))
    vc.cmd(s, "x")
    sys.exit("vicemelee: no program %d with %r after %d s"
             % (prg, text, limit))


def warp_watch(s, blbl, prg):
    """the two ships' warp in, at BATTLE's draws (plat_flip_request: a
    breakpoint, BATTLE's code there checked; vicecamp.py flee_watch): the
    states seen each side, and any that was not yellow"""
    at = vc.label(blbl, "_plat_flip_request")
    gb = vc.label(blbl, "_g_battle")
    scol = vc.label(blbl, "_g_spr_col")
    code = open(prg, "rb").read()
    want = list(code[at - 0x0801 + 2:at - 0x0801 + 10])
    seen, wrong = [set(), set()], []
    vc.cmd(s, "break exec %04x" % at)
    t0 = time.time()
    draws = 0
    while time.time() - t0 < 120 and draws < 40:
        s.sendall(b"x\n")
        vc._running[0] = True
        out = vc._read(s, rb"Stop on", 60)
        vc._running[0] = False
        if "Stop on" not in out:
            break
        if vc.mem(s, at, 8) != want:
            continue                    # (not BATTLE yet)
        draws += 1
        col = vc.mem(s, scol, 2)
        for k in (0, 1):
            h = vc.mem(s, gb + 1344 + 26 * k + 18, 1)[0]
            if h & 0x80:
                seen[k].add(h)
                if col[k] & 15 != 7:
                    wrong.append((k, h, col[k] & 15))
        if draws > 20 and not any(h & 0x80 for h in vc.mem(
                s, gb + 1344 + 18, 27)[::26]):
            break
    vc.cmd(s, "delete")
    return seen, wrong


def main():
    d1, d2, clbl, mlbl, blbl = sys.argv[1:6]
    img1 = os.path.abspath("uqm64_ml.d81")
    img2 = os.path.abspath("uqm64s_ml.d81")
    shutil.copyfile(d1, img1)
    shutil.copyfile(d2, img2)
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img1],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        # 1. the title: Super Melee
        s, rows = vs.wait_screen("Load Game")
        check(any("Super Melee" in ln for ln in rows),
              "no Super Melee on the title")
        vs.script(s, clbl, [IN_DOWN, IN_DOWN, IN_FIRE])
        vc.cmd(s, "x")
        s, rows = vs.wait_screen("Insert disk 2")
        print("vicemelee: the prompt after %d s:%s" % (time.time() - t0,
              "".join("\n    | " + ln for ln in rows if ln)))

        # 2. disk 2, fire: MELEE
        vc.cmd(s, 'attach "%s" 8' % img2)
        # (after the first script's 3 keys: COMM's script_i is there)
        vc.poke(s, vc.label(clbl, "_comm_script") + 3, [IN_FIRE, 0])
        vc.cmd(s, "x")
        t1 = time.time()
        s, r, rows = wait_prg(PRG_MELEE, "BACK TO THE TITLE")
        print("vicemelee: MELEE after %d s: prev %d:%s"
              % (time.time() - t1, r[vc.RS_PREV],
                 "".join("\n    | " + ln for ln in rows if ln)))
        check(r[vc.RS_PREV] == PRG_COMM, "MELEE not from COMM")

        # 3. CPU vs CPU: BATTLE from disk 2
        vc.poke(s, vc.label(mlbl, "_melee_script"),
                [IN_DOWN, IN_FIRE, IN_FIRE, 0])
        vc.cmd(s, "x")
        t1 = time.time()
        s, r, rows = wait_prg(PRG_BATTLE)
        check(r[vc.RS_PREV] == PRG_MELEE, "BATTLE not from MELEE")
        seen, wrong = warp_watch(s, blbl, re.sub(r"\.lbl$", ".prg", blbl))
        print("vicemelee: the warp in: %d and %d states, %d not yellow"
              % (len(seen[0]), len(seen[1]), len(wrong)))
        check(len(seen[0]) >= 5 and len(seen[1]) >= 5 and not wrong,
              "the warp in (%s)" % wrong[:4])
        # its frames counting (the first ships may still load); with
        # warp and random fleets it may also end on its own soon, back to
        # MELEE (prev BATTLE), as it should
        frames = vc.label(blbl, "_frame_count")
        f0 = vc.mem(s, frames, 1)[0]
        f1, ended = f0, False
        for _ in range(40):
            vc.cmd(s, "x")
            time.sleep(0.5)
            s = vc.connect()
            r = vs.state(s)
            if r[vc.RS_NEXT] != PRG_BATTLE:
                ended = True
                break
            f1 = vc.mem(s, frames, 1)[0]
            if f1 != f0 and not any("loading" in ln.lower()
                                    for ln in screens(s)):
                break
        print("vicemelee: BATTLE after %d s: %s" % (
              time.time() - t1, "ended on its own (next %d prev %d)"
              % (r[vc.RS_NEXT], r[vc.RS_PREV]) if ended
              else "frame_count %d -> %d" % (f0, f1)))
        if ended:
            check(r[vc.RS_NEXT] == PRG_MELEE and r[vc.RS_PREV] == PRG_BATTLE,
                  "BATTLE did not go back to MELEE")
        else:
            check(f1 != f0, "the battle stopped")
            vc.cmd(s, 'screenshot "%s" 2'
                   % os.path.abspath("SHOT_melee.png"))
            # its end (one fleet gone): up to 30 s with warp
            t2 = time.time()
            while time.time() - t2 < 30:
                vc.cmd(s, "x")
                time.sleep(1)
                s = vc.connect()
                r = vs.state(s)
                if r[vc.RS_NEXT] != PRG_BATTLE:
                    ended = True
                    break
            print("vicemelee: %s after %d s more" % (
                  "its end (next %d prev %d)" % (r[vc.RS_NEXT],
                                                 r[vc.RS_PREV])
                  if ended else "no end, cut short", time.time() - t2))
            check(not ended or (r[vc.RS_NEXT] == PRG_MELEE
                                and r[vc.RS_PREV] == PRG_BATTLE),
                  "BATTLE's end did not go back to MELEE")
            # (cut short: the switch, as its end goes back to MELEE;
            # never while a ship's files load, the drive in the middle of
            # one: in BATTLE's code, below the resident block, no
            # "loading" screen)
            for _ in range(0 if ended else 100):
                p = vs.pc(s)
                r = vs.state(s)
                if r[vc.RS_NEXT] != PRG_BATTLE:
                    break               # (it ended meanwhile)
                if 0x0801 <= p < vc.RES_SWITCH and not any(
                        "loading" in ln.lower() for ln in screens(s)):
                    vc.poke(s, vc.RES_STATE + vc.RS_NEXT, [PRG_MELEE])
                    vc.poke(s, vc.RES_STATE + vc.RS_PREV, [PRG_BATTLE])
                    vc.cmd(s, "r pc = %04x" % vc.RES_SWITCH)
                    break
                vc.cmd(s, "x")
                time.sleep(0.2)
                s = vc.connect()
            else:
                if not ended:
                    sys.exit("vicemelee: BATTLE always loading")
        vc.cmd(s, "x")

        # 4. MELEE again (its mode screen after a battle's end, its start
        # screen after one cut short); disk 1; Left (the mode screen, or
        # the music there), RUN/STOP: the title
        s, r, rows = wait_prg(PRG_MELEE, "M E L E E   6 4")
        check(r[vc.RS_PREV] == PRG_BATTLE, "MELEE not from BATTLE")
        vc.cmd(s, 'attach "%s" 8' % img1)
        vc.poke(s, vc.label(mlbl, "_melee_script"),
                [IN_LEFT, MELEE_STOP, 0])
        vc.cmd(s, "x")
        t1 = time.time()
        s, rows = vs.wait_screen("Load Game")
        r = vs.state(s)
        print("vicemelee: the title again after %d s: prev %d, game_ok %d"
              % (time.time() - t1, r[vc.RS_PREV], r[RS_GAME_OK]))
        check(r[vc.RS_PREV] == PRG_MELEE and r[RS_GAME_OK] == 0,
              "not the title from MELEE")
        vc.cmd(s, "x")
    finally:
        vc.stop(vice)
    print("vicemelee: %s (%d s)" % ("all checks passed" if not bad[0]
                                    else "%d failures" % bad[0],
                                    time.time() - t0))
    sys.exit(1 if bad[0] else 0)


if __name__ == "__main__":
    main()
