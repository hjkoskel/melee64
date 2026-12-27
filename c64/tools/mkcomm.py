#!/usr/bin/env python3
"""mkcomm.py - the dialogue scripts' overlays for the COMM program
(C64FULLUQMPORT.md section 7.9, game/main_comm.c): each script of
`test_commwalk --texts` (its id and name) compiled with cc65 from
commsrc/ (tools/mkcommsrc.sh) and linked (commovl.cfg) for COMM_SLOT
against the program's labels, then its phrase index and player part
(tools/mktext.py's x<id>, p<id>) after it, the header's pointers to
them filled in (game/commrt64.h comm_ovl), and all packed to unpack in
place: the file c<id> loads to end at COMM_SLOT_END + COMM_MARGIN, its
load address again in its last two bytes.

With PORTRAITS (the COMM program's, not COMM_AUTO's): the script's
portrait (PORTRAITS/v<id>: tools/mkportraits.py, packed) before the
overlay, the file's load address (the portrait's) between them;
game/main_comm.c load_script unpacks it to $E000 first.

With --music UQM_CONTENT_BASE: the script's song after it in the slot
(the header's tune; SONG below), whole if it fits, else its opening
(tools/mod2sid.py convert_song's budget).

usage: test_commwalk --texts CONTENT | mkcomm.py COMM_LBL TEXTDIR OUTDIR
                                         [PORTRAITS] [--music CONTENT]
       mkcomm.py --sb COMM_LBL OUTDIR SOURCE.c...
       mkcomm.py --mn COMM_LBL OUTDIR SOURCE.c...
(run from c64/)

--sb: the starbase's overlay (game/sbovl64.c, game/commrt64.h sb_ovl):
the sources compiled and linked the same way, its header sb_run's
address, packed in place to the file OUTDIR/sb.  --mn: the ship's
menu's (game/menuovl64.c), menu_run's, OUTDIR/mn.
"""
import importlib.util
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    "mktext", os.path.join(HERE, "mktext.py"))
mt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mt)
pk = mt.pk

spec = importlib.util.spec_from_file_location(
    "mod2sid", os.path.join(HERE, "mod2sid.py"))
m2s = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m2s)

SLOT = mt.define("COMM_SLOT")
SLOT_END = mt.define("COMM_SLOT_END")
MARGIN = mt.define("COMM_MARGIN")


# cc65's warnings let through: the speech's branches tools/mkcommsrc.sh
# turned off (if (0): subtitles only)
ALLOWED = ("Warning: Unreachable code",)


# each script's song (comm.c: its LOCDATA's AlienSong, uqm.rmp), under
# UQM's content/base
SONG = {n: "comm/%s/%s.mod" % (r, r) for n, r in [
    ("arilou", "arilou"), ("blackurq", "kohrah"), ("chmmr", "chmmr"),
    ("commander", "commander"), ("druuge", "druuge"),
    ("ilwrath", "ilwrath"), ("melnorme", "melnorme"), ("mycon", "mycon"),
    ("orz", "orz"), ("pkunk", "pkunk"), ("rebel_yehat", "yehat"),
    ("shofixti", "shofixti"), ("slyland", "probe"),
    ("slylandro", "slylandro"), ("spahome", "spathi"),
    ("spathi", "spathi"), ("starbase", "commander"), ("supox", "supox"),
    ("syreen", "syreen"), ("talkpet", "talkingpet"),
    ("thradd", "thraddash"), ("umgah", "umgah"), ("urquan", "urquan"),
    ("utwig", "utwig"), ("vux", "vux"), ("yehat", "yehat"),
    ("zoqfot", "zoqfotpik")]}


# a song's bytes at most (its opening, looping, past it): the game's
# disk keeps room for the saved games (C64FULLUQMPORT.md section 7.16)
SONG_CAP = 2000


def fit_tune(base, portrait, mod):
    """the song (tools/mod2sid.py convert_song) after the overlay's base
    in the slot: whole if it fits (the overlay and it in the slot, the
    file with the portrait in it too, SONG_CAP), else its opening, as
    long as fits (C64FULLUQMPORT.md section 7.16)"""
    def fits(t):
        d = base + t
        if len(t) > SONG_CAP or SLOT + len(d) > SLOT_END:
            return False
        f = mt.pack_in_place(d, SLOT, SLOT_END + MARGIN)
        return (f[0] | f[1] << 8) - 2 - len(portrait) >= SLOT
    whole, end, _ = m2s.convert_song(mod, {})
    if fits(whole):
        return whole, ""
    lo, hi = 0, min(len(whole), SONG_CAP + 1)  # (the budget, in bytes)
    best = b""
    while hi - lo > 16:
        mid = (lo + hi) // 2
        t, e, _ = m2s.convert_song(mod, {}, True, mid)
        if len(t) <= mid and fits(t):
            best, bend, lo = t, e, mid
        else:
            hi = mid
    if not best:
        sys.exit("mkcomm: %s: no room for its song" % mod)
    return best, " (of %d: %d s of %d)" % (len(whole), bend // 50,
                                           end // 50)


def run(*a):
    r = subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       universal_newlines=True)
    left = [l for l in r.stdout.splitlines()
            if l.strip() and not any(w in l for w in ALLOWED)]
    if r.returncode or left:
        sys.stderr.write(r.stdout)
        sys.exit("mkcomm: %s failed" % a[0])


def sources():
    """each init_<name>_comm's file in commsrc/"""
    out = {}
    for d in sorted(os.listdir("commsrc")):
        p = os.path.join("commsrc", d)
        if not os.path.isdir(p):
            continue
        for f in sorted(os.listdir(p)):
            if f.endswith(".c"):
                s = open(os.path.join(p, f)).read()
                for m in re.finditer(r"^(init_\w+_comm)\s*\(", s, re.M):
                    out[m.group(1)] = os.path.join(p, f)
    return out


def symbols(lbl, obj):
    run(sys.executable, os.path.join(HERE, "mksyms.py"), lbl,
        os.path.join(obj, "syms.s"))
    run("ca65", "-t", "c64", "-o", os.path.join(obj, "syms.o"),
        os.path.join(obj, "syms.s"))


def starbase(lbl, out, srcs, name="sb", entry="_sb_run"):
    """the starbase's overlay: OUT/sb (or the ship's menu's: OUT/mn)"""
    os.makedirs(out, exist_ok=True)
    obj = os.path.join(out, "obj_" + name)
    os.makedirs(obj, exist_ok=True)
    symbols(lbl, obj)
    objs = []
    for c in srcs:
        o = os.path.join(obj, os.path.splitext(os.path.basename(c))[0])
        if c.endswith(".s"):            # (its tunes: game/sbmus_c64.s)
            run("ca65", "-t", "c64", "-o", o + ".o", c)
            objs.append(o + ".o")
            continue
        run("cc65", "-t", "c64", "-Ors", "-Cl", "-I", "game/commshim",
            "-I", ".", "-I", "game", "-o", o + ".s", c)
        run("ca65", "-t", "c64", "-o", o + ".o", o + ".s")
        objs.append(o + ".o")
    h = os.path.join(obj, "hdr")
    with open(h + ".s", "w") as f:
        f.write("; the %s overlay's header (sb_ovl)\n"
                "        .import %s\n"
                "        .segment \"CHDR\"\n"
                "        .addr %s, 0, 0\n" % (name, entry, entry))
    run("ca65", "-t", "c64", "-o", h + ".o", h + ".s")
    b = os.path.join(obj, name)
    run("ld65", "-C", "commovl.cfg", "-D", "__SLOT__=0x%04X" % SLOT,
        "-D", "__SLOTEND__=0x%04X" % SLOT_END, "-m", b + ".map",
        "-Ln", b + ".lbl",              # (tools/vicesave.py: mn_type)
        "-o", b + ".bin", h + ".o", *objs, os.path.join(obj, "syms.o"),
        "c64.lib")
    data = open(b + ".bin", "rb").read()
    if SLOT + len(data) > SLOT_END:
        sys.exit("mkcomm: %s: %d bytes, over the slot's %d"
                 % (name, len(data), SLOT_END - SLOT))
    f = mt.pack_in_place(data, SLOT, SLOT_END + MARGIN)
    with open(os.path.join(out, name), "wb") as g:
        g.write(f)
    print("mkcomm: %s: %d of %d bytes, packed %d" % (name, len(data),
          SLOT_END - SLOT, len(f) - 2))


def main():
    if len(sys.argv) >= 4 and sys.argv[1] == "--sb":
        return starbase(sys.argv[2], sys.argv[3], sys.argv[4:])
    if len(sys.argv) >= 4 and sys.argv[1] == "--mn":
        return starbase(sys.argv[2], sys.argv[3], sys.argv[4:], "mn",
                        "_menu_run")
    music = None
    if len(sys.argv) > 2 and sys.argv[-2] == "--music":
        music = sys.argv[-1]
        del sys.argv[-2:]
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    lbl, textdir, out = sys.argv[1:4]
    portraits = sys.argv[4] if len(sys.argv) == 5 else None
    os.makedirs(out, exist_ok=True)
    obj = os.path.join(out, "obj")
    os.makedirs(obj, exist_ok=True)
    symbols(lbl, obj)
    src = sources()
    total = 0
    for line in sys.stdin:
        sid, name, _ = line.split()
        sid = int(sid)
        init = "init_%s_comm" % name
        c = src[init]
        o = os.path.join(obj, "s%02d" % sid)
        run("cc65", "-t", "c64", "-Ors", "-Cl", "-I", "game/commshim",
            "-I", ".", "-I", os.path.dirname(c), "-o", o + ".s", c)
        run("ca65", "-t", "c64", "-o", o + ".o", o + ".s")
        with open(o + "h.s", "w") as f:
            f.write("; %s's overlay header (comm_ovl)\n"
                    "        .import _%s\n"
                    "        .segment \"CHDR\"\n"
                    "        .addr _%s, 0, 0, 0, 0, 0\n" % (name, init, init))
        run("ca65", "-t", "c64", "-o", o + "h.o", o + "h.s")
        run("ld65", "-C", "commovl.cfg", "-D", "__SLOT__=0x%04X" % SLOT,
            "-D", "__SLOTEND__=0x%04X" % SLOT_END, "-m", o + ".map",
            "-o", o + ".bin", o + "h.o", o + ".o",
            os.path.join(obj, "syms.o"), "c64.lib")
        code = bytearray(open(o + ".bin", "rb").read())
        index = open(os.path.join(textdir, "x%02d" % sid), "rb").read()
        player = open(os.path.join(textdir, "p%02d" % sid), "rb").read()
        free = player[0] | player[1] << 8
        player = player[2:]             # (the room: zeros, then the tokens)
        ia = SLOT + len(code)
        pa = ia + len(index)
        pt = pa + free
        pe = pa + len(player)
        code[2:4] = bytes((ia & 255, ia >> 8))
        code[4:6] = bytes((pa & 255, pa >> 8))
        code[6:8] = bytes((pt & 255, pt >> 8))
        code[8:10] = bytes((pe & 255, pe >> 8))
        base = bytes(code) + index + player
        v = (open(os.path.join(portraits, "v%02d" % sid), "rb").read()
             if portraits else b"")
        song = SONG.get(name) if music else None
        tune, note = b"", ""
        if song:
            tune, note = fit_tune(base, v, os.path.join(music, song))
            code[10:12] = bytes((pe & 255, pe >> 8))
            base = bytes(code) + index + player
        data = base + tune
        if SLOT + len(data) > SLOT_END:
            sys.exit("mkcomm: %s: %d bytes, over the slot's %d"
                     % (name, len(data), SLOT_END - SLOT))
        f = mt.pack_in_place(data, SLOT, SLOT_END + MARGIN)
        if portraits:
            load = (f[0] | f[1] << 8) - 2 - len(v)
            if load < SLOT:
                sys.exit("mkcomm: %s: with its portrait, over the slot"
                         % name)
            a = bytes((load & 255, load >> 8))
            f = a + v + a + f[2:]
        with open(os.path.join(out, "c%02d" % sid), "wb") as g:
            g.write(f)
        total += len(f) - 2
        print("%2d %-12s code %5d index %4d player %4d tune %4d%s: %5d "
              "of %d bytes, packed %5d"
              % (sid, name, len(code), len(index), len(player), len(tune),
                 note, len(data), SLOT_END - SLOT, len(f) - 2))
    print("mkcomm: %d bytes packed" % total)


if __name__ == "__main__":
    main()
