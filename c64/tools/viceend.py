#!/usr/bin/env python3
"""viceend.py - COMM's reports and the end on the C64 (make vice-end,
C64FULLUQMPORT.md Phase 9): the game's D81 (it boots COMM: the title)
and a save disk with a saved game in slot 0 (test_save -w hyper), in VICE (PAL, warp, a
1581 with its true drive).  The harness is tools/vicesave.py's
(res_switch caught as a loop, the keys poked into comm_script).

  1. the title: Load Game, slot 0; the switch to HYPER caught and made
     COMM's, with two reports queued (COMM_REPORT, g_res.u.lrep: the
     Androsynth ruins' second, the Sun Device's), back to ORBIT;
  2. COMM: "Lander Report", each report's first words on the screen;
     then the switch to ORBIT, prev COMM, g_uqm.comm still COMM_REPORT,
     the DiscoveryString handed back (disc_after, index_after);
  3. that switch made COMM's again, the end (COMM_ENDING; a test's
     RBF_AUTO: no waits): the 15 outtakes (WON_LAST_BATTLE), disk 2
     asked for and put in (the credits are there), the credits rolled
     (fire ends them), the game disk asked for again and put in, then
     the title (no game).

usage: tools/viceend.py GAME_D81 STORY_D81 COMM_LBL [SHOT.png]
(run from c64/)
"""
import os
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
COMM_REPORT, COMM_ENDING = 0xFC, 0xFB
WON_LAST_BATTLE = 5
PRG_ORBIT, PRG_COMM = 5, 6
RBF_AUTO = 2
DISC_ANDROSYNTH_RUINS, DISC_SUN_DEVICE = 1, 15
(LR_N, LR_DISC, LR_INDEX, LR_AFTER, LR_IAFTER) = vc.offsets(
    ["res_lrep.n", "res_lrep.disc", "res_lrep.index", "res_lrep.disc_after",
     "res_lrep.index_after"])
(UG_ACTIVITY,) = vc.offsets(["uqm_game.activity"])

bad = [0]


def check(ok, what):
    if not ok:
        print("viceend: FAIL: %s" % what)
        bad[0] += 1


def redirect(s, comm, lrep=None, flags=0):
    """the switch caught: to COMM instead, g_uqm.comm, the reports, back
    to ORBIT"""
    u = RES_STATE + vc.RS_U
    vc.poke(s, RES_STATE + vc.RS_NEXT, [PRG_COMM])
    vc.poke(s, RES_GAME + vc.UG_COMM, [comm])
    vc.poke(s, u + vc.RB_BACK, [PRG_ORBIT])
    vc.poke(s, u + vc.RB_FLAGS, [flags])
    if lrep:
        n, disc, index, after = lrep
        vc.poke(s, u + LR_N, [n])
        vc.poke(s, u + LR_DISC, disc)
        vc.poke(s, u + LR_INDEX, index)
        vc.poke(s, u + LR_AFTER, list(after))


def main():
    d81, sd81, clbl = sys.argv[1:4]
    shot = os.path.abspath(sys.argv[4] if len(sys.argv) > 4 else "end.png")
    tmp = tempfile.mkdtemp(prefix="viceend")
    img = os.path.abspath("uqm64_end.d81")
    shutil.copyfile(d81, img)
    story = os.path.join(tmp, "story.d81")
    shutil.copyfile(sd81, story)
    s0, ix = os.path.join(tmp, "s0.prg"), os.path.join(tmp, "ix.prg")
    subprocess.run(["./test_save", "-w", "hyper", s0, ix], check=True,
                   stdout=subprocess.DEVNULL)
    saves = vs.save_disk(tmp, [(s0, "uqmsave.0"), (ix, "uqmsaves")])

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        # 1. the title: Load Game, slot 0; HYPER's switch made COMM's
        s, rows = vs.wait_screen("Load Game")
        orig = vs.title_load(s, clbl, img, saves)
        s, r, g = vs.wait_switch(orig, 3)
        redirect(s, COMM_REPORT, (2, [DISC_ANDROSYNTH_RUINS,
                 DISC_SUN_DEVICE, 0, 0], [1, 0, 0, 0], (0, 0)))
        vc.cmd(s, "x")

        # 2. the reports (the next switch caught: armed once COMM runs)
        s, rows = vs.wait_screen("Lander Report")
        orig = vs.trap(s)
        t1 = time.time()
        while time.time() - t1 < 60 and not any(
                "REPORT" in ln.upper() for ln in rows[2:]):
            vc.cmd(s, "x")
            time.sleep(1)
            s = vc.connect()
            rows = vc.screen_rows(vc.mem(s, 0xC000, 1000))
        print("viceend: the first report after %d s:%s" % (
            time.time() - t0, "".join("\n    | " + ln for ln in rows
                                      if ln.strip())))
        text = " ".join(rows)
        check("REPORT FROM SURFACE" in text.upper(), "not a report")
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_report.png"))
        # a page each look, until the switch to ORBIT
        seen_sun = False
        presses = 0
        t1 = time.time()
        while time.time() - t1 < 120:
            rows = vc.screen_rows(vc.mem(s, 0xC000, 1000))
            seen_sun = seen_sun or any("MYCON" in ln.upper()
                                       for ln in rows)
            if vs.pc(s) in (vc.RES_SWITCH, vc.RES_SWITCH + 1,
                            vc.RES_SWITCH + 2):
                break
            # (comm_script is read on from where it was: each press
            # after the last)
            vc.poke(s, vc.label(clbl, "_comm_script") + presses,
                    [IN_FIRE, 0])
            presses += 1
            vc.cmd(s, "x")
            time.sleep(1.5)
            s = vc.connect()
        print("viceend: the Sun Device's report seen: %s" % seen_sun)
        check(seen_sun, "no second report")
        vc.cmd(s, "x")
        s, r, g = vs.wait_switch(orig, PRG_ORBIT)
        u = r[vc.RS_U:]
        print("viceend: to ORBIT after %d s: prev %d, comm %02x, after "
              "%d.%d" % (time.time() - t0, r[vc.RS_PREV], g[vc.UG_COMM],
                         u[LR_AFTER], u[LR_IAFTER]))
        check(r[vc.RS_PREV] == PRG_COMM and g[vc.UG_COMM] == COMM_REPORT,
              "not back from the reports")

        # 3. the end
        redirect(s, COMM_ENDING, flags=RBF_AUTO)
        vc.cmd(s, "x")
        t1 = time.time()
        titles = set()
        # the keys of this COMM: disk 2 in, the credits ended, disk 1 in
        asked = [False, False]
        credits = False
        while time.time() - t1 < 900:
            time.sleep(0.25)            # (the outtakes go by fast: ~0.5 s
            s = vc.connect()            # each in warp)
            rows = vc.screen_rows(vc.mem(s, 0xC000, 1000))
            if rows[0].strip():
                titles.add(rows[0].strip())
            joined = " ".join(rows)
            if "Load Game" in joined and len(titles) > 3:
                break
            if "Insert disk 2" in joined and not asked[0]:
                print("viceend: disk 2 asked for after %d s"
                      % (time.time() - t1))
                vs.attach(s, story)
                vs.script(s, clbl, [IN_FIRE], 0)
                asked[0] = True
            if "CORE TEAM" in joined.upper() and not credits:
                vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] +
                                                 "_credits.png"))
                vs.script(s, clbl, [IN_FIRE], 1)
                credits = True
            if "Insert disk 1" in joined and not asked[1]:
                print("viceend: disk 1 asked for after %d s"
                      % (time.time() - t1))
                vs.attach(s, img)
                vs.script(s, clbl, [IN_FIRE], 2)
                asked[1] = True
            vc.cmd(s, "x")
        else:
            check(False, "no title after the end")
        r = vs.state(s)
        g = vc.mem(s, RES_GAME, UG_ACTIVITY + 2)
        print("viceend: the title after the end, %d s: game_ok %d, "
              "activity %d; the screens' titles seen: %s"
              % (time.time() - t1, r[vc.RS_GAME_OK], g[UG_ACTIVITY],
                 ", ".join(sorted(titles))))
        check(r[vc.RS_GAME_OK] == 0, "a game after the end")
        check(asked == [True, True], "the disks not asked for")
        check(credits, "no credits")
        check(len(titles) >= 10, "too few outtakes")
        vc.cmd(s, 'screenshot "%s" 2' % shot)
        vc.cmd(s, "x")
    finally:
        vice.terminate()
        try:
            vice.wait(5)
        except subprocess.TimeoutExpired:
            vice.kill()
    if bad[0]:
        sys.exit("viceend: %d failures" % bad[0])
    print("viceend: all checks passed (%d s)" % (time.time() - t0))


if __name__ == "__main__":
    main()
