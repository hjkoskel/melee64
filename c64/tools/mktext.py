#!/usr/bin/env python3
"""mktext.py - the dialogue's text for the C64 (C64FULLUQMPORT.md section
7.9, make commtext): each script's .txt (UQM's conversation phrases, as
`test_commwalk --texts` lists them: "id name path") into its banks, its
player part and its index, files for the disk and for tools/mkcomm.py.

usage: test_commwalk --texts CONTENT | mktext.py [--dict] OUTDIR

A phrase (a "#(NAME) clip" header, then its lines) is its lines joined
with RETURN (13), in PETSCII (cc65's charmap: the C strings the scripts
build answers with are PETSCII too), and a 0.

The phrases are kept tokenized: the dictionary (data/commdict64.h, in
git; --dict makes it again from the phrases: slow) gives up to 255 byte
codes each a pair of codes, a pair's code taking its place, the pairs
found in order (byte pair coding, the most frequent pair first). A
literal byte that is a pair's code or ESC is ESC and itself.  The
dictionary's two tables: comm_dict_a[c] the pair's first code (0: c is
no pair), comm_dict_b[c] its second; ESC: a 0, b 1.  (game/ctext_c64.s
expands them; a pair's second may be the phrase's 0.)

The player's phrases (a name in lower case: the responses, strings.h)
are the player part: they go with the script's overlay (a response menu
never waits for the disk), tokenized at the end of their room, which the
COMM program expands them over as the overlay is loaded, never
overtaking what is still to read (the room is made big enough for it);
at most PLAYER bytes expanded.  The alien's go into banks of at most
TBANK bytes tokenized, in order, a bank's file at most TLOAD_END -
PHRASE bytes; a bank is packed (tools/pack.py's format), its file loads
to end at TLOAD_END and is unpacked to
TBANK_BUF (the RAM under the I/O); a phrase is expanded to PHRASE as it
is wanted, at most PHRASE_MAX bytes.  (game/commrt64.h.)

    t<id><b>   bank b of script id (2 digits): its load address, the
               packed bank and the load address again (main_comm.c
               load_bank finds the data there)
    p<id>      (build only) the player part: the room's free part before
               the tokens (word), then the room (zeros, then the tokens)
    x<id>      (build only) the index: the phrases (word), and for each
               phrase 1.. its bank (PLAYER_BANK: the player part; bit 7:
               it has its own voice clip, else it joins the last
               subtitle) and its offset there (word: in the bank, the
               tokens'; in the player part, the expanded text's)

Every bank is unpacked and expanded again here and must equal its
phrases, the player part too.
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
TBANK = define("COMM_TBANK")
TLOAD_END = define("COMM_TLOAD_END")
PHRASE_MAX = define("COMM_PHRASE_MAX")
PHRASE = define("COMM_PHRASE")
DICT = os.path.join(HERE, "..", "data", "commdict64.h")
DICT_RARE = 20                      # the rarest literals: ESC and themselves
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


# --- the dictionary (byte pair coding) -----------------------------------

ESCAPED = 1000                      # (training: ESCAPED + b, a literal kept)


def merge(seq, a, b, code):
    """each a, b in seq (left to right) made code"""
    out = []
    i, n = 0, len(seq)
    while i < n:
        if i + 1 < n and seq[i] == a and seq[i + 1] == b:
            out.append(code)
            i += 2
        else:
            out.append(seq[i])
            i += 1
    return out


def train(texts):
    """the dictionary of the phrases texts (each ending in its 0): ESC
    and the pairs (code, a, b) in order"""
    count = {}
    for t in texts:
        for c in t:
            count[c] = count.get(c, 0) + 1
    rare = sorted((c for c in count if c), key=lambda c: (count[c], c))
    rare = set(rare[:DICT_RARE])
    free = [c for c in range(1, 256) if c not in count or c in rare]
    esc = free.pop(0)
    seqs = [[ESCAPED + c if c in rare else c for c in t] for t in texts]
    rules = []
    for code in free:
        pairs = {}
        for s in seqs:
            for i in range(len(s) - 1):
                a, b = s[i], s[i + 1]
                if a and a < ESCAPED and b < ESCAPED:
                    pairs[(a, b)] = pairs.get((a, b), 0) + 1
        if not pairs:
            break
        (a, b), n = max(pairs.items(), key=lambda kv: (kv[1], -kv[0][0],
                                                         -kv[0][1]))
        if n < 3:
            break
        rules.append((code, a, b))
        seqs = [merge(s, a, b, code) if a in s else s for s in seqs]
    return esc, rules


def write_dict(esc, rules):
    ta, tb = [0] * 256, [0] * 256
    for code, a, b in rules:
        ta[code], tb[code] = a, b
    tb[esc] = 1
    with open(DICT, "w") as f:
        f.write("/* commdict64.h - the dialogue's dictionary (byte pair "
                "coding): made by\n * tools/mktext.py --dict, read by it "
                "and by game/ctext_c64.s (main_comm.c\n * includes it "
                "once). comm_dict_a[c]: pair c's first code, 0: c is no\n"
                " * pair; comm_dict_b[c]: its second; ESC (a 0, b 1): the "
                "next byte is itself.\n * The pairs in order (code a b), PAIRS")
        for i in range(0, len(rules), 10):
            f.write("\n * " + " ".join("%02x%02x%02x" % r
                                       for r in rules[i:i + 10]))
        f.write(" */\n#define COMM_ESC 0x%02X\n#define COMM_PAIRS %d\n"
                % (esc, len(rules)))
        for name, t in (("a", ta), ("b", tb)):
            f.write("const ph_u8 comm_dict_%s[256] =\n{\n" % name)
            for i in range(0, 256, 16):
                f.write("    " + ", ".join("0x%02X" % v for v in t[i:i + 16])
                        + ",\n")
            f.write("};\n")


def read_dict():
    text = open(DICT).read()
    pairs = [p for p in text[text.index("PAIRS") + 5:
                             text.index(" */")].split() if p != "*"]
    rules = [(int(p[0:2], 16), int(p[2:4], 16), int(p[4:6], 16))
             for p in pairs]
    esc = int(text[text.index("#define COMM_ESC ") + 17:].split()[0], 16)
    return esc, rules


class Dict:
    def __init__(self, esc, rules):
        self.esc, self.rules = esc, rules
        self.pair = {code: (a, b) for code, a, b in rules}

    def encode(self, t):
        """the phrase t (bytes) tokenized"""
        seq = [ESCAPED + c if c == self.esc or c in self.pair else c
               for c in t]
        for code, a, b in self.rules:
            if a in seq:
                seq = merge(seq, a, b, code)
        out = bytearray()
        for c in seq:
            out += bytes((self.esc, c - ESCAPED)) if c >= ESCAPED \
                else bytes((c,))
        return bytes(out)

    def expand_sym(self, c, out):
        if c in self.pair:
            a, b = self.pair[c]
            self.expand_sym(a, out)
            self.expand_sym(b, out)
        else:
            out.append(c)

    def decode(self, t, pos=0, one=False):
        """t's tokens from pos expanded: (the text, where they end); one:
        until a 0 comes out (a phrase)"""
        out = bytearray()
        while pos < len(t):
            c = t[pos]
            pos += 1
            if c == self.esc:
                out.append(t[pos])
                pos += 1
            else:
                self.expand_sym(c, out)
            if one and out[-1] == 0:
                break
        return bytes(out), pos

    def room(self, tok):
        """the free room the expansion of tok needs before it, expanded
        over itself (never writing over what it has still to read)"""
        need, written, pos = 0, 0, 0
        while pos < len(tok):
            c = tok[pos]
            pos += 2 if c == self.esc else 1
            n = 1 if c == self.esc else len(self.decode(bytes((c,)))[0])
            written += n
            need = max(need, written - pos)
        return need


def fits(bank):
    """does bank's file load at or above PHRASE (not on the portrait's
    rows: main_comm.c)?  (packed only when it may not)"""
    if len(bank) < (TLOAD_END - PHRASE) * 9 // 10:
        return True
    return len(pk.encode(bytes(bank), pk.parse(bytes(bank)))) + 4 \
        <= TLOAD_END - PHRASE


def pack_to(data, end):
    """the file of data packed to load to end at end (unpacked elsewhere):
    its load address L, the packed data, L again; unpacked again here"""
    packed = pk.encode(data, pk.parse(data))
    load = end - 2 - len(packed)
    segs = pk.decode(packed, -0x10000)  # (not in place: no overtaking)
    if len(segs) != 1 or segs[0][1] != data:
        raise ValueError("does not unpack to itself")
    a = bytes((load & 255, load >> 8))
    return a + packed + a


def main():
    args = sys.argv[1:]
    make_dict = "--dict" in args
    if make_dict:
        args.remove("--dict")
    if len(args) != 1:
        sys.exit("usage: test_commwalk --texts CONTENT | mktext.py [--dict] "
                 "OUTDIR")
    out = args[0]
    os.makedirs(out, exist_ok=True)
    scripts = []
    for line in sys.stdin:
        sid, name, path = line.split()
        scripts.append((int(sid), name, path,
                        [(petscii(text) + b"\0", clip, mine)
                         for text, clip, mine in phrases(path)]))
    if make_dict:
        esc, rules = train([t for _, _, _, ph in scripts for t, _, _ in ph])
        write_dict(esc, rules)
        print("mktext: %s: %d pairs, ESC $%02X" % (DICT, len(rules), esc))
    d = Dict(*read_dict())
    tot_in = tot_out = files = 0
    for sid, name, path, ph in scripts:
        banks = [bytearray()]
        player = bytearray()
        player_len = 0
        index = []
        for t, clip, mine in ph:
            k = d.encode(t)
            if d.decode(k, 0, True) != (t, len(k)):
                raise ValueError("%s: a phrase does not expand to itself"
                                 % path)
            if mine:
                index.append((PLAYER_BANK, clip, player_len))
                player += k
                player_len += len(t)
                continue
            if len(t) > PHRASE_MAX:
                raise ValueError("%s: a phrase over %d bytes"
                                 % (path, PHRASE_MAX))
            if len(banks[-1]) + len(k) > TBANK or not fits(banks[-1] + k):
                banks.append(bytearray())
            index.append((len(banks) - 1, clip, len(banks[-1])))
            banks[-1] += k
        if len(banks) > 10:
            raise ValueError("%s: more than 10 banks" % path)
        free = d.room(bytes(player))
        if free + len(player) > PLAYER:
            raise ValueError("%s: the player's phrases over %d bytes"
                             % (path, PLAYER))
        if d.decode(bytes(player))[0] != b"".join(
                t for t, _, mine in ph if mine):
            raise ValueError("%s: the player part does not expand to "
                             "itself" % path)
        sizes = []
        for b, data in enumerate(banks):
            f = pack_to(bytes(data), TLOAD_END)
            if TLOAD_END - len(f) < PHRASE:
                raise ValueError("%s: a bank's file loads below COMM_PHRASE "
                                 "(the portrait's)" % path)
            sizes.append(len(f) - 2)
            with open(os.path.join(out, "t%02d%d" % (sid, b)), "wb") as g:
                g.write(f)
            tot_in += len(data)
            tot_out += len(f) - 2
            files += 1
        with open(os.path.join(out, "p%02d" % sid), "wb") as f:
            f.write(bytes((free & 255, free >> 8)) + bytes(free) + player)
        x = bytearray((len(index) & 255, len(index) >> 8))
        for b, clip, off in index:
            x += bytes((b | (0x80 if clip else 0), off & 255, off >> 8))
        with open(os.path.join(out, "x%02d" % sid), "wb") as f:
            f.write(x)
        print("%2d %-12s %3d phrases, %6d -> %6d bytes in %d banks, "
              "player %4d (room %4d)" % (sid, name, len(ph),
                                         sum(map(len, banks)), sum(sizes),
                                         len(banks), player_len,
                                         free + len(player)))
    print("mktext: the banks' tokens %d -> %d bytes (%d%%), %d files"
          % (tot_in, tot_out, tot_out * 100 // max(tot_in, 1), files))


if __name__ == "__main__":
    main()
