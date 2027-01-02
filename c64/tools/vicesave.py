#!/usr/bin/env python3
"""vicesave.py - the ship's menu and the saved games on the C64 (make
vice-save, C64FULLUQMPORT.md Phase 8): the game's D81 (it boots COMM:
the title) and a save disk (a D81 of its own, §7.14) with a saved game
in slot 0 (test_save -w hyper: in hyperspace next to Sol, with devices,
cargo and an escort), in VICE (PAL, warp, a 1581 with its true drive).
The disks are swapped with the monitor's attach as the game asks for
them (title_load, save_game_in: the save disk before the menu's choice,
the game's at its prompt).

Program switches are caught at res_switch ($B200, made a loop that jumps
to itself: a breakpoint would stop VICE in its own monitor, not the
remote one) and the game read there.  The keys: COMM's comm_script (a
test's keys, game/main_comm.c), poked as its screens come; in HYPER the
key M (its kb_scan patched to answer it).

  1. the title: Load Game, slot 0: the game in memory as COMM switches
     to HYPER is the file's, byte for byte;
  2. HYPER, M: the ship's menu (COMM); Save Game to slot 1, back: the
     game unchanged by the menu; the fast loader still on (RS_FAST) and
     HYPER loaded after the KERNAL's writes (the drive code sent again);
  3. HYPER, M: Devices, the Portal Spawner: 1000 fuel less, the portal's
     counter set, back in HYPER; through the portal into QuasiSpace, its
     tune loaded (main_hyper.c mus_in 2, the player's voices on);
  4. the save disk after the run: uqmsave.1 is the game of step 2 (its
     header checked by test_save --check), the slot list has it; the
     game's disk has no saved game.

The worlds' list (game/worlds64.h): slot 0 has twenty worlds; the load
puts the newest that fit in the RAM's list (RES_WORLDS), slot 0 its
source; before the save the RAM's list is changed as landings would
(a world taken again, with fewer bits than the save has; a new one), so
uqmsave.1's list must be slot 0's merged with it (a model of
wl_merge's here), and the RAM's source slot 1 after it.

usage: tools/vicesave.py GAME_D81 COMM_LBL HYPER_LBL [SHOT.png]
(run from c64/)
"""
import os
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicecamp as vc                # noqa: E402  (its monitor helpers)

RES_STATE, RES_GAME, RES_SWITCH = vc.RES_STATE, vc.RES_GAME, vc.RES_SWITCH
# the waits' limit in seconds: generous (a run takes about 22 s; on a
# busy host warp is slower and each look stops the emulation a while)
LIMIT = 400


def cdefine(path, name):
    for line in open(path):
        p = line.split()
        if len(p) >= 3 and p[0] == "#define" and p[1] == name:
            return int(p[2].rstrip("u"), 0)
    sys.exit("vicesave: no %s in %s" % (name, path))


SV_HDR, SV_GAME = 8, cdefine("game/save64.h", "SV_GAME_SIZE")
SV_LIST_HDR = cdefine("game/save64.h", "SV_LIST_HDR")
RES_WORLDS = cdefine("game/res64.h", "RES_WORLDS")
WL_RAM = cdefine("game/worlds64.h", "WL_RAM")
IN_UP, IN_DOWN, IN_FIRE, IN_BACK = 0x01, 0x02, 0x10, 0x20
K_M = 36
PORTAL_COUNTER = 526                # data/state64.h (3 bits)
ARILOU_SPACE_SIDE = 42              # (2 bits: 2, 3 QuasiSpace)
(RS_FAST,) = vc.offsets(["res_state.fast"])
(UG_FUEL,) = vc.offsets(["uqm_game.fuel"])

bad = [0]


def unpack(f):
    """a saved game's block (game/save64.h, version 2): the file's
    stored bytes (after its address and header) unpacked: zero runs as
    0 and their length, as save64.c sv_zunpack"""
    h = f[2:2 + SV_HDR]
    n = h[4] | h[5] << 8
    b = f[2 + SV_HDR:2 + SV_HDR + n]
    if n == SV_GAME:
        return list(b)
    out, i = [], 0
    while i < len(b):
        if b[i]:
            out.append(b[i])
            i += 1
        else:
            out += [0] * b[i + 1]
            i += 2
    return out


# --- the worlds' list (game/worlds64.h): [(key, [masks])], the oldest
# first -------------------------------------------------------------------

def wl_size(w):
    return 3 + 4 * sum(1 for m in w[1] if m)


def wl_decode(b):
    out, i = [], 0
    while i < len(b):
        k, f, i = (b[i], b[i + 1]), b[i + 2], i + 3
        m = [0, 0, 0]
        for j in range(3):
            if f >> j & 1:
                m[j] = int.from_bytes(bytes(b[i:i + 4]), "little")
                i += 4
        out.append((k, m))
    return out


def wl_encode(ws):
    out = []
    for k, m in ws:
        out += [k[0], k[1], sum(1 << j for j in range(3) if m[j])]
        for v in m:
            if v:
                out += list(v.to_bytes(4, "little"))
    return out


def wl_tail(ws, room):
    """the newest that fit in room bytes"""
    while sum(wl_size(w) for w in ws) > room:
        ws = ws[1:]
    return ws


def wl_merge(saved, ram):
    keys = [k for k, m in ram]
    out = [w for w in saved if w[0] not in keys]
    old = dict(saved)
    for k, m in ram:
        o = old.get(k, [0, 0, 0])
        out.append((k, [m[j] | o[j] for j in range(3)]))
    return out


def file_list(f):
    """a saved game's (its file's bytes) worlds and header sum"""
    n = f[2 + 4] | f[2 + 5] << 8
    t = 2 + SV_HDR + n
    ln = f[t] | f[t + 1] << 8
    return (wl_decode(list(f[t + SV_LIST_HDR:t + SV_LIST_HDR + ln])),
            f[2 + 6] | f[2 + 7] << 8)


def ram_list(s):
    """the RAM's: its worlds, the source's slot and sum"""
    vc.cmd(s, "bank ram")
    b = vc.mem(s, RES_WORLDS, 4 + WL_RAM)
    return wl_decode(b[4:4 + b[0]]), b[1], b[2] | b[3] << 8


def check(ok, what):
    if not ok:
        print("vicesave: FAIL: %s" % what)
        bad[0] += 1


def state(s):
    r = vc.mem(s, RES_STATE, 96)
    return r if len(r) == 96 else None


def pc(s):
    import re
    m = re.search(r"\.;([0-9a-f]{4})", vc.cmd(s, "r"))
    return int(m.group(1), 16) if m else -1


def wait_screen(title, limit=LIMIT):
    """COMM's text screen with a row that has title; the monitor left
    stopped there"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.5)
        s = vc.connect()
        r = state(s)
        if r and r[vc.RS_NEXT] == 6:
            rows = vc.screen_rows(vc.mem(s, 0xC000, 1000))
            if any(title in ln for ln in rows):
                return s, rows
        vc.cmd(s, "x")
    s = vc.connect()
    r = state(s)
    print("vicesave: after %d s: next %s, pc %04x:%s" % (
        limit, r and r[vc.RS_NEXT], pc(s), "".join(
            "\n    | " + ln for ln in vc.screen_rows(vc.mem(s, 0xC000, 1000))
            if ln.strip())))
    sys.exit("vicesave: no %r screen" % title)


def trap(s):
    """res_switch a loop: the next switch waits there"""
    orig = vc.mem(s, RES_SWITCH, 3)
    vc.poke(s, RES_SWITCH, [0x4C, RES_SWITCH & 255, RES_SWITCH >> 8])
    return orig


def wait_switch(orig, nxt, limit=LIMIT):
    """the switch to nxt caught: the monitor stopped at it, the state
    read; res_switch made itself again"""
    t0 = time.time()
    while time.time() - t0 < limit:
        time.sleep(0.25)
        s = vc.connect()
        if pc(s) in (RES_SWITCH, RES_SWITCH + 1, RES_SWITCH + 2):
            r = state(s)
            if r[vc.RS_NEXT] != nxt:
                sys.exit("vicesave: a switch to %d, not %d"
                         % (r[vc.RS_NEXT], nxt))
            g = vc.mem(s, RES_GAME, SV_GAME)
            vc.poke(s, RES_SWITCH, orig)
            return s, r, g
        vc.cmd(s, "x")
    sys.exit("vicesave: no switch to %d" % nxt)


def overlay_label(name, lbl="commovl/obj_mn/mn.lbl"):
    """a symbol of the ship's menu's overlay (tools/mkcomm.py: -Ln)"""
    return vc.label(lbl, name)


def petscii(t):
    """cc65's PETSCII (the names in the game: gstate64.h)"""
    return [ord(c) + 0x80 if "A" <= c <= "Z" else
            ord(c) - 0x20 if "a" <= c <= "z" else ord(c) for c in t]


def ascii_of(b):
    return "".join(chr(c - 0x80) if 0xC1 <= c <= 0xDA else
                   chr(c + 0x20) if 0x41 <= c <= 0x5A else chr(c)
                   for c in b)


def sounds(s, lbl, least):
    """the menus' sounds (music_c64.s sfx_n: those started in this COMM,
    a move or a choice a key; RUN/STOP none) at its switch"""
    n = vc.mem(s, vc.label(lbl, "sfx_n"), 1)[0]
    print("vicesave: the menus' sounds: %d" % n)
    check(n >= least, "the menus silent")


def script(s, lbl, keys, at=0):
    """COMM's keys (comm_script, read on from where the last ended: `at',
    the keys this COMM was given before)"""
    a = vc.label(lbl, "_comm_script")
    vc.poke(s, a + at, keys + [0])


def save_disk(tmp, files):
    """a save disk: a new D81 with these files ((path, name) pairs)"""
    img = os.path.join(tmp, "saves.d81")
    args = ["c1541", "-format", "uqm64 saves,sv", "d81", img]
    for path, name in files:
        args += ["-write", path, name]
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return img


def attach(s, img):
    """the disk in drive 8 changed (the monitor's attach)"""
    vc.cmd(s, 'attach "%s" 8' % img)


def game_disk_back(clbl, game, at, more=(), limit=LIMIT):
    """the game's prompt after the save disk's work (at: the keys given
    before): the game's disk put in, fire, then more; the C64 running"""
    s, rows = wait_screen("Insert disk 1", limit)
    attach(s, game)
    script(s, clbl, [IN_FIRE] + list(more), at)
    vc.cmd(s, "x")


def title_load(s, clbl, game, saves):
    """the title (the monitor stopped there): Load Game with the save
    disk in, slot 0 (the first used), then the game's disk again;
    res_switch trapped (its bytes returned), the C64 running"""
    attach(s, saves)
    orig = trap(s)
    script(s, clbl, [IN_DOWN, IN_FIRE, IN_FIRE, IN_FIRE])
    vc.cmd(s, "x")
    game_disk_back(clbl, game, 4)
    return orig


def menu_from_hyper(hlbl, limit=LIMIT):
    """HYPER flying: its kb_scan answers M; the switch to COMM caught"""
    t0 = time.time()
    while time.time() - t0 < limit:
        # (often: HYPER, loaded fast, would fly into a fleet in a second
        # of warp, to COMM)
        time.sleep(0.2)
        s = vc.connect()
        r = state(s)
        if r and r[vc.RS_NEXT] == 3 and r[vc.RS_GAME_OK] \
                and pc(s) < 0xB200:
            break
        vc.cmd(s, "x")
    else:
        sys.exit("vicesave: HYPER does not fly")
    time.sleep(0)
    kb = vc.label(hlbl, "_kb_scan")
    vc.poke(s, kb, [0xA9, K_M, 0xA2, 0x00, 0x60])
    orig = trap(s)
    vc.cmd(s, "x")
    return wait_switch(orig, 6)


def diff(a, b):
    n = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
    return "%d bytes differ%s" % (len(n), (" (first at %d)" % n[0])
                                  if n else "")


def main():
    d81, clbl, hlbl = sys.argv[1:4]
    shot = os.path.abspath(sys.argv[4] if len(sys.argv) > 4 else "save.png")
    tmp = tempfile.mkdtemp(prefix="vicesave")
    img = os.path.abspath("uqm64_sv.d81")
    shutil.copyfile(d81, img)
    s0, ix = os.path.join(tmp, "s0.prg"), os.path.join(tmp, "ix.prg")
    subprocess.run(["./test_save", "-w", "hyper", s0, ix], check=True,
                   stdout=subprocess.DEVNULL)
    saves = save_disk(tmp, [(s0, "uqmsave.0"), (ix, "uqmsaves")])
    file0 = unpack(open(s0, "rb").read())
    list0, sum0 = file_list(open(s0, "rb").read())

    vice = subprocess.Popen(
        ["x64sc", "-pal", "-default", "-warp", "+sound", "-drive8type",
         "1581", "-remotemonitor", "-remotemonitoraddress",
         "ip4://127.0.0.1:%d" % vc.PORT, "-autostart", img],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    try:
        # 1. the title: Load Game, slot 0
        s, rows = wait_screen("Load Game")
        print("vicesave: the title after %d s:%s" % (time.time() - t0,
              "".join("\n    | " + ln for ln in rows if ln)))
        orig = title_load(s, clbl, img, saves)
        s, r, g = wait_switch(orig, 3)
        sounds(s, clbl, 3)
        print("vicesave: loaded, to HYPER after %d s: prev %d game_ok %d"
              ", fast %d; the game against the file: %s"
              % (time.time() - t0, r[vc.RS_PREV], r[vc.RS_GAME_OK],
                 r[RS_FAST], diff(g, file0)))
        check(g == file0, "the loaded game is not the file's")
        check(r[vc.RS_GAME_OK] == 1 and r[vc.RS_PREV] == 6,
              "not a game, from COMM")
        ram, src, ssum = ram_list(s)
        print("vicesave: the worlds: %d in the save, the newest %d in the "
              "RAM (%d bytes), source slot %d sum %04x"
              % (len(list0), len(ram), len(wl_encode(ram)), src, ssum))
        check(ram == wl_tail(list0, WL_RAM) and src == 0 and ssum == sum0,
              "the RAM's worlds after the load")
        vc.cmd(s, "x")

        # 2. the ship's menu: Save Game, slot 1, back; the RAM's worlds
        # changed first: its oldest taken again with fewer bits than the
        # save has (its first mask's lowest bit gone), a new world
        s, r, g1 = menu_from_hyper(hlbl)
        check(g1[vc.UG_COMM] == 0xFD, "not to the ship's menu")
        ram, src, ssum = ram_list(s)
        k0, m0 = ram[0]
        m0 = list(m0)
        j = min(j for j in range(3) if m0[j])
        m0[j] &= m0[j] - 1
        new = ((7, 0x2B), [0, 0x80000001, 0])
        ram2 = wl_tail(ram[1:] + [(k0, m0), new], WL_RAM)
        enc = wl_encode(ram2)
        vc.cmd(s, "bank ram")
        for i in range(0, len(enc), 32):    # (the monitor's line)
            vc.poke(s, RES_WORLDS + 4 + i, enc[i:i + 32])
        vc.poke(s, RES_WORLDS, [len(enc)])
        check(ram_list(s) == (ram2, src, ssum), "the RAM's worlds poked")
        want1 = wl_merge(list0, ram2)
        vc.cmd(s, "x")
        s, rows = wait_screen("Flagship")
        print("vicesave: the ship's menu:%s" % "".join(
            "\n    | " + ln for ln in rows if ln))
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_menu.png"))
        attach(s, saves)
        orig = trap(s)
        keys = [IN_DOWN, IN_DOWN, IN_DOWN, IN_FIRE, IN_FIRE, IN_DOWN,
                IN_FIRE, IN_FIRE]
        script(s, clbl, keys)
        vc.cmd(s, "x")
        t1 = time.time()
        game_disk_back(clbl, img, len(keys), [IN_BACK])
        s, r, g2 = wait_switch(orig, 3)
        sounds(s, clbl, 6)
        print("vicesave: saved, to HYPER after %d s: fast %d; the game "
              "against the one before the menu: %s"
              % (time.time() - t1, r[RS_FAST], diff(g2, g1)))
        check(g2 == g1, "the menu changed the game")
        check(r[RS_FAST] == 1, "the fast loader off after the writes")
        ram, src1, ssum1 = ram_list(s)
        check(ram == ram2 and src1 == 1, "the RAM's worlds after the "
              "save: source slot %d, %d worlds (%d poked)"
              % (src1, len(ram), len(ram2)))
        vc.cmd(s, "x")

        # 2b. Settings: the captain renamed (the old name deleted: 7 BS),
        # the overlay's typing (mn_type) poked as its screen comes
        s, r, g5 = menu_from_hyper(hlbl)
        vc.cmd(s, "x")
        s, rows = wait_screen("Flagship")
        orig = trap(s)
        typed = [8] * 7 + petscii("Joe Q.")
        mt = overlay_label("_mn_type")
        vc.poke(s, mt, typed + [0])
        script(s, clbl, [IN_DOWN] * 5 + [IN_FIRE, IN_FIRE, IN_DOWN, IN_DOWN,
                                         IN_FIRE, IN_BACK])
        vc.cmd(s, "x")
        # (the typing waits for its RETURN: a shot of the editor)
        time.sleep(3)
        s = vc.connect()
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_names.png"))
        vc.poke(s, mt + len(typed), [13, 0])
        vc.cmd(s, "x")
        s, r, g6 = wait_switch(orig, 3)
        cap = bytes(g6[SV_GAME - 16:SV_GAME]).split(b"\0")[0]
        ship = bytes(g6[SV_GAME - 32:SV_GAME - 16]).split(b"\0")[0]
        print("vicesave: renamed: the captain %r, the ship %r"
              % (ascii_of(cap), ascii_of(ship)))
        check(ascii_of(cap) == "Joe Q." and ascii_of(ship) == "Vindicator",
              "not renamed")
        check(g6[:SV_GAME - 32] == g5[:SV_GAME - 32],
              "Settings changed more than the names")
        vc.cmd(s, "x")

        # 3. the Portal Spawner
        s, r, g3 = menu_from_hyper(hlbl)
        vc.cmd(s, "x")
        s, rows = wait_screen("Flagship")
        orig = trap(s)
        script(s, clbl, [IN_FIRE, IN_FIRE])
        vc.cmd(s, "x")
        s, r, g4 = wait_switch(orig, 3)
        f3 = int.from_bytes(bytes(g3[UG_FUEL:UG_FUEL + 4]), "little")
        f4 = int.from_bytes(bytes(g4[UG_FUEL:UG_FUEL + 4]), "little")
        st = vc.UG_STATE + PORTAL_COUNTER // 8
        pcnt = ((g4[st] | g4[st + 1] << 8) >> (PORTAL_COUNTER & 7)) & 7
        print("vicesave: the Portal Spawner: fuel %d -> %d, the portal's "
              "counter %d, fast %d" % (f3, f4, pcnt, r[RS_FAST]))
        check(f4 == f3 - 1000 and pcnt == 1, "no portal")
        vc.cmd(s, "x")
        time.sleep(6)
        s = vc.connect()
        r = state(s)
        vc.cmd(s, 'screenshot "%s" 2' % shot)
        print("vicesave: HYPER after the portal: next %d, pc %04x"
              % (r[vc.RS_NEXT], pc(s)))
        check(r[vc.RS_NEXT] == 3, "not flying on")
        # (QuasiSpace: its tune, HYPER's music file again)
        t3 = time.time()
        while True:
            g = vc.mem(s, RES_GAME, vc.UG_STATE + 8)
            st = vc.UG_STATE + ARILOU_SPACE_SIDE // 8
            side = (g[st] >> (ARILOU_SPACE_SIDE & 7)) & 3
            mi = vc.mem(s, vc.label(hlbl, "_mus_in"), 1)[0]
            if side > 1 and mi == 2 or time.time() - t3 > 30 * vc.SLOW:
                break
            vc.cmd(s, "x")
            time.sleep(1)
            s = vc.connect()
        busy = vc.mem(s, vc.label("gev/qumus.lbl", "_mus_busy") - 1, 2)
        print("vicesave: QuasiSpace after %.0f s: side %d, mus_in %d, "
              "paused %d, voices %d" % (time.time() - t3, side, mi,
                                         busy[0], busy[1]))
        check(side > 1 and mi == 2 and busy[0] == 0 and busy[1] > 0,
              "not in QuasiSpace with its tune")
        vc.cmd(s, 'screenshot "%s" 2' % (shot[:-4] + "_quasi.png"))
        vc.cmd(s, "x")
    finally:
        vc.stop(vice)

    # 4. the disks
    s1, ix1 = os.path.join(tmp, "s1.prg"), os.path.join(tmp, "ix1.prg")
    subprocess.run(["c1541", "-attach", saves, "-read", "uqmsave.1", s1,
                    "-read", "uqmsaves", ix1], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    listing = subprocess.run(["c1541", "-attach", img, "-list"],
                             stdout=subprocess.PIPE,
                             stderr=subprocess.DEVNULL,
                             universal_newlines=True).stdout
    check("uqmsave" not in listing, "a saved game on the game's disk")
    raw1 = open(s1, "rb").read()
    body = unpack(raw1)
    print("vicesave: uqmsave.1: %d bytes on the disk (%d blocks)"
          % (len(raw1), (len(raw1) + 253) // 254))
    print("vicesave: uqmsave.1 against the game saved: %s"
          % diff(body, g1))
    check(body == g1, "uqmsave.1 is not the game")
    out = subprocess.run(["./test_save", "--check", s1],
                         stdout=subprocess.PIPE,
                         universal_newlines=True)
    print("vicesave: %s" % out.stdout.strip())
    check(out.returncode == 0, "uqmsave.1's header")
    list1, sum1 = file_list(raw1)
    print("vicesave: uqmsave.1's worlds: %d (slot 0's %d, the RAM's %d "
          "merged in): %s" % (len(list1), len(list0), len(ram2),
                              "as wl_merge's" if list1 == want1 else
                              "NOT as wl_merge's"))
    check(list1 == want1, "uqmsave.1's worlds")
    check(sum1 == ssum1, "the RAM's source sum is not uqmsave.1's")
    x = open(ix1, "rb").read()
    rec = x[2 + 3 + 32:2 + 3 + 64]
    print("vicesave: slot 1's record: used %d, %d.%d.%d, at %d, %r"
          % (rec[0], rec[1], rec[2], rec[3] | rec[4] << 8, rec[5],
             rec[10:32].split(b"\0")[0]))
    check(rec[0] == 1 and rec[5] == 0, "slot 1's record")
    print("vicesave: %s (%d s)" % ("FAILED" if bad[0] else
                                   "all checks passed", time.time() - t0))
    return 1 if bad[0] else 0


if __name__ == "__main__":
    sys.exit(main())
