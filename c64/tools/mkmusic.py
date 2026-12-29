#!/usr/bin/env python3
"""mkmusic.py - UQM's music for the game's programs (C64FULLUQMPORT.md
section 7.16): each mode's tune, the starbase's, the red alert, the
slides' and the conversations', converted by tools/mod2sid.py
(convert_song: the song as it plays, Bxx and Dxx followed, looping back
where it repeats) to the player's format (game/music_c64.s).  A tune is
relocatable (its offsets are from its start).

    OUTDIR/<name>.bin   each tune
    OUTDIR/<name>.sid   with --sid: a PSID of it with the player at
                        $1000, for listening (VICE's vsid, sidplayfp)

usage: mkmusic.py UQM_CONTENT_BASE OUTDIR [--sid]   (run from c64/)
"""
import importlib.util
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    "mod2sid", os.path.join(HERE, "mod2sid.py"))
m2s = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m2s)

COMM_RACES = ["arilou", "chmmr", "commander", "druuge", "ilwrath",
              "kohrah", "melnorme", "mycon", "orz", "pkunk", "probe",
              "shofixti", "slylandro", "spathi", "supox", "syreen",
              "talkingpet", "thraddash", "umgah", "urquan", "utwig", "vux",
              "yehat", "zoqfotpik"]

# name, file (under content/base), loops, {sample: instrument or
# (instrument, transpose)} (mod2sid.py's INSTR names)
SONGS = [
    ("hyper", "nav/hyper.mod", True, {}),
    ("quasi", "nav/quasispace.mod", True, {}),
    ("space", "nav/space.mod", True, {}),
    ("orbit", "nav/orbit.mod", True, {}),
    ("starbase", "ui/starbase.mod", True, {}),
    ("outfit", "ui/outfit.mod", True, {}),
    ("shipyard", "ui/shipyard.mod", True, {}),
    ("redalert", "ui/redalert.mod", False, {}),
    ("intro", "cutscene/intro/introx.mod", True, {}),
    ("victoryf", "cutscene/ending/victoryf.mod", True, {}),
    ("victory1", "cutscene/ending/victory1.mod", False, {}),
    ("victory2", "cutscene/ending/victory2.mod", False, {}),
] + [(r, "comm/%s/%s.mod" % (r, r), True, {}) for r in COMM_RACES]

# a program's tune where the whole song does not fit (C64FULLUQMPORT.md
# section 7.16): name, file, the bytes it may take (its opening, as many
# of its parts as fit, looping: mod2sid.py convert_song's budget)
TRIMMED = [
    ("orbit_o", "nav/orbit.mod", 268),      # ORBIT (LANDER: whole)
    # the shipyard's, in COMM's font's RAM ($C800-$CBFF) while its
    # bitmap shows (game/sbovl64.c yard_screen; the file ydtune)
    ("shipyard_s", "ui/shipyard.mod", 1024),
]

SID_CFG = """MEMORY { RAM: start = $1000, size = $8000, file = %O; }
SEGMENTS { HDR: load = RAM, type = ro; CODE: load = RAM, type = ro;
           RODATA: load = RAM, type = ro; DATA: load = RAM, type = rw;
           BSS: load = RAM, type = rw, define = yes; }
"""
SID_STUB = """        .import _mus_start, _mus_tick
        .segment "HDR"
        jmp init                ; $1000: init
        jmp _mus_tick           ; $1003: play (each frame)
init:   lda #$0F            ; volume (the game's: sound64.c)
        sta $D418
        lda #<tune
        ldx #>tune
        jmp _mus_start
        .rodata
tune:   .incbin "%s"
"""


def psid(prg, name):
    """a PSID v2 file (PAL, 50 Hz) of prg (load address first)"""
    def text(t):
        return t.encode("latin1")[:31].ljust(32, b"\0")
    hdr = struct.pack(">4sHHHHHHHI", b"PSID", 2, 0x7C, 0, 0x1000, 0x1003,
                      1, 1, 0)
    hdr += text(name) + text("UQM (C64 by UQM64)") + text("CC BY-NC-SA 2.5")
    hdr += struct.pack(">HBBH", 0x0004, 0, 0, 0)
    return hdr + prg


def main():
    args = [a for a in sys.argv[1:] if a != "--sid"]
    if len(args) != 2:
        sys.exit(__doc__)
    base, out = args
    sid = "--sid" in sys.argv
    os.makedirs(out, exist_ok=True)
    tmp = tempfile.mkdtemp()
    player = os.path.join(tmp, "music.o")
    cfg = os.path.join(tmp, "sid.cfg")
    if sid:
        subprocess.run(["ca65", "-t", "c64", "-o", player,
                        os.path.join(HERE, "..", "game", "music_c64.s")],
                       check=True)
        open(cfg, "w").write(SID_CFG)
    total = 0
    for name, mod, loop, ov, budget in [s + (None,) for s in SONGS] + \
            [(n, f, True, {}, b) for n, f, b in TRIMMED]:
        ov = dict((k, v) for k, v in ov.items())
        data, frames, n = m2s.convert_song(os.path.join(base, mod), ov, loop,
                                           budget)
        if budget is not None and len(data) > budget:
            sys.exit("mkmusic: %s: %d bytes, over its %d" % (name, len(data),
                                                              budget))
        path = os.path.join(out, name + ".bin")
        with open(path, "wb") as f:
            f.write(data)
        total += len(data)
        print("%-10s %5d bytes %5.1f s%s %4d notes"
              % (name, len(data), frames / 50.0, " loop" if loop else "    ",
                 n))
        if sid:
            s = os.path.join(tmp, name + ".s")
            open(s, "w").write(SID_STUB % os.path.abspath(path))
            subprocess.run(["ca65", "-t", "c64", "-o", s[:-2] + ".o", s],
                           check=True)
            prg = os.path.join(tmp, name + ".prg")
            subprocess.run(["ld65", "-C", cfg, "-o", prg, s[:-2] + ".o",
                            player], check=True)
            raw = open(prg, "rb").read()
            with open(os.path.join(out, name + ".sid"), "wb") as f:
                f.write(psid(struct.pack("<H", 0x1000) + raw, name))
    print("mkmusic: %d tunes, %d bytes" % (len(SONGS) + len(TRIMMED),
                                            total))


if __name__ == "__main__":
    main()
