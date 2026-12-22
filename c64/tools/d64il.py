#!/usr/bin/env python3
"""d64il.py - lay a D64's files out again with another sector interleave.

c1541 writes files as the 1541's DOS does: each next sector 10 further
on the track (interleave 10).  The fast loader (game/drive1541.s) needs
about 4 sector times (zone 1: 9.5 ms each) to send a sector, so with 10
it waits for most of them; a smaller interleave reads a file faster
(C64FULLUQMPORT.md section 4).  The files keep their names, order and
sizes; the directory and the BAM are rewritten to match.

usage: tools/d64il.py DISK IL     (in place)
"""
import sys

def nsect(t):
    return 21 if t <= 17 else 19 if t <= 24 else 18 if t <= 30 else 17

OFF = {}
o = 0
for t in range(1, 36):
    OFF[t] = o
    o += nsect(t) * 256
SIZE = o                                     # 174848

def blk(d, t, s):
    return d[OFF[t] + s * 256: OFF[t] + s * 256 + 256]

def put(d, t, s, b):
    d[OFF[t] + s * 256: OFF[t] + s * 256 + 256] = b

def main():
    path, il = sys.argv[1], int(sys.argv[2])
    d = bytearray(open(path, "rb").read())
    if len(d) != SIZE:
        sys.exit("d64il: %s: not a 35 track D64 without error bytes" % path)
    # the files, in directory order: (dir t, s, entry offset, blocks)
    files = []
    t, s = 18, 1
    seen = set()
    while t and (t, s) not in seen:
        seen.add((t, s))
        b = blk(d, t, s)
        for e in range(8):
            ent = b[e * 32: e * 32 + 32]
            if ent[2] & 0x80 and ent[3]:     # a closed file with data
                data = []
                ft, fs = ent[3], ent[4]
                chain = set()
                while ft:
                    if (ft, fs) in chain:
                        sys.exit("d64il: a looping file")
                    chain.add((ft, fs))
                    fb = blk(d, ft, fs)
                    data.append(bytes(fb[2:]) if fb[0] else
                                bytes(fb[2: fb[1] + 1]))
                    ft, fs = fb[0], fb[1]
                files.append((t, s, e * 32, data))
        t, s = b[0], b[1]
    # all sectors but track 18 free, then each file again
    used = {(18, x) for x in range(nsect(18))}
    order = []                               # tracks: 17, 19, 16, 20, ...
    for k in range(1, 18):
        order += [x for x in (18 - k, 18 + k) if 1 <= x <= 35]
    ti, sec = 0, 0
    for (dt, ds, eo, data) in files:
        chainpos = []
        for _ in data:
            while True:
                tr = order[ti]
                n = nsect(tr)
                free = [x for x in range(n) if (tr, (sec + x) % n) not in used]
                if free:
                    sec = (sec + free[0]) % n
                    break
                ti += 1
                if ti >= len(order):
                    sys.exit("d64il: the disk is full")
                sec = 0
            used.add((tr, sec))
            chainpos.append((tr, sec))
            sec = (sec + il) % nsect(tr)
        for i, (tr, sc) in enumerate(chainpos):
            chunk = data[i]
            b = bytearray(256)
            if i + 1 < len(chainpos):
                b[0], b[1] = chainpos[i + 1]
            else:
                b[0], b[1] = 0, len(chunk) + 1
            b[2: 2 + len(chunk)] = chunk
            put(d, tr, sc, b)
        db = bytearray(blk(d, dt, ds))
        db[eo + 3], db[eo + 4] = chainpos[0]
        put(d, dt, ds, db)
    # the BAM (18/0): free counts and bitmaps of all tracks but 18
    bam = bytearray(blk(d, 18, 0))
    for tr in range(1, 36):
        if tr == 18:
            continue
        n = nsect(tr)
        bits = 0
        for x in range(n):
            if (tr, x) not in used:
                bits |= 1 << x
        o = 4 * tr
        bam[o] = bin(bits).count("1")
        bam[o + 1: o + 4] = bytes([bits & 255, bits >> 8 & 255, bits >> 16])
    put(d, 18, 0, bam)
    open(path, "wb").write(d)
    print("d64il: %s: %d files, interleave %d" % (path, len(files), il))

main()
