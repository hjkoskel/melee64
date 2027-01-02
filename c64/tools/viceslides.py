#!/usr/bin/env python3
"""viceslides.py - the intro on the C64, from the story disk (make
vice-slides, C64FULLUQMPORT.md Phase 9): the game's D81 in VICE (PAL,
warp, a 1581 with its true drive), the story disk (uqm64s.d81) put in
the drive when SLIDES asks for it.  The harness is tools/vicesave.py's.

  1. the title: New Game; the switch to SLIDES caught: the intro
     (RSL_INTRO), back to HYPER, no test's flags;
  2. SLIDES: the story disk asked for (the script not on the game's
     disk); the story disk attached (the monitor's attach), fire;
  3. the intro: looked at each second: the pictures (the bitmap's
     first bytes) and the subtitles (the text rows) seen, until the
     game's disk is asked for;
  4. the game's disk attached, fire: the switch to HYPER (prev SLIDES).

--final: the ending's slides instead (the hand-over made RSL_FINAL's;
on to HYPER after them all the same): its pictures and words.

usage: tools/viceslides.py [--final] GAME_D81 STORY_D81 COMM_LBL
       SLIDES_LBL [SHOT]
(run from c64/)
"""
import os
import shutil
import sys
import subprocess
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc                # noqa: E402
import vicesave as vs                # noqa: E402

RES_STATE = vc.RES_STATE
IN_FIRE = vs.IN_FIRE
PRG_HYPER, PRG_SLIDES = 3, 8
RSL_INTRO, RSL_FINAL = 0, 1
SCR, BITMAP = 0xC400, 0xE000
TEXT_ROW = 22

bad = [0]


def check(ok, what):
    if not ok:
        print("viceslides: FAIL: %s" % what)
        bad[0] += 1


def rows(s):
    return vc.screen_rows(vc.mem(s, SCR, 1000))


def wait_text(words, limit=120):
    """SLIDES's text screen with a row that has words: the monitor left
    stopped there"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.5)
        s = vc.connect()
        r = vs.state(s)
        if r and r[vc.RS_NEXT] == PRG_SLIDES and vs.pc(s) < 0xB200:
            if any(words in ln for ln in rows(s)):
                return s
        vc.cmd(s, "x")
    sys.exit("viceslides: no %r" % words)


def subtitles(path):
    """the script's subtitles (tools/mkslides.py), each as the test sees
    it: its rows joined with " / " """
    b = open(path, "rb").read()[2:]
    out, i = set(), 0
    while i < len(b) and b[i]:
        op = b[i]
        i += 1
        if op in (1, 11, 12):       # DRAW, MUSIC, ANIM: a byte
            i += 1
        elif op in (2, 3, 5, 6, 7):
            i += 2
        elif op == 8:
            n, rows = b[i], []
            i += 1
            for _ in range(n):
                j = b.index(0, i)
                rows.append("".join(
                    chr(c + 0x20) if 0x41 <= c <= 0x5A else
                    chr(c - 0x80) if 0xC1 <= c <= 0xDA else chr(c)
                    for c in b[i:j]))
                i = j + 1
            out.add(" / ".join(rows))
    return out


def swap(s, d81, fire):
    """a disk put in the drive (the monitor's attach), a second for the
    drive to see it (as a player would take), then fire"""
    vc.cmd(s, 'attach "%s" 8' % d81)
    vc.cmd(s, "x")
    time.sleep(1)
    s = vc.connect()
    fire(s)
    vc.cmd(s, "x")
    return s


def main():
    args = sys.argv[1:]
    final = args[:1] == ["--final"]
    if final:
        args = args[1:]
    d81, story, clbl, slbl = args[:4]
    shot = os.path.abspath(args[4] if len(args) > 4 else "slides.png")
    said = subtitles(os.path.join("data", "slides", "sf" if final else "si"))
    img = os.path.abspath("uqm64_sl.d81")
    shutil.copyfile(d81, img)
    story = os.path.abspath(story)
    script = vc.label(slbl, "_sl_script")
    # (tools/vicerec.py: at the C64's pace, with its sound)
    pace = ["+warp", "-sound", "-sounddev", "pulse", "-soundrate", "44100",
            "-soundbufsize", "150", "-VICIIfilter", "0",
            "+VICIIshowstatusbar"] if vc.RECORD else ["-warp", "+sound"]
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default"] + pace + ["-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    presses = [0]

    def fire(s):
        # (sl_script is read on from where it was: each press after the
        # last)
        vc.poke(s, script + presses[0], [IN_FIRE, 0])
        presses[0] += 1

    try:
        # 1. the title: New Game
        s, _ = vs.wait_screen("Load Game")
        orig = vs.trap(s)
        vs.script(s, clbl, [IN_FIRE])
        vc.cmd(s, "x")
        s, r, g = vs.wait_switch(orig, PRG_SLIDES)
        u = r[vc.RS_U:]
        print("viceslides: COMM to SLIDES after %d s: which %d, back %d, "
              "flags %d" % (time.time() - t0, u[0], u[1], u[2]))
        check(u[0] == RSL_INTRO and u[1] == PRG_HYPER and u[2] == 0,
              "not the intro's hand-over")
        if final:
            vc.poke(s, RES_STATE + vc.RS_U, [RSL_FINAL])
        vc.cmd(s, "x")

        # 2. the story disk asked for: put in, fire
        s = wait_text("story disk")
        print("viceslides: asked for the story disk after %d s"
              % (time.time() - t0))
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_ask.png"))
        s = swap(s, story, fire)

        # 3. the intro
        pics, subs = set(), []
        busy = vc.label(slbl, "_mus_busy")
        music = [0, 0]                  # looks with the music playing, all
        t1 = time.time()
        n_shot = 0
        spr = 0             # looks with sprites (the ending's animations)
        while time.time() - t1 < 300 * (3 if vc.RECORD else 1):
            time.sleep(1)
            s = vc.connect()
            rs = rows(s)
            if any("game disk" in ln for ln in rs):
                break
            split = vc.mem(s, vc.label(slbl, "_sl_split"), 1)[0]
            if vc.mem(s, 0xD015, 1)[0]:
                if spr < 6:
                    vc.cmd(s, 'screenshot "%s" 2'
                           % (shot[:-4] + "_anim%d.png" % spr))
                spr += 1
            music[0] += vc.mem(s, busy, 1)[0] > 0
            music[1] += 1
            if split:
                b = bytes(vc.mem(s, BITMAP + 320 * 10, 64))
                if any(b) and b not in pics:
                    pics.add(b)
                    if n_shot < 3:
                        vc.cmd(s, 'screenshot "%s" 2'
                               % (shot[:-4] + "_%d.png" % n_shot))
                        n_shot += 1
                t = " / ".join(ln.strip() for ln in rs[TEXT_ROW:]
                               if ln.strip())
                if t and (not subs or subs[-1] != t):
                    subs.append(t)
            vc.cmd(s, "x")
        else:
            check(False, "the intro did not end")
        print("viceslides: the presentation over after %d s: %d pictures, %d "
              "subtitles seen:%s" % (time.time() - t1, len(pics), len(subs),
                                     "".join("\n    | " + t for t in subs)))
        print("viceslides: sprites in %d looks" % spr)
        check(len(pics) >= (3 if final else 4), "too few pictures")
        if final:
            check(spr >= 2, "the victory's animations not seen")
        check(len(subs) >= 6, "too few subtitles")
        # (the script's MUSIC: its tune plays on to the end; not at the
        # first looks, before the opcode)
        print("viceslides: the music playing in %d of %d looks"
              % (music[0], music[1]))
        check(music[0] * 2 >= music[1], "no music")
        # (a look while a subtitle is being drawn sees its start)
        wrong = [t for t in subs if not any(x.startswith(t) for x in said)]
        check(not wrong, "not the script's subtitles: %s" % wrong)

        # 4. the game's disk again: fire, HYPER
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_back.png"))
        orig = vs.trap(s)
        s = swap(s, img, fire)
        s, r, g = vs.wait_switch(orig, PRG_HYPER)
        print("viceslides: SLIDES to HYPER after %d s: prev %d, game_ok %d"
              % (time.time() - t0, r[vc.RS_PREV], r[vc.RS_GAME_OK]))
        check(r[vc.RS_PREV] == PRG_SLIDES and r[vc.RS_GAME_OK] == 0,
              "not the new game's hand-over")
        vc.cmd(s, "x")
    finally:
        vc.stop(vice)
    if bad[0]:
        sys.exit("viceslides: %d failures" % bad[0])
    print("viceslides: all checks passed (%d s)" % (time.time() - t0))


if __name__ == "__main__":
    main()
