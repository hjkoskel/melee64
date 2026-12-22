#!/usr/bin/env python3
"""chkdata.py - check the files the game loads during a battle (make chkdata).

  - data/digi/dNN (tools/mkdigi.py): parsed as digi_c64.s reads them: a
    count >= 1 (bit 7: the race has an eNN too), each sound's
    header (a timer for 2..8 kHz, a length that stays inside the file,
    frames that match), nothing left over, the whole within the slot's
    buffer (DIGI_BUF);
  - data/digi/eNN, the same way: within the code slot's tail (from
    RACE_TAIL_OFFSET), and the race's code (ovl/RNNA, RNNB) ending
    before it;
  - data/pics/pNN (tools/mkpic.py): a picture of at most 14 x 13 cells
    and 160 characters, its screen codes and colours valid, its packed
    characters unpacking to exactly their size, then its description
    (1-5 lines of at most 38 screen codes), nothing left over;
  - the disk image (default melee64.d64; needs VICE's c1541): the program
    and, for each of the 25 ships, the sprites sNN, the code rNNa / rNNb,
    the sounds dNN and the picture pNN, each file the size of its
    source.

Exit status 1 on any problem.
"""
import os
import re
import subprocess
import sys

NUM_SHIPS = 25
PAL_CLOCK = 985248
FRAME_CYCLES = 19656
HDR = 5


def cdefine(path, name):
    for line in open(path):
        m = re.match(r"\s*#\s*define\s+%s\s+(0x[0-9A-Fa-f]+|\d+)[uU]?\b"
                     % name, line)
        if m:
            return int(m.group(1), 0)
    sys.exit("chkdata: no %s in %s" % (name, path))


def check_digi(path, buf, bad):
    data = open(path, "rb").read()
    if len(data) < 3:
        bad.append("%s: too short" % path)
        return
    b = data[2:]                           # after the load address
    if len(b) > buf:
        bad.append("%s: %d bytes, the buffer holds %d" % (path, len(b), buf))
    n = b[0] & 0x7F                         # bit 7: an eNN file too
    if n < 1:
        bad.append("%s: no sounds (the first is the weapon's / extra)"
                   % path)
    p = 1
    for k in range(n):
        if p + HDR > len(b):
            bad.append("%s: sound %d: header past the end" % (path, k))
            return
        timer = b[p] | b[p + 1] << 8
        length = b[p + 2] | b[p + 3] << 8
        frames = b[p + 4]
        rate = PAL_CLOCK / (timer + 1)
        if not 2000 <= rate <= 8000:
            bad.append("%s: sound %d: %.0f Hz" % (path, k, rate))
        if length == 0:
            bad.append("%s: sound %d: empty" % (path, k))
        want = -(-length * 2 * (timer + 1) // FRAME_CYCLES)
        if frames != want:
            bad.append("%s: sound %d: %d frames, %d by its length"
                       % (path, k, frames, want))
        p += HDR + length
        if p > len(b):
            bad.append("%s: sound %d: samples past the end" % (path, k))
            return
    if p != len(b):
        bad.append("%s: %d bytes after the last sound" % (path, len(b) - p))


def check_pic(path, bad):
    b = open(path, "rb").read()[2:]
    if len(b) < 5:
        bad.append("%s: too short" % path)
        return
    w, h, n = b[0], b[1], b[2]
    if not (1 <= w <= 14 and 1 <= h <= 13 and n <= 160):
        bad.append("%s: %d x %d cells, %d characters" % (path, w, h, n))
        return
    codes, cols = b[5:5 + w * h], b[5 + w * h:5 + 2 * w * h]
    if any(c != 32 and not 96 <= c < 96 + n for c in codes):
        bad.append("%s: a screen code outside the picture's characters" % path)
    if any(c & ~7 != 8 for c in cols):
        bad.append("%s: a colour that is not multicolour 0-7" % path)
    if b[3] > 15 or b[4] > 15:
        bad.append("%s: shared colours %d, %d" % (path, b[3], b[4]))
    # the zero-RLE characters (render64.c r64_unpack)
    z, i, out = b[5 + 2 * w * h:], 0, 0
    while out < n * 8 and i < len(z):
        if z[i]:
            out, i = out + 1, i + 1
        else:
            if i + 1 >= len(z) or z[i + 1] == 0:
                bad.append("%s: a bad zero run" % path)
                return
            out, i = out + z[i + 1], i + 2
    if out != n * 8:
        bad.append("%s: the characters unpack to %d bytes (%d)"
                   % (path, out, n * 8))
        return
    # the description: lines, then per line a colour and screen codes
    t = z[i:]
    if not t or not 1 <= t[0] <= 5:
        bad.append("%s: no description" % path)
        return
    j = 1
    for k in range(t[0]):
        if j >= len(t) or t[j] > 7:
            bad.append("%s: description line %d: a bad colour" % (path, k))
            return
        end = t.find(b"\0", j + 1)
        if end < 0 or end - j - 1 > 38:
            bad.append("%s: description line %d: too long" % (path, k))
            return
        if any(c > 63 for c in t[j + 1:end]):
            bad.append("%s: description line %d: not a screen code" % (path, k))
        j = end + 1
    if j != len(t):
        bad.append("%s: %d bytes after the description" % (path, len(t) - j))


def disk_files(d64):
    out = subprocess.run(["c1541", d64, "-list"], capture_output=True,
                         text=True).stdout
    files = {}
    for line in out.splitlines():
        m = re.match(r'\s*(\d+)\s+"([^"]+)"\s+prg', line)
        if m:
            files[m.group(2)] = int(m.group(1))
    return files


def blocks(size):
    return max(1, -(-size // 254))


def main():
    d64 = sys.argv[1] if len(sys.argv) > 1 else "melee64.d64"
    ovl = sys.argv[2] if len(sys.argv) > 2 else "ovl"
    bad = []
    buf = cdefine("game/render64.c", "DIGI_BUF")
    toff = cdefine("game/race64.h", "RACE_TAIL_OFFSET")
    tbuf = cdefine("game/race64.h", "RACE_SLOT_SIZE") - toff
    tails = []
    for t in range(NUM_SHIPS):
        d = "data/digi/d%02d" % t
        check_digi(d, buf, bad)
        check_pic("data/pics/p%02d" % t, bad)
        if os.path.exists(d) and open(d, "rb").read()[2] & 0x80:
            tails.append(t)
            check_digi("data/digi/e%02d" % t, tbuf, bad)
            for f in ("%s/R%02dA" % (ovl, t), "%s/R%02dB" % (ovl, t)):
                if os.path.exists(f) and os.path.getsize(f) - 2 > toff:
                    bad.append("%s: %d bytes of code, its sounds (e%02d) "
                               "start at %d" % (f, os.path.getsize(f) - 2,
                                                t, toff))
    files = disk_files(d64)
    if "melee64" not in files:
        bad.append("%s: no program" % d64)
    # the mode programs (name=file, C64FULLUQMPORT.md section 5): on the
    # disk at their files' sizes, each ending at the resident block
    res_base = cdefine("game/res64.h", "RES_BASE")
    for arg in sys.argv[3:]:
        name, src = arg.split("=", 1)
        if name not in files:
            bad.append("%s: no program %s" % (d64, name))
            continue
        if files[name] != blocks(os.path.getsize(src)):
            bad.append("%s: %s is %d blocks, %s %d" % (
                d64, name, files[name], src, blocks(os.path.getsize(src))))
        data = open(src, "rb").read()
        if (data[0] | data[1] << 8) + len(data) - 2 != res_base:
            bad.append("%s: does not end at RES_BASE $%04X" % (src, res_base))
    for t in range(NUM_SHIPS):
        want = {"s%02d" % t: "data/ships/s%02d.spr" % t,
                "d%02d" % t: "data/digi/d%02d" % t,
                "p%02d" % t: "data/pics/p%02d" % t,
                "r%02da" % t: "%s/R%02dA" % (ovl, t),
                "r%02db" % t: "%s/R%02dB" % (ovl, t)}
        if t in tails:
            want["e%02d" % t] = "data/digi/e%02d" % t
        for name, src in want.items():
            if name not in files:
                bad.append("%s: no file %s" % (d64, name))
            elif os.path.exists(src) and files[name] != blocks(os.path.getsize(src)):
                bad.append("%s: %s is %d blocks, %s %d" % (
                    d64, name, files[name], src, blocks(os.path.getsize(src))))
    for b in bad:
        print("FAIL " + b)
    print("chkdata: %d sound files, %d pictures, %d files on %s: %s" % (
        NUM_SHIPS + len(tails), NUM_SHIPS, len(files), d64, "FAILED" if bad else "all good"))
    sys.exit(1 if bad else 0)


main()
