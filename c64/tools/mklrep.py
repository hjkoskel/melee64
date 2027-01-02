#!/usr/bin/env python3
"""mklrep.py - the lander's discovery reports for the C64 (C64FULLUQMPORT.md
section 7.8, make lrep): each DISC_* table of data/plan64.h (UQM's
istrtab.h *_STRTAB, its file by content/uqm.rmp: base/lander/...) into a
file COMM shows it from (game/main_comm.c show_reports).

usage: mklrep.py UQM_SRC_DIR UQM_CONTENT_DIR OUTDIR HEADER

    lrep<b>  bank b: tables one after another, each its strings one
             after another, in PETSCII (tools/mktext.py's) with a 0;
             packed to unpack in place in COMM's text buffer as a text
             bank is (its load address, the data, the load address
             again).  A table is never split between banks.
    HEADER   (data/lrep64.h) each table's bank and offset there
    credits  the credits (content/base/cutscene/credits/credits.txt,
             after the C64 port's own: PORT_CREDITS) for
             COMM's end (game/main_comm.c credits): its lines, each a
             colour byte (1 a heading, 0 the rest) and the text, centred
             (two columns: either side of the middle) in 40 columns, in
             PETSCII, with a 0; a 0xFF at the end; packed as a bank

The table's string count must be data/plan64.h's disc_count (the
generators cycle through them).
"""
import importlib.util
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    "mktext", os.path.join(HERE, "mktext.py"))
mt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mt)


def discs():
    """(id, NAME) of each DISC_* of data/plan64.h, and disc_count"""
    t = open(os.path.join(HERE, "..", "data", "plan64.h")).read()
    ids = [(int(v), n) for n, v in
           re.findall(r"#define DISC_(\w+)\s+(\d+)", t) if n != "COUNT"]
    m = re.search(r"disc_count\[DISC_COUNT\] = \{([^}]*)\}", t)
    counts = [int(v) for v in m.group(1).replace(",", " ").split()]
    return ids, counts


ASCII = {"\u00e4": "a", "\u00f6": "o", "\u00e5": "a", "\u00e9": "e",
         "\u00fc": "u", "\u00c4": "A", "\u00d6": "O"}


# the C64 port's own, before UQM's (a heading, its line, a space)
PORT_CREDITS = """#(C64 port)
18 C
The C64 port
#(C64 port's authors)
13 C
Henri Koskela and Claude Code

"""


def credits(path):
    """the credits' lines (see the top); the C64 port's first"""
    out = bytearray()
    spec = None
    lines = 0
    for line in PORT_CREDITS.split("\n")[:-1] + \
            open(path, encoding="utf-8").read().split("\n"):
        line = line.rstrip("\r\n")
        if line.startswith("#("):
            spec = None
            continue
        if spec is None:
            if not line.strip():
                continue
            spec = line.split()
            continue
        line = "".join(ASCII.get(c, c) for c in line)
        if "\t" in line:
            a, b = line.split("\t", 1)
            a, b = a.strip(), b.strip()
            t = " " * max(0, 19 - len(a)) + a + "  " + b
        else:
            t = line.strip()
            t = " " * max(0, (40 - len(t)) // 2) + t
        t = t[:39].rstrip()
        out.append(1 if int(spec[0]) > 13 else 0)
        out += mt.petscii(t) + b"\0"
        lines += 1
    out.append(0xFF)
    if len(out) > mt.BANK:
        raise ValueError("the credits: over a bank")
    return bytes(out)


def main():
    if len(sys.argv) != 5:
        sys.exit("usage: mklrep.py UQM_SRC_DIR UQM_CONTENT_DIR OUTDIR HEADER")
    src, content, out, header = sys.argv[1:]
    os.makedirs(out, exist_ok=True)
    istr = open(os.path.join(src, "uqm", "istrtab.h")).read()
    rmp = open(os.path.join(content, "uqm.rmp")).read()
    ids, counts = discs()
    banks = [bytearray()]
    where = {}
    for i, name in ids:
        res = re.search(r'#define %s_STRTAB "([^"]+)"' % name, istr)
        if not res:
            raise ValueError("no %s_STRTAB in istrtab.h" % name)
        path = re.search(r"^%s = STRTAB:(\S+)" % re.escape(res.group(1)),
                         rmp, re.M).group(1)
        strings = [t for t, _clip, _p in
                   mt.phrases(os.path.join(content, path))]
        if len(strings) != counts[i]:
            raise ValueError("%s: %d strings, disc_count %d"
                             % (path, len(strings), counts[i]))
        data = b"".join(mt.petscii(s.strip("\n")) + b"\0" for s in strings)
        if len(data) > mt.BANK:
            raise ValueError("%s: over a bank" % path)
        if len(banks[-1]) + len(data) > mt.BANK:
            banks.append(bytearray())
        where[i] = (len(banks) - 1, len(banks[-1]))
        banks[-1] += data
    tot = 0
    for b, data in enumerate(banks):
        f = mt.pack_in_place(bytes(data), mt.TEXT_BUF, mt.TEXT_END)
        with open(os.path.join(out, "lrep%d" % b), "wb") as g:
            g.write(f)
        tot += len(f) - 2
        print("lrep%d: %5d -> %5d bytes" % (b, len(data), len(f) - 2))
    data = credits(os.path.join(content, "base", "cutscene", "credits",
                                "credits.txt"))
    f = mt.pack_in_place(data, mt.TEXT_BUF, mt.TEXT_END)
    with open(os.path.join(out, "credits"), "wb") as g:
        g.write(f)
    print("credits: %5d -> %5d bytes" % (len(data), len(f) - 2))
    n = max(where) + 1
    L = ["/* lrep64.h - the lander's discovery reports' place in the files",
         " * lrep<b> (tools/mklrep.py: generated, do not edit): DISC_*'s",
         " * bank and the offset of its first string there */",
         "#ifndef LREP64_H", "#define LREP64_H", "",
         "#define LREP_BANKS %d" % len(banks),
         "static const unsigned char lrep_bank[%d] = {" % n,
         "    " + ", ".join(str(where[i][0]) if i in where else "0"
                            for i in range(n)), "};",
         "static const unsigned short lrep_off[%d] = {" % n,
         "    " + ", ".join(str(where[i][1]) if i in where else "0"
                            for i in range(n)), "};", "", "#endif", ""]
    open(header, "w").write("\n".join(L))
    print("mklrep: %d tables in %d banks, %d bytes packed"
          % (len(ids), len(banks), tot))


if __name__ == "__main__":
    main()
