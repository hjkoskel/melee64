#!/usr/bin/env python3
"""lzb.py - the byte-oriented LZ format of UQM64's mode programs
(tools/pack.py --lzb; unpacked by game/unlzb.inc in the resident block's
switch, C64FULLUQMPORT.md section 4): about 37 cycles an output byte on
the 6502, against the bit format's 125 (tools/pack.py), for about a
tenth more bytes.

A stream of tokens, each a byte O LLL MMMM, then its literals, then its
match:

    O LLL MMMM
    [n]              LLL = 7: n more literals (0..233: a token's
                     literals are 240 at most, so the unpacker's one
                     index for them and a short match stays below 256)
    literals         LLL (or 7 + n) bytes, copied
    [offset]         MMMM != 0: the match's offset less 1: one byte if
                     O = 0 (1..256 back), else two, low byte first
    [e]              MMMM = 15: the length is 16 + e (e < 255), or
    [lo hi]          (e = 255) the next two bytes
                     MMMM 1..14: the length is MMMM + 1 (2..15)

A token of 0 ends the stream; $80 ends the segment (its next byte the
page the next segment goes to, a new stream with its own history).  A
token with literals and MMMM = 0 has no match.

The parse is optimal in bytes (dynamic programming over every position,
the nearest MAX_CAND earlier matches of each).
"""
import sys

MAX_CAND = 64
MAX_LEN = 0xFFFF
LIT_MAX = 240


def lit_cost(n):
    return n + (1 if n >= 7 else 0)


def len_cost(m):
    if m < 16:
        return 0
    return 1 if m - 16 < 255 else 3


def matches(data):
    """per position: [(length, offset)], the longest per offset class"""
    n = len(data)
    chains = {}
    out = [None] * n
    for i in range(n - 1):
        k = data[i] | data[i + 1] << 8
        lst = chains.setdefault(k, [])
        cands = lst[-MAX_CAND:][::-1]
        lst.append(i)
        best = {}                       # offset bytes (1/2) -> (len, off)
        for j in cands:
            off = i - j
            ob = 1 if off <= 256 else 2
            if ob in best and best[ob][0] >= n - i:
                continue
            lo, hi = 2, min(MAX_LEN, n - i)
            while lo < hi:
                m = (lo + hi + 1) // 2
                if data[j:j + m] == data[i:i + m]:
                    lo = m
                else:
                    hi = m - 1
            if data[j:j + lo] != data[i:i + lo]:
                continue
            if ob not in best or lo > best[ob][0]:
                best[ob] = (lo, off)
        if best:
            out[i] = best
    return out


def parse(data):
    """the cheapest tokens from each position to the end (bytes)"""
    n = len(data)
    INF = float("inf")
    cost = [INF] * (n + 1)              # a token starts here
    mcost = [INF] * (n + 1)             # a match starts here (its bytes on)
    mhow = [None] * (n + 1)
    cost[n] = 1                         # the end's token
    xmin = [INF] * (n + 2)              # min(mcost, cost) from j
    xmin[n] = cost[n]
    how = [None] * (n + 1)
    ms = matches(data)
    for i in range(n - 1, -1, -1):
        # the match at i, at each length its offset class's cheapest
        if ms[i]:
            for ob, (top, off) in ms[i].items():
                for m in range(2, top + 1):
                    c = ob + len_cost(m) + cost[i + m]
                    if c < mcost[i]:
                        mcost[i], mhow[i] = c, (m, off)
        # a token from i: L literals then a match at i + L, or none
        best, bh = 1 + mcost[i], (0, True)
        for L in range(1, min(LIT_MAX, n - i) + 1):
            j = i + L
            base = 1 + lit_cost(L)
            if base + mcost[j] < best:
                best, bh = base + mcost[j], (L, True)
            if base + cost[j] < best:
                best, bh = base + cost[j], (L, False)
            if base + 1 >= best:
                break                   # (each rest costs 1 at least)
        cost[i], how[i] = best, bh
    return how, mhow


def encode(data, how, mhow, more=None):
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        L, has = how[i]
        if has:
            m, off = mhow[i + L]
        tok = (7 if L >= 7 else L) << 4
        if has:
            tok |= (15 if m >= 16 else m - 1)
            if off > 256:
                tok |= 0x80
        out.append(tok)
        if L >= 7:
            out.append(L - 7)
        out += data[i:i + L]
        i += L
        if has:
            out.append((off - 1) & 255)
            if off > 256:
                out.append((off - 1) >> 8)
            if m >= 16:
                if m - 16 < 255:
                    out.append(m - 16)
                else:
                    out += bytes([255, m & 255, m >> 8])
            i += m
    if more is None:
        out.append(0)
    else:
        out += bytes([0x80, more])
    return bytes(out)


def pack(data, more=None):
    how, mhow = parse(data)
    return encode(data, how, mhow, more)


def decode(packed, in_start, segs0):
    """the unpacker in Python, checking in-place safety (the packed data
    from in_start; a write below its end must stay below the next byte
    still to read): the segments, (address, data) in order"""
    segs = [[segs0, bytearray()]]
    end = in_start + len(packed)
    p = 0

    def put(b):
        a, o = segs[-1]
        w = a + len(o)
        if w < end and w >= in_start + p:
            raise ValueError("in-place unpacking overtakes the packed data")
        o.append(b)

    while True:
        tok = packed[p]
        p += 1
        if tok == 0:
            return [(a, bytes(o)) for a, o in segs if o]
        if tok == 0x80:
            segs.append([packed[p] * 256, bytearray()])
            p += 1
            continue
        L = (tok >> 4) & 7
        if L == 7:
            L += packed[p]
            p += 1
        for _ in range(L):
            b = packed[p]
            p += 1
            put(b)
        mm = tok & 15
        if mm:
            off = packed[p] + 1
            p += 1
            if tok & 0x80:
                off += packed[p] << 8
                p += 1
            if mm < 15:
                m = mm + 1
            else:
                e = packed[p]
                p += 1
                if e < 255:
                    m = 16 + e
                else:
                    m = packed[p] | packed[p + 1] << 8
                    p += 2
            o = segs[-1][1]
            for _ in range(m):
                put(o[len(o) - off])


if __name__ == "__main__":
    for f in sys.argv[1:]:
        d = open(f, "rb").read()[2:]
        pk = pack(d)
        assert decode(pk, 0x10000, 0)[0][1] == d
        print("lzb: %s %d -> %d (%.1f%%)" % (f, len(d), len(pk),
                                            100.0 * len(pk) / len(d)))
