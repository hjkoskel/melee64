#!/usr/bin/env python3
"""viceslice.py - the vertical slice (make vice-slice, Phase 6's exit):
boot make uqm64_slice.d81 in VICE (PAL, warp, a 1581) and follow the
program switches over the remote monitor (res_state's next and prev,
g_uqm's star as each program starts):

  a new game: HYPER -> SOLARSYS (Sol), SOLARSYS -> ORBIT (the starbase),
  ORBIT -> COMM (its menu: the outfit's and the shipyard's check,
  SB_RUN_AUTO), COMM -> ORBIT -> SOLARSYS, out of Sol: HYPER, by the
  autopilot to Sol's neighbour (game/sstrip64.h TRIP_X, TRIP_Y):
  SOLARSYS there, out: HYPER, back: SOLARSYS (Sol)

Without hyperspace encounters (vice-camp has the campaign's battles):
in Sol, before the flight, HYPERSPACE_ENCOUNTER_EVENT is taken out of
the event queue (it adds itself again each day as it runs), the
encounter queue emptied.  The starbase's check: its CRC (res_battle.name 'S' 'B' lo hi) against
./test_starbase --auto 400.  Shots: SHOT_Outfit.png, SHOT_Shipyard.png,
SHOT_Starbase.png (COMM's screens), SHOT_hyper.png (the flight there),
SHOT_star.png, SHOT_star2.png (the neighbour's system, 2 and 4 s
after its screen is on, if still there), SHOT (Sol again); from Sol to
the neighbour's system at the C64's pace, the rest in warp.

usage: tools/viceslice.py D81 [SHOT.png]   (run from c64/)
"""

import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc               # noqa: E402  (its monitor, offsets)

(UG_STAR, UG_RU, UG_FUEL, UG_N_ESC) = vc.offsets(
    ["uqm_game.star", "uqm_game.res_units", "uqm_game.fuel",
     "uqm_game.n_escorts"])
(UG_N_EVENTS, UG_EV_HELD, UG_EVENTS, UG_N_ENC, UG_HYPER_CHECKS) = vc.offsets(
    ["uqm_game.n_events", "uqm_game.ev_held", "uqm_game.events",
     "uqm_game.n_enc", "uqm_game.hyper_checks"])
(UG_LOG, UG_SHIP) = vc.offsets(["uqm_game.log_x", "uqm_game.ship_x"])  # (log_y, autopilot_x, _y next)
EV_SIZE = 5                         # ev64 (day, month, year, func)
HYPERSPACE_ENCOUNTER_EVENT = 2
NAMES = ["melee", "battle", "starmap", "hyper", "solarsys", "orbit", "comm", "lander"]
SOL = (1752, 1450)
NEXT = (1806, 1507)                 # game/sstrip64.h TRIP_X, TRIP_Y
HYPER, SOLARSYS, ORBIT, COMM = 3, 4, 5, 6
# the slice: these switches in this order (others between: encounters)
WANT = [(HYPER, SOLARSYS, SOL), (SOLARSYS, ORBIT, SOL), (ORBIT, COMM, SOL),
        (COMM, ORBIT, SOL), (ORBIT, SOLARSYS, SOL), (SOLARSYS, HYPER, SOL),
        (HYPER, SOLARSYS, NEXT), (SOLARSYS, HYPER, NEXT),
        (HYPER, SOLARSYS, SOL)]


def u16(b, o):
    return b[o] | b[o + 1] << 8


def peace(s):
    """no hyperspace encounters: 1 when done (not while an event is
    being handled)"""
    g = vc.RES_GAME
    n, held = vc.mem(s, g + UG_N_EVENTS, 2)
    if held:
        return 0
    ev = vc.mem(s, g + UG_EVENTS, n * EV_SIZE)
    keep = [ev[i:i + EV_SIZE] for i in range(0, len(ev), EV_SIZE)
            if ev[i + 4] != HYPERSPACE_ENCOUNTER_EVENT]
    if len(keep) < n:
        vc.poke(s, g + UG_EVENTS, sum(keep, []))
        vc.poke(s, g + UG_N_EVENTS, [len(keep)])
    vc.poke(s, g + UG_N_ENC, [0])
    vc.poke(s, g + UG_HYPER_CHECKS, [0])
    print("viceslice: the encounters off (%d events, %d kept)"
          % (n, len(keep)))
    return 1


def main():
    d81 = sys.argv[1]
    shot = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else "slice.png")
    base = re.sub(r"\.png$", "", shot)
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", d81],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    bad = 0
    try:
        t0 = time.time()
        log, last, want, crc = [], None, 0, None
        t_sw = t_on = None
        shots, calm, slow = set(), 0, False
        while want < len(WANT) and time.time() - t0 < 900:
            # (often: ORBIT at the starbase, loaded fast, is back to
            # SOLARSYS in about half a second of warp)
            time.sleep(0.1)
            s = vc.connect()
            r = vc.mem(s, vc.RES_STATE, 96)
            if len(r) != 96 or r[0] != 0x55 or not r[vc.RS_GAME_OK]:
                vc.cmd(s, "x")
                continue
            g = vc.mem(s, vc.RES_GAME + UG_STAR, 4)
            star = (u16(g, 0), u16(g, 2))
            sw = (r[vc.RS_PREV], r[vc.RS_NEXT])
            if sw != last:
                last, t_sw, t_on = sw, time.time(), None
                e = vc.mem(s, vc.RES_GAME + UG_RU, 4) \
                    + vc.mem(s, vc.RES_GAME + UG_FUEL, 4) \
                    + vc.mem(s, vc.RES_GAME + UG_N_ESC, 1)
                log.append((sw[0], sw[1], star))
                print("viceslice: %5.1f s: %-8s -> %-8s star %4d,%4d  "
                      "RU %d fuel %d escorts %d"
                      % (time.time() - t0, NAMES[sw[0]], NAMES[sw[1]],
                         star[0], star[1], u16(e, 0),
                         u16(e, 4) | u16(e, 6) << 16, e[8]))
                if (sw[0], sw[1], star) == WANT[want]:
                    want += 1
                if sw == (COMM, ORBIT):
                    nm = r[vc.RS_U + vc.RB_NAME:vc.RS_U + vc.RB_NAME + 4]
                    if nm[:2] == [0x53, 0x42]:
                        crc = nm[2] | nm[3] << 8
            if os.environ.get("SLICE_DEBUG") and star == NEXT:
                a = vc.mem(s, vc.RES_GAME + UG_LOG, 12)
                q = vc.mem(s, vc.RES_GAME + UG_SHIP, 4)
                print("viceslice: %s->%s log %d,%d ap %d,%d ship %d,%d"
                      % (NAMES[sw[0]], NAMES[sw[1]], u16(a, 0), u16(a, 4),
                         u16(a, 8), u16(a, 10), u16(q, 0), u16(q, 2)))
            if not calm and sw == (HYPER, SOLARSYS) and star == SOL:
                calm = peace(s)
            if sw[1] == COMM:
                vc.cmd(s, "x")
                vc.watch_comm(shot, lambda q: q[vc.RS_NEXT] != COMM,
                              limit=120, titles=("Starbase",
                                                 "Outfit Starship",
                                                 "Shipyard"))
                continue
            # the flight there and the neighbour at the C64's pace (warp
            # off): shots 4 s and 1 s after the screen is on (the loader
            # blanks it)
            if t_on is None and slow and time.time() - t_sw > 1 \
                    and vc.mem(s, 0xD011, 1)[0] & 0x10:
                t_on = time.time()
            if sw == (SOLARSYS, HYPER) and star == SOL and want == 6 \
                    and not slow:
                vc.cmd(s, "warp off")
                slow = True
            if sw == (SOLARSYS, HYPER) and slow and t_on \
                    and time.time() - t_on > 4 and "hyper" not in shots:
                vc.cmd(s, 'screenshot "%s_hyper.png" 2' % base)
                shots.add("hyper")
            if sw == (HYPER, SOLARSYS) and star == NEXT and t_on \
                    and "star" not in shots and time.time() - t_on > 2:
                vc.cmd(s, 'screenshot "%s_star.png" 2' % base)
                shots.add("star")
            if sw == (HYPER, SOLARSYS) and star == NEXT and t_on \
                    and "star2" not in shots and time.time() - t_on > 4:
                vc.cmd(s, 'screenshot "%s_star2.png" 2' % base)
                shots.add("star2")
            if slow and sw == (SOLARSYS, HYPER) and star == NEXT:
                vc.cmd(s, "warp on")
                slow = False
            vc.cmd(s, "x")
        if want == len(WANT):
            time.sleep(8)               # (Sol's system drawn)
            s = vc.connect()
            vc.cmd(s, 'screenshot "%s" 2' % shot)
            print("viceslice: the slice done in %d s (warp)"
                  % (time.time() - t0))
        else:
            s = vc.connect()
            a = vc.mem(s, vc.RES_GAME + UG_LOG, 12)
            print("viceslice: the flagship at log %d, %d, the autopilot %d, %d"
                  % (u16(a, 0) | u16(a, 2) << 16, u16(a, 4) | u16(a, 6) << 16,
                     u16(a, 8), u16(a, 10)))
            print("viceslice: FAIL: the slice stopped at %d of %d: %s %s"
                  % (want, len(WANT), NAMES[WANT[want][0]],
                     NAMES[WANT[want][1]]))
            bad += 1
        host = subprocess.run(["./test_starbase", "--auto", "400"],
                              stdout=subprocess.PIPE,
                              universal_newlines=True).stdout
        hc = int(re.search(r"crc ([0-9a-f]{4})", host).group(1), 16)
        print("viceslice: the starbase: C64 %s, host %04x"
              % ("%04x" % crc if crc is not None else "none", hc))
        if crc != hc:
            print("viceslice: FAIL: the starbase's rules differ")
            bad += 1
        for t in ("Starbase", "Outfit Starship", "Shipyard"):
            if t not in vc.watch_comm.shots:
                print("viceslice: FAIL: no %s screen seen" % t)
                bad += 1
    finally:
        vc.stop(vice)
    print("viceslice: %s" % ("FAILED" if bad else "the slice passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
