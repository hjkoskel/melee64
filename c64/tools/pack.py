#!/usr/bin/env python3
"""pack.py - pack a C64 program (loaded at $0801, started by SYS) into a
self-unpacking one that loads faster (fewer disk blocks).

usage: pack.py [--test] IN.prg OUT.prg
       pack.py --stream END [--hi] [--ent] [--spr] [--top] [--lzb] IN.prg OUT

--test: the unpacked program is not started but saved back to the disk
(tools/packtest.sh compares it with IN.prg).

--stream END: a mode program for the resident block's switch
(game/res_c64.s, C64FULLUQMPORT.md section 5.3) instead: a file that loads
to L, chosen so that it ends exactly at END, holding the program's entry
(its SYS address), the packed data and L again (words low byte first):

    L:        entry
    L + 2:    the packed data
    END - 2:  L

--hi: and IN.prg.hi, if it is not empty, as a second segment for $C000
(the linker's IOSTAGE, prg.cfg: the program's start-up moves it under
the I/O, game/crt0_prg.s IO_STAGE); only UQM64's resident block unpacks
it (game/unpack.inc UNP_SEGS).

--ent: and IN.prg.ent, if it is not empty, as a segment for $E300 (the
linker's ENTRY, prg.cfg: the code a program runs only as it starts, in
the RAM its bitmap takes after; stream only, as --hi).  With segments
the stream starts with the mark of the first, and the program comes
last, from $0800 (a 0 before it): its in-place unpacking reads the
packed data's end, the other segments' are above it.

--spr: and IN.prg.spr, if it is not empty, as a segment for $E000
(HYPER's sprites and font, hyper.cfg SPR: hr_setup copies them into the
VIC's bank as HYPER starts; stream only).

--top: and IN.prg.top, if it is not empty, as a segment for $FE00 (the
linker's TOPCODE, prg.cfg: LANDER's unpacker for its files,
game/topunp_c64.s; stream only).

--lzb: the stream in tools/lzb.py's byte format (UQM64's resident block,
game/unlzb.inc: about 3 times faster to unpack, a tenth bigger) instead
of the bit format below (MELEE64's).

The switch unpacks it in place to $0801, upward, and jumps to the entry:
with the fast loader while the file still loads (each sector as it
comes: the reading is behind the loading), else after the KERNAL's LOAD
(L from END - 2).

Format (unpacked by tools/unpack_c64.s): a stream of items.  Bits come
MSB first from bit bytes interleaved with the stream's whole bytes (a bit
byte is read when the previous one is used up).  gamma(n), n >= 1: as
many 0 bits as n has bits after its leading 1, then n's bits from the
leading 1 down.

    0, gamma(L), L bytes                      L literal bytes
    1, gamma(H + 1), byte lo, gamma(N - 1)    copy N >= 2 bytes from
                                              H * 256 + lo + 1 bytes back
    1, gamma(256)                             the end
    1, gamma(257), byte page                  (--hi) the end of this
                                              segment: the next one goes
                                              to page * 256, a new bit
                                              stream with its own history

The parse is optimal for this format (dynamic programming over every
position, the nearest MAX_CAND earlier matches of each).  The result is
decoded again here and must equal the input, and the in-place unpacking
is simulated: the packed data ends at PACK_END and is read upward while
the program is written upward from $0801, which must never overtake the
reading.
"""
import os
import re
import subprocess
import sys
import tempfile

PACK_END = 0xD000           # the packed data ends below it ($C000-$CFFF: RAM)
OUT_START = 0x0801
HI_PAGE = 0xC0              # --hi: the second segment's page
ENT_PAGE = 0xE3             # --ent: its segment's page (after the loader's
                            # save, $E000-$E2FF: game/disk_c64.s DISK_SAVE)
ENT_SIZE = 0xFF40 - 0xE300  # (to the bitmap's end)
SPR_PAGE, SPR_SIZE = 0xE0, 0x1FFA   # --spr
TOP_PAGE, TOP_SIZE = 0xFE, 0x0140   # --top (to $FF3F)
MAX_LIT = 256               # longest literal run tried by the parse
MAX_CAND = 48               # earlier matches tried per position
MAX_LEN = 4096


def gbits(n):
    return 2 * n.bit_length() - 1


class Writer:
    def __init__(self):
        self.out = bytearray()
        self.bitpos = None      # index of the current bit byte
        self.nbits = 8

    def bit(self, b):
        if self.nbits == 8:
            self.bitpos = len(self.out)
            self.out.append(0)
            self.nbits = 0
        if b:
            self.out[self.bitpos] |= 0x80 >> self.nbits
        self.nbits += 1

    def gamma(self, n):
        k = n.bit_length() - 1
        for _ in range(k):
            self.bit(0)
        for i in range(k, -1, -1):
            self.bit((n >> i) & 1)

    def byte(self, v):
        self.out.append(v)


def parse(data):
    """the cheapest items from each position to the end (bits)"""
    n = len(data)
    INF = float("inf")
    cost = [INF] * (n + 1)
    step = [None] * (n + 1)
    cost[n] = 1 + gbits(256)                    # the end marker
    # earlier positions of each 2-byte prefix, nearest last
    chains = {}
    prev = [[] for _ in range(n)]
    for i in range(n - 1):
        k = data[i] | data[i + 1] << 8
        lst = chains.setdefault(k, [])
        prev[i] = lst[-MAX_CAND:][::-1]
        lst.append(i)
    for i in range(n - 1, -1, -1):
        # literal runs
        best, how = INF, None
        top = min(MAX_LIT, n - i)
        for L in range(1, top + 1):
            c = 1 + gbits(L) + 8 * L + cost[i + L]
            if c < best:
                best, how = c, ("L", L)
        # matches: per length, the cheapest offset that reaches it
        if i < n - 1:
            hc = {}                             # max length -> least offset cost
            for j in prev[i]:
                # length of the match at j (binary search on slices)
                lo, hi = 2, min(MAX_LEN, n - i)
                while lo < hi:
                    m = (lo + hi + 1) // 2
                    if data[j:j + m] == data[i:i + m]:
                        lo = m
                    else:
                        hi = m - 1
                if data[j:j + lo] != data[i:i + lo]:
                    continue
                off = i - j
                c = gbits(((off - 1) >> 8) + 1) + 8
                if lo not in hc or c < hc[lo][0]:
                    hc[lo] = (c, off)
            if hc:
                # sweep lengths from the longest down: the cheapest offset
                # among those reaching at least this length
                lens = sorted(hc, reverse=True)
                cur = None
                k = 0
                for length in range(lens[0], 1, -1):
                    while k < len(lens) and lens[k] >= length:
                        if cur is None or hc[lens[k]][0] < cur[0]:
                            cur = hc[lens[k]]
                        k += 1
                    c = 1 + cur[0] + gbits(length - 1) + cost[i + length]
                    if c < best:
                        best, how = c, ("M", length, cur[1])
        cost[i], step[i] = best, how
    return step


def encode(data, step, more=None):
    """more: the next segment's page (gamma(257) and it at the end)"""
    w = Writer()
    i = 0
    while i < len(data):
        s = step[i]
        if s[0] == "L":
            w.bit(0)
            w.gamma(s[1])
            for b in data[i:i + s[1]]:
                w.byte(b)
            i += s[1]
        else:
            length, off = s[1], s[2]
            w.bit(1)
            w.gamma(((off - 1) >> 8) + 1)
            w.byte((off - 1) & 255)
            w.gamma(length - 1)
            i += length
    w.bit(1)
    if more is None:
        w.gamma(256)
    else:
        w.gamma(257)
        w.byte(more)
    return bytes(w.out)


def decode(packed, in_start):
    """the unpacker in Python, checking in-place safety: returns the
    segments, (address, data) in the stream's order (the first one at
    OUT_START unless a segment's mark comes first)"""
    segs = [[OUT_START, bytearray()]]
    pos = [0]
    bitbuf = [0x80]
    end = in_start + len(packed)

    def getbyte():
        b = packed[pos[0]]
        pos[0] += 1
        return b

    def getbit():
        bitbuf[0] = (bitbuf[0] << 1) & 0x1FF
        c = bitbuf[0] >> 8
        bitbuf[0] &= 0xFF
        if bitbuf[0] == 0:
            b = getbyte()
            c = b >> 7
            bitbuf[0] = ((b << 1) | 1) & 0xFF
        return c

    def gamma():
        k = 0
        while getbit() == 0:
            k += 1
        v = 1
        for _ in range(k):
            v = v << 1 | getbit()
        return v

    def put(b):
        # the byte goes to its segment's address + its length; below the
        # packed data's end it must stay below the next unread packed
        # byte (in_start + pos), the in-place unpacking
        a, out = segs[-1]
        if a + len(out) < end and a + len(out) >= in_start + pos[0]:
            raise ValueError("in-place unpacking overtakes the packed data")
        out.append(b)

    while True:
        if getbit() == 0:
            for _ in range(gamma()):
                put(getbyte())
        else:
            h = gamma()
            if h == 256:
                return [(a, bytes(o)) for a, o in segs if o]
            if h == 257:
                segs.append([getbyte() * 256, bytearray()])
                bitbuf[0] = 0x80
                continue
            out = segs[-1][1]
            off = (h - 1) * 256 + getbyte() + 1
            n = gamma() + 1
            for _ in range(n):
                put(out[len(out) - off])


def main():
    args = sys.argv[1:]
    test = "--test" in args
    if test:
        args.remove("--test")
    exts = []
    for opt, ext, page, size in (("--hi", ".hi", HI_PAGE, 0x1000),
                                 ("--ent", ".ent", ENT_PAGE, ENT_SIZE),
                                 ("--spr", ".spr", SPR_PAGE, SPR_SIZE),
                                 ("--top", ".top", TOP_PAGE, TOP_SIZE)):
        if opt in args:
            args.remove(opt)
            exts.append((ext, page, size))
    lzb = "--lzb" in args
    if lzb:
        args.remove("--lzb")
    stream = None
    if "--stream" in args:
        i = args.index("--stream")
        stream = int(args[i + 1].replace("$", "0x"), 0)
        del args[i:i + 2]
    src, dst = args[0], os.path.abspath(args[1])
    prg = open(src, "rb").read()
    load = prg[0] | prg[1] << 8
    if load != OUT_START:
        sys.exit("pack.py: %s loads at $%04X, not $0801" % (src, load))
    data = prg[2:]
    # the start address from the BASIC line: SYS nnnn
    m = re.search(rb"\x9e\s*(\d+)", data[:32])
    if not m:
        sys.exit("pack.py: no SYS line in %s" % src)
    entry = int(m.group(1))
    if OUT_START + len(data) > PACK_END:
        sys.exit("pack.py: program too long")
    more = []                       # the other segments: (address, data)
    for ext, page, size in exts:
        if os.path.exists(src + ext):
            d = open(src + ext, "rb").read()
            if not d:
                continue
            if stream is None or len(d) > size:
                sys.exit("pack.py: %s%s: a stream's, at most %d bytes"
                         % (src, ext, size))
            more.append((page * 256, d))
    if lzb and stream is None:
        sys.exit("pack.py: --lzb is for a stream")
    if lzb:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import lzb as fmt
        first = lambda page: bytes([0x80, page])
        enc = fmt.pack
        dec = lambda pk, a: fmt.decode(pk, a, OUT_START)
    else:
        first = lambda page: encode(b"", [], page)
        enc = lambda d, more=None: encode(d, parse(d), more)
        dec = decode
    if more:
        # the other segments first (above the packed data, they may come
        # at any time), the program last, from $0800 (a page; its byte 0
        # as BASIC has it): its in-place unpacking reads the data's end
        segs = more + [(OUT_START - 1, b"\0" + data)]
        packed = first(segs[0][0] >> 8)
        for (a, d), (na, _) in zip(segs, segs[1:] + [(None, None)]):
            packed += enc(d, None if na is None else na >> 8)
    else:
        segs = [(OUT_START, data)]
        packed = enc(data)
    if stream is not None:
        in_start = stream - 2 - len(packed)
        if dec(packed, in_start) != segs:
            sys.exit("pack.py: the packed data does not decode to the program")
        la = in_start - 2
        out = bytes([la & 255, la >> 8, entry & 255, entry >> 8]) + packed + \
            bytes([la & 255, la >> 8])
        open(dst, "wb").write(out)
        print("pack.py: %s %d bytes (%d blocks)%s -> %s %d bytes (%d blocks), "
              "loads at $%04X-$%04X" % (src, len(prg), -(-len(prg) // 254),
                                       "".join(" + %d for $%04X" % (len(d), a)
                                               for a, d in more),
                                       dst, len(out), -(-len(out) // 254),
                                       la, stream - 1))
        return
    in_start = PACK_END - len(packed)
    if decode(packed, in_start) != [(OUT_START, data)]:
        sys.exit("pack.py: the packed data does not decode to the program")
    here = os.path.dirname(os.path.abspath(__file__))
    with tempfile.TemporaryDirectory() as d:
        open(os.path.join(d, "packed.bin"), "wb").write(packed)
        open(os.path.join(d, "pack.inc"), "w").write(
            "PACK_LEN = %d\nPACK_END = $%04X\nENTRY = %d\nOUT_START = $%04X\n"
            "OUT_END = $%04X\n%s"
            % (len(packed), PACK_END, 0x02A7 if test else entry, OUT_START,
               OUT_START + len(data), "TESTDUMP = 1\n" if test else ""))
        cfg = os.path.join(d, "unpack.cfg")
        open(cfg, "w").write(
            "MEMORY { LOADADDR: file = %O, start = $07FF, size = 2;\n"
            "         MAIN: file = %O, start = $0801, size = $C7FF; }\n"
            "SEGMENTS { LOADADDR: load = LOADADDR, type = ro;\n"
            "           CODE: load = MAIN, type = rw; }\n")
        obj = os.path.join(d, "unpack.o")
        for cmd in (["ca65", "-I", d, "-I", os.path.join(here, "..", "game"),
                     "-o", obj,
                     os.path.join(here, "unpack_c64.s")],
                    ["ld65", "-C", cfg, "-o", dst, obj]):
            r = subprocess.run(cmd, capture_output=True, text=True,
                               cwd=d)
            if r.returncode != 0 or r.stdout or r.stderr:
                sys.exit("pack.py: %s\n%s%s" % (" ".join(cmd), r.stdout, r.stderr))
    blocks = lambda size: -(-size // 254)
    print("pack.py: %s %d bytes (%d blocks) -> %s %d bytes (%d blocks), "
          "%.0f%%" % (src, len(prg), blocks(len(prg)), dst,
                      os.path.getsize(dst), blocks(os.path.getsize(dst)),
                      100.0 * os.path.getsize(dst) / len(prg)))


if __name__ == "__main__":
    main()
