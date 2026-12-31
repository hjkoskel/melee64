#!/usr/bin/env python3
"""vicelndmus.py - the game's LANDER with its music in VICE (make
vice-lndmus; C64FULLUQMPORT.md section 7.16): the lander check's boot
(uqmbldp: LANDER first) with lander_m, the game's LANDER (MUS_MODE) that
takes its hand-over from the disk (LND_MUSCHK, as the check's).  It runs
with no one steering for SECONDS and is looked at once a second: the
frames go on (ld_frames) and the music plays (mus_busy).  Unsteered,
the landing ends after a fixed time (the lander lost: a switch to
ORBIT), so the looks start soon after LANDER's frames do: no warp, and
its start looked for 4 times a second, as 3 looks in a row with the
frames counting at the screen's rate (before LANDER is in, the boot has
already made it the next program and its counter's byte holds anything;
in warp, the monitor's first connection alone was some game seconds,
and the looks' start varied with the loading's speed).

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
    hold = vc.label(lbl, "_mus_hold")
    pri = vc.label(lbl, "sfx_pri")
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    bad = 0
    try:
        t0 = time.time()
        prev, ticks = None, 0
        while True:                     # LANDER running: its frames
            time.sleep(0.25)
            s = vc.connect()
            r = vc.state(s)
            f = vc.mem(s, frames, 1)[0]
            vc.cmd(s, "x")
            ok = (r[vc.RS_NEXT] == 7 and prev is not None
                  and 5 <= (f - prev) & 255 <= 30)
            ticks = ticks + 1 if ok else 0
            prev = f
            if ticks == 3:
                break
            if time.time() - t0 > 180:
                sys.exit("vicelndmus: LANDER never ran")
        print("vicelndmus: LANDER running after %d s" % (time.time() - t0))
        t1 = time.time()
        looks, playing, last = 0, 0, None
        moved, fx, fx_seen, k = 0, 0, set(), 0
        while time.time() - t1 < secs:
            time.sleep(0.25)
            s = vc.connect()
            h = vc.mem(s, hold + 2, 1)[0]
            fx += h > 0
            if h:
                fx_seen.add(vc.mem(s, pri, 1)[0])
            k += 1
            if k % 4:
                vc.cmd(s, "x")
                continue
            f = vc.mem(s, frames, 1)[0]
            b = vc.mem(s, busy, 1)[0]
            looks += 1
            playing += b > 0
            moved += last is not None and f != last
            last = f
            vc.cmd(s, "x")
        print("vicelndmus: %d looks: the frames moved in %d, the music "
              "played in %d" % (looks, moved, playing))
        print("vicelndmus: a sound effect playing in %d of %d quick looks"
              " (effects %s)" % (fx, k, sorted(fx_seen)))
        if not fx:
            bad += 1
            print("vicelndmus: FAIL: no sound effects")
        if moved < looks - 2:
            bad += 1
            print("vicelndmus: FAIL: the lander stopped")
        if playing < looks - 2:
            bad += 1
            print("vicelndmus: FAIL: no music")
        vc.cmd(s, 'screenshot "%s" 2' % os.path.abspath("SHOT_lndmus.png"))
        vc.cmd(s, "x")
    finally:
        vc.stop(vice)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
