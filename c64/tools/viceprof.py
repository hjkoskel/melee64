#!/usr/bin/env python3
"""viceprof.py - a sampling profile of a C64 program in VICE: break into
the remote monitor at intervals, read the PC (and the stack, for the C
function a runtime routine was called from), continue.  The functions
come from an ld65 debug file (cl65 -g -Wl --dbgfile,FILE), static ones
included.

usage: viceprof.py DBGFILE PORT [SAMPLES] [DONE_ADDR DONE_BYTES]
  Samples until SAMPLES are taken, or until memory at DONE_ADDR (hex)
  starts with DONE_BYTES (hex, e.g. 4859); VICE must be running with
  -remotemonitor on PORT.  Prints the functions by share of the samples,
  then the runtime routines' callers.
"""
import re
import socket
import sys
import time


def load_syms(path):
    funcs, labels = [], []
    for line in open(path):
        if not line.startswith("sym\t"):
            continue
        f = dict(kv.split("=", 1) for kv in line.rstrip("\n").split("\t")[1]
                 .split(","))
        if f.get("type") != "lab" or "val" not in f:
            continue
        name, val = f["name"].strip('"'), int(f["val"], 16)
        if re.match(r"L[0-9A-F]{4}$", name):
            continue                    # cc65's local labels
        if "size" in f:
            funcs.append((val, val + int(f["size"]), name))
        labels.append((val, name))
    # the runtime library has no debug information: its labels from the
    # label file (ld65 -Ln) beside the debug file
    try:
        for line in open(re.sub(r"\.dbg$", ".lbl", path)):
            p = line.split()
            if len(p) == 3 and not re.match(r"\.L[0-9A-F]{4}$", p[2]):
                labels.append((int(p[1], 16), p[2].lstrip(".")))
    except OSError:
        pass
    labels.sort()
    return funcs, labels


def where(addr, funcs, labels):
    best = None
    for a, b, n in funcs:
        if a <= addr < b and (best is None or b - a < best[1] - best[0]):
            best = (a, b, n)
    if best:
        return best[2], True
    lo, name = 0, "?"
    for a, n in labels:
        if a <= addr:
            name = n
        else:
            break
    return name, False


def cmd(s, c):
    """a monitor command; its output up to the prompt after it ("x":
    none, the emulation goes on)"""
    s.sendall(c.encode() + b"\n")
    if c == "x":
        return ""
    out = b""
    s.settimeout(2.0)
    while True:
        try:
            d = s.recv(65536)
        except socket.timeout:
            break
        if not d:
            break
        out += d
        if re.search(rb"\n\(C:\$[0-9a-f]{4}\) $", out):
            break
    return out.decode("latin-1")


def main():
    dbg, port = sys.argv[1], int(sys.argv[2])
    nsamp = int(sys.argv[3]) if len(sys.argv) > 3 else 2000
    done = None
    if len(sys.argv) > 5:
        done = (int(sys.argv[4], 16), sys.argv[5].lower())
    funcs, labels = load_syms(dbg)
    s = socket.create_connection(("127.0.0.1", port))
    flat, callers, incl, n = {}, {}, {}, 0
    code_lo = min(a for a, b, nm in funcs)
    code_hi = 0x10000
    # the program's images (PRG files beside the debug file: NAME.prg,
    # NAME_hi.prg), to tell return addresses (after a JSR) from data
    mem = bytearray(0x10000)
    base = re.sub(r"\.dbg$", "", dbg)
    for f in (base + ".prg", base + "_hi.prg"):
        try:
            d = open(f, "rb").read()
            a = d[0] | d[1] << 8
            mem[a:a + len(d) - 2] = d[2:]
        except OSError:
            pass
    while n < nsamp:
        r = cmd(s, "r")
        m = re.search(r"\.;([0-9a-f]{4}) (?:[0-9a-f]{2} ){3}([0-9a-f]{2})", r)
        if not m:
            cmd(s, "x")
            time.sleep(0.05)
            continue
        pc, sp = int(m.group(1), 16), int(m.group(2), 16)
        name, is_c = where(pc, funcs, labels)
        flat[name] = flat.get(name, 0) + 1
        # the stack: return addresses (JSR pushes the address - 1) into
        # code; each function once per sample (inclusive)
        st = cmd(s, "m %04x %04x" % (0x100 + sp + 1, 0x1ff)) if sp < 0xff else ""
        b = []
        for mm in re.finditer(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", st):
            b += [int(x, 16) for x in mm.group(1).split()]
        seen, first = {name}, None
        for i in range(len(b) - 1):
            ret = (b[i] | b[i + 1] << 8) + 1
            if ret - 3 < code_lo or ret >= code_hi or mem[ret - 3] != 0x20:
                continue                # not after a JSR: data
            cn, cc = where(ret, funcs, labels)
            if cc and cn.startswith("_"):
                if first is None and (not is_c or not name.startswith("_")):
                    first = cn
                    k = (name, cn)
                    callers[k] = callers.get(k, 0) + 1
                seen.add(cn)
        for k in seen:
            incl[k] = incl.get(k, 0) + 1
        if done and n % 10 == 0:
            d = cmd(s, "m %04x %04x" % (done[0], done[0] + len(done[1]) // 2 - 1))
            got = "".join(re.findall(r">C:[0-9a-f]{4}((?:  ?[0-9a-f]{2})+)", d))
            if got.replace(" ", "").startswith(done[1]):
                cmd(s, "x")
                break
        cmd(s, "x")
        n += 1
        time.sleep(0.01)
    tot = max(sum(flat.values()), 1)
    print("viceprof: %d samples" % tot)
    for k, v in sorted(flat.items(), key=lambda kv: -kv[1])[:40]:
        print("  %5.1f%%  %s" % (100.0 * v / tot, k))
    print("viceprof: inclusive (a function and what it calls)")
    for k, v in sorted(incl.items(), key=lambda kv: -kv[1])[:90]:
        print("  %5.1f%%  %s" % (100.0 * v / tot, k))
    print("viceprof: runtime routines, by caller")
    for (r, c), v in sorted(callers.items(), key=lambda kv: -kv[1])[:30]:
        print("  %5.1f%%  %-14s from %s" % (100.0 * v / tot, r, c))


if __name__ == "__main__":
    main()
