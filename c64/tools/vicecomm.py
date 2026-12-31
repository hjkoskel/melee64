#!/usr/bin/env python3
"""vicecomm.py - the dialogue on the C64 against the host's (make
vice-comm): boot uqm64_c.d81 in VICE (PAL, warp, a 1581), whose COMM
program is COMM_AUTO's (game/main_comm.c): each of the 27 scripts from
a new game, its overlay and its text banks loaded from the disk, the
responses picked by rule; each one's checksum of all that was said and
offered (and the picks) and its turns in g_comm_out, then 'C' 'M'.
They must equal `test_commwalk --auto`'s: cc65's build of the scripts
and of the runtime, the packed text and the loading say what the host
says.

usage: tools/vicecomm.py D81 COMM_T_LBL WALKER CONTENT  (run from c64/)
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc               # noqa: E402  (the monitor's helpers)

N = 27


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    d81, lbl, walker, content = sys.argv[1:]
    host = subprocess.run([walker, "--auto", content], check=True,
                          stdout=subprocess.PIPE, universal_newlines=True,
                          env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
                          ).stdout.split("\n")
    want = []
    for line in host:
        f = line.split()
        if len(f) >= 4:
            want.append((f[1], int(f[2], 16), int(f[3])))
    if len(want) != N:
        sys.exit("vicecomm: the walker gave %d scripts" % len(want))
    out = vc.label(lbl, "_g_comm_out")

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        t0 = time.time()
        while True:
            time.sleep(3)
            s = vc.connect()
            r = vc.mem(s, out, 2 + N * 4)
            if len(r) == 2 + N * 4 and r[0] == 0x43 and r[1] == 0x4D:
                break
            vc.cmd(s, "x")
            if time.time() - t0 > 900:
                sys.exit("vicecomm: the C64 run did not finish")
        print("vicecomm: done after %d s (warp)" % (time.time() - t0))
        bad = 0
        for i, (name, crc, turns) in enumerate(want):
            c = r[2 + i * 4] | r[3 + i * 4] << 8
            t = r[4 + i * 4] | r[5 + i * 4] << 8
            ok = c == crc and t == turns
            bad += not ok
            print("%2d %-12s C64 %04x %3d  host %04x %3d  %s"
                  % (i, name, c, t, crc, turns, "ok" if ok else "DIFFERS"))
        print("vicecomm: %d of %d scripts as the host's" % (N - bad, N))
        return 1 if bad else 0
    finally:
        vc.stop(vice)


if __name__ == "__main__":
    sys.exit(main())
