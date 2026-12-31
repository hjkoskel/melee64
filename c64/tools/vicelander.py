#!/usr/bin/env python3
"""vicelander.py - the lander on the C64 against the host (make
vice-lander): boot uqm64_l.d81 in VICE (PAL, warp, a 1581), whose boot
starts the LANDER program's check (main_lander.c LND_RCHK): it takes the
hand-over lndho (test_lander -o: a world, the game's seed and crew),
makes the map with the overlay lndtopo, loads the sprites, and lands with
game/lndauto64.c playing; then 'L' 'N' and its results in g_lnd_out.
Compared with test_lander's on the same world (-w, -v: each step's
checksum):

  - the steps, the final checksum (game/lander64.c lnd_checksum), the
    crew, the minerals and the bio brought back;
  - the checksum of each 32nd step on the way;
  - the map's sum (game/lnddraw64.c's characters of the map's rows,
    game/topo64.c's on the C64, from the overlay).

Screenshots on the way (SHOT_lander1.png ..., if SHOT is given: its
name with 1, 2, ...).

usage: tools/vicelander.py D81 LBL TEST_LANDER STAR PLANET MOON [SHOT]
(run from c64/)
"""
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc  # noqa: E402

CLOCK = 985248.0                        # the PAL C64's cycles a second

LIMIT = 600                         # seconds of warp at most
MARKS = 64


def host(test, world):
    out = subprocess.check_output(
        [test, "-w"] + world + ["-v", "-p", "/dev/null"]).decode()
    steps = dict((int(m.group(1)), int(m.group(2), 16)) for m in
                 re.finditer(r"^  (\d+) ([0-9a-f]{4})$", out, re.M))
    msum = int(re.search(r"the surface's map: ([0-9a-f]{4})", out).group(1),
               16)
    m = re.search(r": +(\d+) steps, crew +(\d+), minerals +(\d+), "
                  r"bio +(\d+), .*, ([0-9a-f]{4})$", out, re.M)
    if not m:
        sys.exit("vicelander: no landing from %s:\n%s" % (test, out))
    return dict(steps=int(m.group(1)), crew=int(m.group(2)),
                minerals=int(m.group(3)), bio=int(m.group(4)),
                sum=int(m.group(5), 16), map=msum, marks=steps,
                line=[l for l in out.split("\n") if l.startswith("star")][0])


def main():
    args = sys.argv[1:]
    if len(args) < 6:
        sys.exit(__doc__)
    d81, lbl, test = args[0], args[1], args[2]
    world = args[3:6]
    shot = os.path.abspath(args[6]) if len(args) > 6 else None
    ref = host(test, world)
    print("vicelander: the host: %s, the map %04x" % (ref["line"],
                                                     ref["map"]))
    out_at = vc.label(lbl, "_g_lnd_out")

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    bad = 0
    try:
        t0 = time.time()
        n_shot = 0
        while True:
            time.sleep(3)
            s = vc.connect()
            o = vc.mem(s, out_at, 12 + MARKS * 2)
            if len(o) >= 2 and o[0] == 0x4C and o[1] == 0x4E:
                break
            if shot and n_shot < 4 and time.time() - t0 > 6 + 4 * n_shot:
                n_shot += 1
                f = shot.replace(".png", "%d.png" % n_shot)
                vc.cmd(s, 'screenshot "%s" 2' % f)
            vc.cmd(s, "x")
            if time.time() - t0 > LIMIT:
                sys.exit("vicelander: no result in %d s" % LIMIT)
        print("vicelander: the C64's result after %d s" % (time.time() - t0))
        n = o[2] | o[3] << 8
        got = dict(steps=n - 1, map=o[4] | o[5] << 8, sum=o[6] | o[7] << 8,
                   crew=o[8], minerals=o[9], bio=o[10])
        for k in ("steps", "map", "sum", "crew", "minerals", "bio"):
            ok = got[k] == ref[k]
            bad += not ok
            print("  %-9s C64 %5d  host %5d%s" % (k, got[k], ref[k],
                                                  "" if ok else "  DIFFER"))
        marks = 0
        for k in range(1, MARKS + 1):
            step = k * 32
            if step > ref["steps"]:
                break
            c = o[10 + 2 * k] | o[11 + 2 * k] << 8
            marks += 1
            if c != ref["marks"][step]:
                bad += 1
                print("  step %d: C64 %04x, host %04x  DIFFER"
                      % (step, c, ref["marks"][step]))
        print("  %d marks on the way compared" % marks)
        r = vc.mem(s, vc.label(lbl, "_g_lnd_rate"), 10)
        dr, fr, lost = r[0] | r[1] << 8, r[2] | r[3] << 8, r[4] | r[5] << 8
        cp, same = r[6] | r[7] << 8, r[8] | r[9] << 8
        print("vicelander: the view copied in %d of %d draws; the one "
              "shown kept in %d (its view)" % (cp, dr, same))
        c = vc.mem(s, vc.label(lbl, "_g_lnd_cyc"), 16)
        chk, stc, drc = (int.from_bytes(bytes(c[i:i + 4]), "little")
                         for i in (0, 4, 8))
        secs = fr / 50.0
        game = secs - chk / CLOCK
        print("vicelander: %d frames drawn in %.1f s: %.1f Hz, %.1f steps "
              "a second; the steps fell behind %d times"
              % (dr, secs, dr / secs, n / secs, lost))
        print("vicelander: a step %d cycles, a draw %d (without the wait); "
              "the check's own %d a step: without them %.1f Hz, %.1f steps "
              "a second (35 the game's)"
              % (stc / max(n, 1), drc / max(dr, 1), chk / max(n, 1),
                 dr / game, n / game))
    finally:
        vc.stop(vice)
    print("vicelander: %s" % ("all match" if not bad else
                              "%d differences" % bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
