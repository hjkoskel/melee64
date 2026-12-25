"""m6502.py - a small NMOS 6502 core counting cycles (documented opcodes,
binary mode only), for timing the unpackers"""

MODES = {}


def _t(op, mn, mode, cyc, pg=0):
    MODES[op] = (mn, mode, cyc, pg)


# (mnemonic, mode, base cycles, +1 on a page cross for reads)
for mn, ops in {
    "ADC": [(0x69, "imm", 2), (0x65, "zp", 3), (0x75, "zpx", 4), (0x6D, "abs", 4), (0x7D, "abx", 4, 1), (0x79, "aby", 4, 1), (0x61, "izx", 6), (0x71, "izy", 5, 1)],
    "SBC": [(0xE9, "imm", 2), (0xE5, "zp", 3), (0xF5, "zpx", 4), (0xED, "abs", 4), (0xFD, "abx", 4, 1), (0xF9, "aby", 4, 1), (0xE1, "izx", 6), (0xF1, "izy", 5, 1)],
    "AND": [(0x29, "imm", 2), (0x25, "zp", 3), (0x35, "zpx", 4), (0x2D, "abs", 4), (0x3D, "abx", 4, 1), (0x39, "aby", 4, 1), (0x21, "izx", 6), (0x31, "izy", 5, 1)],
    "ORA": [(0x09, "imm", 2), (0x05, "zp", 3), (0x15, "zpx", 4), (0x0D, "abs", 4), (0x1D, "abx", 4, 1), (0x19, "aby", 4, 1), (0x01, "izx", 6), (0x11, "izy", 5, 1)],
    "EOR": [(0x49, "imm", 2), (0x45, "zp", 3), (0x55, "zpx", 4), (0x4D, "abs", 4), (0x5D, "abx", 4, 1), (0x59, "aby", 4, 1), (0x41, "izx", 6), (0x51, "izy", 5, 1)],
    "CMP": [(0xC9, "imm", 2), (0xC5, "zp", 3), (0xD5, "zpx", 4), (0xCD, "abs", 4), (0xDD, "abx", 4, 1), (0xD9, "aby", 4, 1), (0xC1, "izx", 6), (0xD1, "izy", 5, 1)],
    "LDA": [(0xA9, "imm", 2), (0xA5, "zp", 3), (0xB5, "zpx", 4), (0xAD, "abs", 4), (0xBD, "abx", 4, 1), (0xB9, "aby", 4, 1), (0xA1, "izx", 6), (0xB1, "izy", 5, 1)],
    "STA": [(0x85, "zp", 3), (0x95, "zpx", 4), (0x8D, "abs", 4), (0x9D, "abx", 5), (0x99, "aby", 5), (0x81, "izx", 6), (0x91, "izy", 6)],
    "LDX": [(0xA2, "imm", 2), (0xA6, "zp", 3), (0xB6, "zpy", 4), (0xAE, "abs", 4), (0xBE, "aby", 4, 1)],
    "LDY": [(0xA0, "imm", 2), (0xA4, "zp", 3), (0xB4, "zpx", 4), (0xAC, "abs", 4), (0xBC, "abx", 4, 1)],
    "STX": [(0x86, "zp", 3), (0x96, "zpy", 4), (0x8E, "abs", 4)],
    "STY": [(0x84, "zp", 3), (0x94, "zpx", 4), (0x8C, "abs", 4)],
    "CPX": [(0xE0, "imm", 2), (0xE4, "zp", 3), (0xEC, "abs", 4)],
    "CPY": [(0xC0, "imm", 2), (0xC4, "zp", 3), (0xCC, "abs", 4)],
    "BIT": [(0x24, "zp", 3), (0x2C, "abs", 4)],
    "INC": [(0xE6, "zp", 5), (0xF6, "zpx", 6), (0xEE, "abs", 6), (0xFE, "abx", 7)],
    "DEC": [(0xC6, "zp", 5), (0xD6, "zpx", 6), (0xCE, "abs", 6), (0xDE, "abx", 7)],
    "ASL": [(0x0A, "acc", 2), (0x06, "zp", 5), (0x16, "zpx", 6), (0x0E, "abs", 6), (0x1E, "abx", 7)],
    "LSR": [(0x4A, "acc", 2), (0x46, "zp", 5), (0x56, "zpx", 6), (0x4E, "abs", 6), (0x5E, "abx", 7)],
    "ROL": [(0x2A, "acc", 2), (0x26, "zp", 5), (0x36, "zpx", 6), (0x2E, "abs", 6), (0x3E, "abx", 7)],
    "ROR": [(0x6A, "acc", 2), (0x66, "zp", 5), (0x76, "zpx", 6), (0x6E, "abs", 6), (0x7E, "abx", 7)],
    "JMP": [(0x4C, "abs", 3), (0x6C, "ind", 5)],
    "JSR": [(0x20, "abs", 6)],
    "RTS": [(0x60, "imp", 6)],
    "BRK": [(0x00, "imp", 7)],
}.items():
    for o in ops:
        _t(o[0], mn, o[1], o[2], o[3] if len(o) > 3 else 0)
for op, mn in {0x10: "BPL", 0x30: "BMI", 0x50: "BVC", 0x70: "BVS", 0x90: "BCC",
               0xB0: "BCS", 0xD0: "BNE", 0xF0: "BEQ"}.items():
    _t(op, mn, "rel", 2)
for op, mn, c in [(0xAA, "TAX", 2), (0x8A, "TXA", 2), (0xA8, "TAY", 2), (0x98, "TYA", 2),
                  (0xBA, "TSX", 2), (0x9A, "TXS", 2), (0xE8, "INX", 2), (0xCA, "DEX", 2),
                  (0xC8, "INY", 2), (0x88, "DEY", 2), (0x18, "CLC", 2), (0x38, "SEC", 2),
                  (0x58, "CLI", 2), (0x78, "SEI", 2), (0xB8, "CLV", 2), (0xD8, "CLD", 2),
                  (0xF8, "SED", 2), (0xEA, "NOP", 2), (0x48, "PHA", 3), (0x68, "PLA", 4),
                  (0x08, "PHP", 3), (0x28, "PLP", 4)]:
    _t(op, mn, "imp", c)


class CPU:
    def __init__(self, mem):
        self.m = mem
        self.a = self.x = self.y = 0
        self.sp = 0xFF
        self.pc = 0
        self.c = self.z = self.n = self.v = 0
        self.cycles = 0
        self.writes = None              # optional hook(addr, val)

    def rd(self, a):
        return self.m[a & 0xFFFF]

    def wr(self, a, v):
        if self.writes:
            self.writes(a & 0xFFFF, v)
        self.m[a & 0xFFFF] = v & 0xFF

    def nz(self, v):
        v &= 0xFF
        self.z = int(v == 0)
        self.n = v >> 7
        return v

    def push(self, v):
        self.m[0x100 + self.sp] = v & 0xFF
        self.sp = (self.sp - 1) & 0xFF

    def pull(self):
        self.sp = (self.sp + 1) & 0xFF
        return self.m[0x100 + self.sp]

    def p(self):
        return (self.n << 7) | (self.v << 6) | 0x30 | (self.z << 1) | self.c

    def setp(self, v):
        self.n, self.v, self.z, self.c = v >> 7 & 1, v >> 6 & 1, v >> 1 & 1, v & 1

    def step(self):
        m = self.m
        op = m[self.pc]
        if op not in MODES:
            raise RuntimeError("opcode %02x at %04x" % (op, self.pc))
        mn, mode, cyc, pg = MODES[op]
        pc = self.pc + 1
        ea = None
        if mode == "imm":
            ea = pc
            pc += 1
        elif mode == "zp":
            ea = m[pc]
            pc += 1
        elif mode == "zpx":
            ea = (m[pc] + self.x) & 0xFF
            pc += 1
        elif mode == "zpy":
            ea = (m[pc] + self.y) & 0xFF
            pc += 1
        elif mode == "abs":
            ea = m[pc] | m[pc + 1] << 8
            pc += 2
        elif mode in ("abx", "aby"):
            base = m[pc] | m[pc + 1] << 8
            ea = (base + (self.x if mode == "abx" else self.y)) & 0xFFFF
            if pg and (base ^ ea) & 0xFF00:
                cyc += 1
            pc += 2
        elif mode == "izx":
            z = (m[pc] + self.x) & 0xFF
            ea = m[z] | m[(z + 1) & 0xFF] << 8
            pc += 1
        elif mode == "izy":
            z = m[pc]
            base = m[z] | m[(z + 1) & 0xFF] << 8
            ea = (base + self.y) & 0xFFFF
            if pg and (base ^ ea) & 0xFF00:
                cyc += 1
            pc += 1
        elif mode == "ind":
            a = m[pc] | m[pc + 1] << 8
            ea = m[a] | m[(a & 0xFF00) | ((a + 1) & 0xFF)] << 8
            pc += 2
        elif mode == "rel":
            off = m[pc]
            pc += 1
            ea = (pc + (off - 256 if off > 127 else off)) & 0xFFFF
        self.pc = pc
        if mode == "rel":
            take = {"BPL": not self.n, "BMI": self.n, "BVC": not self.v, "BVS": self.v,
                    "BCC": not self.c, "BCS": self.c, "BNE": not self.z, "BEQ": self.z}[mn]
            if take:
                cyc += 1 + (1 if (pc ^ ea) & 0xFF00 else 0)
                self.pc = ea
            self.cycles += cyc
            return mn
        if mn == "LDA":
            self.a = self.nz(self.rd(ea))
        elif mn == "LDX":
            self.x = self.nz(self.rd(ea))
        elif mn == "LDY":
            self.y = self.nz(self.rd(ea))
        elif mn == "STA":
            self.wr(ea, self.a)
        elif mn == "STX":
            self.wr(ea, self.x)
        elif mn == "STY":
            self.wr(ea, self.y)
        elif mn in ("ADC", "SBC"):
            v = self.rd(ea)
            if mn == "SBC":
                v ^= 0xFF
            r = self.a + v + self.c
            self.v = int(((self.a ^ r) & (v ^ r) & 0x80) != 0)
            self.c = r >> 8
            self.a = self.nz(r)
        elif mn == "AND":
            self.a = self.nz(self.a & self.rd(ea))
        elif mn == "ORA":
            self.a = self.nz(self.a | self.rd(ea))
        elif mn == "EOR":
            self.a = self.nz(self.a ^ self.rd(ea))
        elif mn in ("CMP", "CPX", "CPY"):
            r = {"CMP": self.a, "CPX": self.x, "CPY": self.y}[mn] - self.rd(ea)
            self.c = int(r >= 0)
            self.nz(r)
        elif mn == "BIT":
            v = self.rd(ea)
            self.z = int((self.a & v) == 0)
            self.n, self.v = v >> 7, v >> 6 & 1
        elif mn in ("INC", "DEC"):
            self.wr(ea, self.nz(self.rd(ea) + (1 if mn == "INC" else -1)))
        elif mn in ("ASL", "LSR", "ROL", "ROR"):
            v = self.a if mode == "acc" else self.rd(ea)
            if mn == "ASL":
                self.c, v = v >> 7, v << 1
            elif mn == "LSR":
                self.c, v = v & 1, v >> 1
            elif mn == "ROL":
                self.c, v = v >> 7, (v << 1) | self.c
            else:
                self.c, v = v & 1, (v >> 1) | (self.c << 7)
            v = self.nz(v)
            if mode == "acc":
                self.a = v
            else:
                self.wr(ea, v)
        elif mn == "JMP":
            self.pc = ea
        elif mn == "JSR":
            r = self.pc - 1
            self.push(r >> 8)
            self.push(r)
            self.pc = ea
        elif mn == "RTS":
            self.pc = (self.pull() | self.pull() << 8) + 1
        elif mn == "BRK":
            self.pc -= 1
            self.cycles += cyc
            return "BRK"
        elif mn == "TAX":
            self.x = self.nz(self.a)
        elif mn == "TXA":
            self.a = self.nz(self.x)
        elif mn == "TAY":
            self.y = self.nz(self.a)
        elif mn == "TYA":
            self.a = self.nz(self.y)
        elif mn == "TSX":
            self.x = self.nz(self.sp)
        elif mn == "TXS":
            self.sp = self.x
        elif mn == "INX":
            self.x = self.nz(self.x + 1)
        elif mn == "DEX":
            self.x = self.nz(self.x - 1)
        elif mn == "INY":
            self.y = self.nz(self.y + 1)
        elif mn == "DEY":
            self.y = self.nz(self.y - 1)
        elif mn == "CLC":
            self.c = 0
        elif mn == "SEC":
            self.c = 1
        elif mn == "CLV":
            self.v = 0
        elif mn == "PHA":
            self.push(self.a)
        elif mn == "PLA":
            self.a = self.nz(self.pull())
        elif mn == "PHP":
            self.push(self.p())
        elif mn == "PLP":
            self.setp(self.pull())
        self.cycles += cyc
        return mn

    def run(self, limit=10 ** 9):
        while self.cycles < limit:
            if self.step() == "BRK":
                return
        raise RuntimeError("cycle limit at %04x" % self.pc)
