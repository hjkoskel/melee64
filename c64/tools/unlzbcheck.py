#!/usr/bin/env python3
"""unlzbcheck.py - game/unlzb.inc (assembled alone: tools/unlzb_host.s)
run on UQM64's packed programs in a 6502 emulator (tools/m6502.py), as
the switch runs it: each file at its load address, unpacked from $0801.
Each segment must equal tools/lzb.py's decode of it; the cycles per
output byte are printed (make unlzbcheck).  Exit status 1 on a
difference.

usage: unlzbcheck.py UNLZB_HOST.bin PK...
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lzb      # noqa: E402
import m6502    # noqa: E402

BASE = 0xB200                           # tools/unlzb_host.s's start
PAL_HZ = 985248


def run(code, pk):
    f = open(pk, "rb").read()
    load = f[0] | f[1] << 8
    body = f[2:]
    mem = bytearray(65536)
    mem[BASE:BASE + len(code)] = code
    mem[load:load + len(body)] = body
    src = load + 2                      # past the entry (pack.py --ent)
    for a, v in ((0xFB, src & 255), (0xFC, src >> 8), (0xFD, 0x01),
                 (0xFE, 0x08), (0x01, 0x35)):
        mem[a] = v
    cpu = m6502.CPU(mem)
    cpu.pc = BASE
    cpu.run(200 * PAL_HZ)
    bad, n = [], 0
    for a, d in lzb.decode(body[2:], src, 0x0801):
        n += len(d)
        if bytes(mem[a:a + len(d)]) != d:
            i = next(i for i in range(len(d)) if mem[a + i] != d[i])
            bad.append("$%04X" % (a + i))
    return n, cpu.cycles, bad


def main():
    code = open(sys.argv[1], "rb").read()
    fail = 0
    tc = tb = 0
    for pk in sys.argv[2:]:
        n, c, bad = run(code, pk)
        tc, tb = tc + c, tb + n
        print("unlzbcheck: %-18s %6d bytes, %5.1f cycles a byte, %.2f s%s"
              % (os.path.basename(pk), n, c / n, c / PAL_HZ,
                 " WRONG at " + ", ".join(bad) if bad else ""))
        fail |= bool(bad)
    print("unlzbcheck: %d files, %.1f cycles a byte%s"
          % (len(sys.argv) - 2, tc / tb, ": FAILED" if fail else ""))
    sys.exit(fail)


if __name__ == "__main__":
    main()
