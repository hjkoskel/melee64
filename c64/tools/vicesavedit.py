#!/usr/bin/env python3
"""vicesavedit.py - a save disk the save disk editor made (savedit/, its
page driven by tools/saveditui.js) loaded by the game (make
vice-savedit): the title's Load Game with that disk in, its first used
slot (slot 3: Sol's system, RU, names, flags, an escort and a fleet
changed through the page), the switch to the program its header names
caught, and the game in memory there compared with the block the editor
wrote, byte for byte.

usage: tools/vicesavedit.py GAME_D81 SAVE_D81 COMM_LBL   (from c64/)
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


def read_file(img, name, tmp):
    out = os.path.join(tmp, name + ".prg")
    subprocess.run(["c1541", "-attach", img, "-read", name, out],
                   check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return open(out, "rb").read()


def main():
    game_d81, save_d81, clbl = sys.argv[1:4]
    tmp = tempfile.mkdtemp(prefix="vicesavedit")
    img = os.path.abspath(os.path.join(tmp, "game.d81"))
    saves = os.path.abspath(os.path.join(tmp, "saves.d81"))
    shutil.copyfile(game_d81, img)
    shutil.copyfile(save_d81, saves)
    ix = read_file(saves, "uqmsaves", tmp)
    slot = next(i for i in range(6) if ix[5 + 32 * i])
    f = read_file(saves, "uqmsave.%d" % slot, tmp)
    block, prg = vs.unpack(f), f[2 + 3]
    print("vicesavedit: the editor's disk: slot %d listed first, its "
          "file %d bytes, to go on in program %d" % (slot + 1, len(f), prg))
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        s, rows = vs.wait_screen("Load Game")
        orig = vs.title_load(s, clbl, img, saves)
        s, r, g = vs.wait_switch(orig, prg)
        print("vicesavedit: loaded, to program %d after %d s; the game "
              "against the editor's block: %s"
              % (prg, time.time() - t0, vs.diff(g, block)))
        vs.check(g == block, "the game loaded is not the editor's block")
        vs.check(r[vc.RS_GAME_OK], "the game not marked good")
        vc.cmd(s, "x")
    finally:
        vice.terminate()
        try:
            vice.wait(5)
        except subprocess.TimeoutExpired:
            vice.kill()
        shutil.rmtree(tmp, ignore_errors=True)
    print("vicesavedit: %s (%d s)" % ("FAILED" if vs.bad[0] else
                                     "all checks passed", time.time() - t0))
    return 1 if vs.bad[0] else 0


if __name__ == "__main__":
    sys.exit(main())
