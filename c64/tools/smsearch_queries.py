#!/usr/bin/env python3
"""smsearch_queries.py - the star search's queries (make smsearchcheck):
every star's name typed letter by letter, "Prefix Cluster" and the
cluster's alone, as typed, in capitals and in small letters, with spaces
before and after; and random text.  Each with 12 "next" presses.
Prints the queries (tools/smsearch_oracle.py's format).

usage: smsearch_queries.py STARS64_H
"""
import random
import re
import sys

MAX = 23                            # game/starmap64.h SS_TEXT_SIZE - 1
NEXT = 12


def main():
    h = open(sys.argv[1]).read()
    stars = [tuple(int(v) for v in m) for m in re.findall(
        r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}",
        h.split("const star64 quasi_table")[0])]
    offs = [int(v) for v in re.findall(r"-?\d+", re.search(
        r"star_name_off\[\d+\] = \{(.*?)\};", h, re.S).group(1))]
    blob = bytes(int(v) for v in re.findall(r"\d+", re.search(
        r"const char star_names\[\d+\] = \{(.*?)\};", h, re.S).group(1)))
    names = [blob[o: blob.index(0, o)].decode() for o in offs]
    pre0 = 133                      # STAR_NAME_PREFIX
    q = set()
    for s in stars:
        full = names[s[5]]
        if s[4]:
            full = names[pre0 + s[4] - 1] + " " + full
        for t in (full, names[s[5]]):
            for v in (t, t.upper(), t.lower()):
                for n in range(1, len(v) + 1):
                    q.add(v[:n])
                    q.add(" " + v[:n])
                    q.add(v[:n] + " ")
                # the prefix's word and a part of the cluster
                if " " in v:
                    w, c = v.split(" ", 1)
                    for n in range(1, len(w) + 1):
                        q.add(w[:n] + " " + c[:3])
                        q.add(w[:n] + "  " + c[:1])
    rnd = random.Random(64)
    abc = "abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ-."
    for _ in range(3000):
        q.add("".join(rnd.choice(abc) for _ in range(rnd.randint(0, 8))))
    q.add("")
    for t in sorted(t for t in q if len(t) <= MAX):
        print("%d\t%s" % (NEXT, t))


main()
