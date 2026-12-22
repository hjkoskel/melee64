#!/usr/bin/env python3
"""evscen.py - compile event oracle scenarios (evside.h) to byte code.

A scenario is a text file, one command a line, `#' starts a comment:

    new                     a new game (Feb 17, 2155)
    days N                  run N days
    until YYYY-MM-DD        run up to that date (with the days before it
                            counted from the last `new')
    act NAME                a story action (ACT_NAME in evside.h)
    activity none|hyper|interplanetary|encounter
    star N|NAME             the star the ship is at (NAME_DEFINED in
                            data/stars64.h), 0 or none: no star

usage: evscen.py OUT.bin SCEN.txt
       evscen.py --header OUT.h SCEN.txt...    all of them, for evc64.c
"""
import datetime
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
C64 = os.path.normpath(os.path.join(HERE, "..", ".."))

OP_END, OP_NEW, OP_DAYS, OP_ACT, OP_ACTIVITY, OP_STAR = range(6)
ACTIVITY = {"none": 0, "encounter": 2, "hyper": 3, "interplanetary": 4}


def actions():
    src = open(os.path.join(HERE, "evside.h")).read()
    body = src[src.index("enum"):src.index("ACT_COUNT")]
    return {n: i for i, n in enumerate(re.findall(r"\bACT_(\w+)", body))}


def stars():
    src = open(os.path.join(C64, "data", "stars64.h")).read()
    return {n: int(v) for n, v in
            re.findall(r"#define (\w+)_DEFINED\s+(\d+)", src)}


def compile_scen(path):
    acts, defined = actions(), stars()
    out = []
    date = None
    for ln, line in enumerate(open(path), 1):
        w = line.split("#")[0].split()
        if not w:
            continue

        def bad(msg):
            sys.exit("%s:%d: %s" % (path, ln, msg))

        cmd, arg = w[0], (w[1] if len(w) > 1 else None)
        if cmd == "new":
            out.append(OP_NEW)
            date = datetime.date(2155, 2, 17)
            continue
        if date is None:
            bad("`new' first")
        if cmd in ("days", "until"):
            if cmd == "days":
                n = int(arg)
            else:
                to = datetime.date.fromisoformat(arg)
                n = (to - date).days
                if n < 0:
                    bad("%s is before %s" % (to, date))
            date += datetime.timedelta(days=n)
            while n:
                k = min(n, 0xFFFF)
                out += [OP_DAYS, k & 0xFF, k >> 8]
                n -= k
        elif cmd == "act":
            if arg not in acts:
                bad("no action %s" % arg)
            out += [OP_ACT, acts[arg]]
        elif cmd == "activity":
            if arg not in ACTIVITY:
                bad("no activity %s" % arg)
            out += [OP_ACTIVITY, ACTIVITY[arg]]
        elif cmd == "star":
            if arg in ("none", "0"):
                v = 0
            elif arg.isdigit():
                v = int(arg)
            elif arg in defined:
                v = defined[arg]
            else:
                bad("no star %s" % arg)
            out += [OP_STAR, v]
        else:
            bad("unknown command %s" % cmd)
    out.append(OP_END)
    return bytes(out)


def main():
    a = sys.argv[1:]
    if a and a[0] == "--header":
        dst, srcs = a[1], a[2:]
        L = ["/* evscen.h - the event oracle scenarios, made by",
             " * tools/evoracle/evscen.py: do not edit. */", ""]
        names = []
        for s in srcs:
            name = os.path.splitext(os.path.basename(s))[0]
            names.append(name)
            b = compile_scen(s)
            L.append("static const unsigned char scen_%s[%d] = {" % (name, len(b)))
            for i in range(0, len(b), 16):
                L.append("    " + ", ".join("%d" % x for x in b[i:i + 16]) + ",")
            L.append("};")
        L.append("#define EV_NSCEN %d" % len(names))
        L.append("static const unsigned char *const ev_scen[EV_NSCEN] = {")
        L += ["    scen_%s," % n for n in names]
        L += ["};", ""]
        open(dst, "w").write("\n".join(L))
        return
    dst, src = a
    open(dst, "wb").write(compile_scen(src))


main()
