#!/usr/bin/env python3
"""mktext.py - the dialogue's text for the C64 (C64FULLUQMPORT.md section
7.9, make commtext): each script's .txt (UQM's conversation phrases, as
`test_commwalk --texts` lists them: "id name path") into its banks, its
player part and its index, files for the disk and for tools/mkcomm.py.

usage: test_commwalk --texts CONTENT | mktext.py OUTDIR

A phrase (a "#(NAME) clip" header, then its lines) is its lines joined
with RETURN (13), in PETSCII (cc65's charmap: the C strings the scripts
build answers with are PETSCII too), and a 0.  The player's phrases (a
name in lower case: the responses, strings.h) are the player part, at
most PLAYER bytes: they go with the script's overlay (a response menu
never waits for the disk).  The alien's go into banks of at most BANK
bytes, in order; a bank is packed (tools/pack.py's format) to unpack in
place: its file loads to end at TEXT_END = TEXT_BUF + BANK + MARGIN, is
unpacked to TEXT_BUF, never overtaking what is still to read (checked
here, for every bank).  (TEXT_BUF, BANK, MARGIN: game/commrt64.h.)

    t<id><b>   bank b of script id (2 digits): its load address, the
               packed bank and the load address again (main_comm.c
               load_packed finds the data there)
    p<id>      (build only) the player part, the phrases one after another
    x<id>      (build only) the index: the phrases (word), and for each
               phrase 1.. its bank (PLAYER_BANK: the player part; bit 7:
               it has its own voice clip, else it joins the last
               subtitle) and its offset there (word)

Every bank is unpacked again here and must equal its phrases.
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def define(name):
    """a #define of game/commrt64.h"""
    for line in open(os.path.join(HERE, "..", "game", "commrt64.h")):
        f = line.split()
        if len(f) >= 3 and f[0] == "#define" and f[1] == name:
            return int(f[2].rstrip("u"), 0)
    raise ValueError("no %s in game/commrt64.h" % name)


BANK = define("COMM_BANK")
MARGIN = define("COMM_MARGIN")
TEXT_BUF = define("COMM_TEXT_BUF")
TEXT_END = TEXT_BUF + BANK + MARGIN
PLAYER = define("COMM_PLAYER_MAX")
PLAYER_BANK = 0x7F
spec = importlib.util.spec_from_file_location(
    "pack", os.path.join(HERE, "pack.py"))
pk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pk)


def petscii(s):
    out = bytearray()
    for ch in s:
        c = ord(ch)
        if ch == "\n":
            out.append(13)
        elif ch == "\t":
            out.append(32)
        elif ch == "`":
            out.append(39)          # (an opening quote: ')
        elif 0x61 <= c <= 0x7A:
            out.append(c - 0x20)
        elif 0x41 <= c <= 0x5A:
            out.append(c + 0x80)
        elif 0x20 <= c <= 0x5D and c != 0x5C:
            out.append(c)
        else:
            raise ValueError("no PETSCII for %r" % ch)
    return bytes(out)


def phrases(path):
    """(text, has_clip, player's) of each phrase, as tools/commwalk.c
    reads them"""
    out = []
    for line in open(path, encoding="utf-8"):
        line = line.rstrip("\r\n")
        if line.startswith("#("):
            e = line.find(")")
            name = line[2:e]
            out.append([[], "." in line[e:], name == name.lower()])
        elif out:
            out[-1][0].append(line)
    return [("\n".join(t).rstrip("\n"), c, p) for t, c, p in out]


def pack_in_place(data, out_start, end):
    """the file of data packed to unpack in place: its load address L,
    the packed data, L again, ending at end; unpacked to out_start up,
    never overtaking the reading (pack.decode checks it from its
    OUT_START: the same distances) and unpacked again here to data"""
    packed = pk.encode(data, pk.parse(data))
    load = end - 2 - len(packed)
    if load < out_start:
        raise ValueError("packs to more than its room")
    segs = pk.decode(packed, pk.OUT_START + load - out_start)
    if len(segs) != 1 or segs[0][1] != data:
        raise ValueError("does not unpack to itself")
    a = bytes((load & 255, load >> 8))
    return a + packed + a


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: test_commwalk --texts CONTENT | mktext.py OUTDIR")
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    tot_in = tot_out = files = 0
    for line in sys.stdin:
        sid, name, path = line.split()
        sid = int(sid)
        ph = phrases(path)
        banks = [bytearray()]
        player = bytearray()
        index = []
        for text, clip, mine in ph:
            t = petscii(text) + b"\0"
            if mine:
                index.append((PLAYER_BANK, clip, len(player)))
                player += t
                continue
            if len(t) > BANK:
                raise ValueError("%s: a phrase over a bank" % path)
            if len(banks[-1]) + len(t) > BANK:
                banks.append(bytearray())
            index.append((len(banks) - 1, clip, len(banks[-1])))
            banks[-1] += t
        if len(banks) > 10:
            raise ValueError("%s: more than 10 banks" % path)
        if len(player) > PLAYER:
            raise ValueError("%s: the player's phrases over %d bytes"
                             % (path, PLAYER))
        sizes = []
        for b, data in enumerate(banks):
            f = pack_in_place(bytes(data), TEXT_BUF, TEXT_END)
            sizes.append(len(f) - 2)
            with open(os.path.join(out, "t%02d%d" % (sid, b)), "wb") as g:
                g.write(f)
            tot_in += len(data)
            tot_out += len(f) - 2
            files += 1
        with open(os.path.join(out, "p%02d" % sid), "wb") as f:
            f.write(player)
        x = bytearray((len(index) & 255, len(index) >> 8))
        for b, clip, off in index:
            x += bytes((b | (0x80 if clip else 0), off & 255, off >> 8))
        with open(os.path.join(out, "x%02d" % sid), "wb") as f:
            f.write(x)
        print("%2d %-12s %3d phrases, %6d -> %6d bytes in %d banks, "
              "player %4d" % (sid, name, len(ph), sum(map(len, banks)),
                              sum(sizes), len(banks), len(player)))
    print("mktext: the banks %d -> %d bytes (%d%%), %d files"
          % (tot_in, tot_out, tot_out * 100 // max(tot_in, 1), files))


if __name__ == "__main__":
    main()
