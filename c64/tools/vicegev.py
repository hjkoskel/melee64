#!/usr/bin/env python3
"""vicegev.py - the rare game events' files on the C64 (make vice-gev):
HYPER and SOLARSYS keep the frequent events (game/gameev64.c) and load
the rest (game/gameevr64.c: gev/gevh, gev/gevs, tools/mkgev.sh) when one
falls due.  For each, the game's D81 and a save disk with a game in slot 0
(test_save -w hyper: hyperspace by Sol; -w sol: Sol's system, at its
edge), in VICE (PAL, warp, a 1581); the harness is tools/vicesave.py's
(res_switch caught as a loop).

  1. the title: Load Game, slot 0; at the switch to the program the
     soonest event made YEHAT_REBEL_EVENT, due tomorrow;
  2. the day comes as the ship flies: the program loads its file and
     runs the event: the royal Yehat's strength down to 2/3, the
     rebels' the same, at (5150, 0) (gameev.c), the event off the queue;
  3. the program still flies, its screen on again ($D011's bit 4) and
     drawn again (a shot: SHOT_gev_<scenario>.png, the panel's CREW,
     FUEL and ESCORTS lines with it);
  4. the music plays on after the load: SOLARSYS's (UQM's space tune),
     HYPER's (its hyperspace tune, a file in the events' slot: loaded
     again after the events' file, mus_in 1): the player not paused,
     its voices on, their streams or countdowns moving.

usage: tools/vicegev.py GAME_D81 COMM_LBL HYPER_LBL SOLARSYS_LBL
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

RES_GAME = vc.RES_GAME
IN_DOWN, IN_FIRE = vs.IN_DOWN, vs.IN_FIRE
PRG_HYPER, PRG_SOLARSYS = 3, 4
YEHAT_SHIP, YEHAT_REBEL_SHIP = 11, 22           # data/fleet64.h
YEHAT_REBEL_EVENT = 15                          # game/gstate64.h
(UG_DAY, UG_MONTH, UG_YEAR, UG_N_EVENTS, UG_EVENTS, UG_FLEET, EV_DAY,
 EV_MONTH, EV_YEAR, EV_FUNC, FL_STRENGTH, FL_X, FL_Y) = vc.offsets(
    ["uqm_game.day_index", "uqm_game.month_index", "uqm_game.year_index",
     "uqm_game.n_events", "uqm_game.events", "uqm_game.fleet",
     "ev64.day_index", "ev64.month_index", "ev64.year_index",
     "ev64.func_index", "fleet64.actual_strength", "fleet64.loc_x",
     "fleet64.loc_y"])
FLEET_SIZE = 22                                 # sizeof (fleet64)


def u16(b, o):
    return b[o] | b[o + 1] << 8


def i16(b, o):
    v = u16(b, o)
    return v - 0x10000 if v & 0x8000 else v


def fleet(g, i):
    o = UG_FLEET + i * FLEET_SIZE
    return u16(g, o + FL_STRENGTH), i16(g, o + FL_X), i16(g, o + FL_Y)


def run(scenario, prg, d81, clbl, plbl):
    tag = "vicegev %s:" % scenario
    gev_in = vc.label(plbl, "_gev_in")
    tmp = tempfile.mkdtemp(prefix="vicegev")
    img = os.path.abspath("uqm64_gv.d81")
    shutil.copyfile(d81, img)
    s0, ix = os.path.join(tmp, "s0.prg"), os.path.join(tmp, "ix.prg")
    subprocess.run(["./test_save", "-w", scenario, s0, ix], check=True,
                   stdout=subprocess.DEVNULL)
    saves = vs.save_disk(tmp, [(s0, "uqmsave.0"), (ix, "uqmsaves")])
    shot = os.path.abspath("SHOT_gev_%s.png" % scenario)
    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        # 1. Load Game; at the switch, the soonest event the rebels'
        s, rows = vs.wait_screen("Load Game")
        orig = vs.title_load(s, clbl, img, saves)
        s, r, g = vs.wait_switch(orig, prg)
        day, month, year = g[UG_DAY], g[UG_MONTH], u16(g, UG_YEAR)
        n = g[UG_N_EVENTS]
        vs.check(n > 0 and day < 28, "no event to change, or a month's end")
        e = RES_GAME + UG_EVENTS
        vc.poke(s, e + EV_DAY, [day + 1])
        vc.poke(s, e + EV_MONTH, [month])
        vc.poke(s, e + EV_YEAR, [year & 255, year >> 8])
        vc.poke(s, e + EV_FUNC, [YEHAT_REBEL_EVENT])
        royal0 = fleet(g, YEHAT_SHIP)[0]
        print("%s loaded after %d s: %02d.%02d.%d, %d events, the first "
              "now the rebels' tomorrow; the royal Yehat %d"
              % (tag, time.time() - t0, day, month, year, n, royal0))
        vc.cmd(s, "x")

        # 2. the day: the file loaded, the event run
        t1 = time.time()
        while time.time() - t1 < 90:
            time.sleep(0.5)
            s = vc.connect()
            r = vs.state(s)
            g = vc.mem(s, RES_GAME, UG_FLEET + 30 * FLEET_SIZE)
            if r[vc.RS_NEXT] != prg:
                sys.exit("%s a switch to %d before the event"
                         % (tag, r[vc.RS_NEXT]))
            if g[UG_DAY] != day:
                break
            vc.cmd(s, "x")
        else:
            sys.exit("%s no new day" % tag)
        # (the load: a second or two; the redraw after)
        vc.cmd(s, "x")
        time.sleep(3)
        s = vc.connect()
        r = vs.state(s)
        g = vc.mem(s, RES_GAME, UG_FLEET + 30 * FLEET_SIZE)
        royal = fleet(g, YEHAT_SHIP)
        rebel = fleet(g, YEHAT_REBEL_SHIP)
        print("%s the day after %.1f s: %02d.%02d; the royal Yehat %d, "
              "the rebels %d at (%d, %d); %d events; gev_in %d"
              % (tag, time.time() - t1, g[UG_DAY], g[UG_MONTH], royal[0],
                 rebel[0], rebel[1], rebel[2], g[UG_N_EVENTS],
                 vc.mem(s, gev_in, 1)[0]))
        vs.check(royal[0] == royal0 * 2 // 3, "the royal Yehat not at 2/3")
        vs.check(rebel == (royal[0], 5150, 0), "the rebels not as UQM's")
        vs.check(all(g[UG_EVENTS + i * 5 + EV_FUNC] != YEHAT_REBEL_EVENT
                     for i in range(g[UG_N_EVENTS])),
                 "the event still queued")

        # 3. still flying, the screen on and drawn again
        d011 = vc.mem(s, 0xD011, 1)[0]
        print("%s next %d, PC $%04X, $D011 $%02X"
              % (tag, r[vc.RS_NEXT], vs.pc(s), d011))
        vs.check(r[vc.RS_NEXT] == prg, "not flying on")
        if not d011 & 0x10:
            print("%s the screen off: border %d, the loader's status $%02X"
                  % (tag, vc.mem(s, 0xD020, 1)[0] & 15,
                     vc.mem(s, vc.label(plbl, "_disk_status"), 1)[0]))
        vs.check(d011 & 0x10, "the screen still off")
        vc.cmd(s, 'screenshot "%s" 2' % shot)

        # 4. the music (music_c64.s: paused just before mus_busy, the
        # voices' stream positions v_lo, v_hi 4 bytes after it, their
        # frames to the next event v_wait 16 after it: the space tune's
        # notes are long, so a stream may stay put for a second, but its
        # countdown moves each frame).  HYPER's player: in its file
        # (gev/hymus.lbl), there again (main_hyper.c mus_in 1)
        if True:
            if prg == PRG_SOLARSYS:
                busy = vc.label(plbl, "_mus_busy")
            else:
                busy = vc.label("gev/hymus.lbl", "_mus_busy")
                mi = vc.mem(s, vc.label(plbl, "_mus_in"), 1)[0]
                print("%s mus_in %d" % (tag, mi))
                vs.check(mi == 1, "HYPER's music file not in the slot")
            looks = [vc.mem(s, busy - 1, 20)]
            for _ in range(3):
                vc.cmd(s, "x")
                time.sleep(0.5)
                s = vc.connect()
                looks.append(vc.mem(s, busy - 1, 20))
            moved = sum(a[5:11] + a[17:20] != b[5:11] + b[17:20]
                        for a, b in zip(looks, looks[1:]))
            m1 = looks[-1]
            print("%s the music: paused %d, voices %d, streams %s -> %s, "
                  "waits %s -> %s; moved in %d of 3 looks"
                  % (tag, m1[0], m1[1], bytes(looks[0][5:11]).hex(),
                     bytes(m1[5:11]).hex(), bytes(looks[0][17:20]).hex(),
                     bytes(m1[17:20]).hex(), moved))
            vs.check(m1[0] == 0 and m1[1] > 0, "no music")
            vs.check(moved == 3, "the music does not move")
        print("%s ok after %d s (%s)" % (tag, time.time() - t0, shot))
        vc.cmd(s, "quit")
    finally:
        vc._sock.clear()            # (the next run's VICE: a new one)
        try:
            vice.wait(timeout=5)
        except subprocess.TimeoutExpired:
            vice.kill()


def main():
    d81, clbl, hlbl, slbl = sys.argv[1:5]
    run("hyper", PRG_HYPER, d81, clbl, hlbl)
    run("sol", PRG_SOLARSYS, d81, clbl, slbl)
    if vs.bad[0]:
        sys.exit("vicegev: %d check(s) failed" % vs.bad[0])
    print("vicegev: ok")


if __name__ == "__main__":
    main()
