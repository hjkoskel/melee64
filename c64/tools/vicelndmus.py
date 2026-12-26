#!/usr/bin/env python3
"""vicelndmus.py - the game's LANDER with its music in VICE (make
vice-lndmus; C64FULLUQMPORT.md section 7.16): the lander check's boot
(uqmbldp: LANDER first) with lander_m, the game's LANDER (MUS_MODE) that
takes its hand-over from the disk (LND_MUSCHK, as the check's).  It runs
with no one steering for SECONDS and is looked at once a second: the
frames go on (ld_frames) and the music plays (mus_busy).

usage: tools/vicelndmus.py D81 LANDER_LBL [SECONDS]   (run from c64/)
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc  # noqa: E402


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    d81, lbl = sys.argv[1:3]
    secs = int(sys.argv[3]) if len(sys.argv) > 3 else 20
    frames = vc.label(lbl, "_ld_frames")
    busy = vc.label(lbl, "_mus_busy")
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    bad = 0
    try:
        t0 = time.time()
        while True:                     # LANDER running: its frames
            time.sleep(1)
            s = vc.connect()
            r = vc.state(s)
            f = vc.mem(s, frames, 1)[0]
            vc.cmd(s, "x")
            if r[vc.RS_NEXT] == 7 and f:
                break
            if time.time() - t0 > 120:
                sys.exit("vicelndmus: LANDER never ran")
        print("vicelndmus: LANDER running after %d s" % (time.time() - t0))
        s = vc.connect()
        vc.cmd(s, "warp off")
        vc.cmd(s, "x")
        t1 = time.time()
        looks, playing, last = 0, 0, None
        moved = 0
        while time.time() - t1 < secs:
            time.sleep(1)
            s = vc.connect()
            f = vc.mem(s, frames, 1)[0]
            b = vc.mem(s, busy, 1)[0]
            looks += 1
            playing += b > 0
            moved += last is not None and f != last
            last = f
            vc.cmd(s, "x")
        print("vicelndmus: %d looks: the frames moved in %d, the music "
              "played in %d" % (looks, moved, playing))
        if moved < looks - 2:
            bad += 1
            print("vicelndmus: FAIL: the lander stopped")
        if playing < looks - 2:
            bad += 1
            print("vicelndmus: FAIL: no music")
        vc.cmd(s, 'screenshot "%s" 2' % os.path.abspath("SHOT_lndmus.png"))
        vc.cmd(s, "x")
    finally:
        vice.terminate()
        try:
            vice.wait(10)
        except subprocess.TimeoutExpired:
            vice.kill()
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
