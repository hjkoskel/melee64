#!/usr/bin/env python3
"""scalecheck.py - game/scale_c64.s's ss_scale7 against ss64.c's ss_scale
(make scalecheck): every v (16 bits) at every shift (7..10), run in a 6502
emulator (tools/m6502.py) from tools/scale_host.s's binary; its cycles.

usage: tools/scalecheck.py scale_host.bin
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import m6502    # noqa: E402

BASE = 0xB200                           # res.cfg's start
SHIFT = 0x08                            # tools/scale_host.s's _ss_shift


def scale(v, s):
    """ss64.c's ss_scale in 16 bits, as its C"""
    u = (-v) & 0xFFFF if v < 0 else v
    q, r = u >> 7, u & 127
    a = ((q << 3) - q + (((r << 3) - r) >> 7)) & 0xFFFF
    a >>= s - 7
    return -a if v < 0 else a


def main():
    code = open(sys.argv[1], "rb").read()
    mem = bytearray(65536)
    mem[BASE:BASE + len(code)] = code
    cpu = m6502.CPU(mem)
    bad, total, most, n = 0, 0, 0, 0
    for s in range(7, 11):
        mem[SHIFT] = s
        for v in range(-32768, 32768):
            cpu.pc = BASE
            cpu.sp = 0xFF
            cpu.a, cpu.x = v & 0xFF, (v >> 8) & 0xFF
            cpu.cycles = 0
            cpu.run(10000)
            got = cpu.a | cpu.x << 8
            want = scale(v, s) & 0xFFFF
            if got != want:
                bad += 1
                if bad <= 10:
                    print("scalecheck: v %d s %d: 6502 %d, C %d"
                          % (v, s, got - (got >> 15 << 16),
                             want - (want >> 15 << 16)))
            c = cpu.cycles - 6 - 7      # (the JSR and the BRK)
            total += c
            most = max(most, c)
            n += 1
    print("scalecheck: %d values, %d different; %.0f cycles on average, "
          "%d at most (with the RTS)" % (n, bad, total / n, most))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
