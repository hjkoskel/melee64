#!/usr/bin/env python3
"""mkdigi.py - UQM's ship sounds (8-bit .wav) to MELEE64 digis (digi_c64.s).

usage: mkdigi.py [UQM_SHIPS_DIR [OUT_DIR]]
       (default ../uqm/content/base/ships data/digi)

Writes OUT_DIR/dNN (NN: the ship type, ships64.c order), one file per race,
loaded with its race code into the slot's sound buffer (DIGI_BUF bytes):

    load address (2 bytes, unused: the game loads it to the buffer)
    number of sounds; the weapon's first, then the special's; bit 7
    set: the race also has an eNN file
    each sound: see below

and for a race with more sounds than that (the Pkunk) OUT_DIR/eNN, loaded
into its code slot after its code (TAIL_OFF, TAIL_BUF bytes there):

    load address (2 bytes, unused)
    number of sounds; the race's extra sound first (the Pkunk's rebirth,
    race code plays it: dig_extra), then more of the special's (picked
    at random with those of dNN)
    each sound:
        timer low, high     CIA #2 timer A latch (PAL: 985248 Hz / rate - 1)
        length low, high    bytes of samples that follow
        frames              its length in PAL frames, rounded up
        samples             4 bits, two a byte, the first in the high nibble

Each sound is trimmed of its leading and trailing silence, low-passed and
resampled, normalized and quantized to 4 bits.  A race's sounds share a
budget of bytes (3 disk blocks for most): a longer sound is cut, with a
fade-out (UQM's are often 1-4 s; the start carries the effect).

Needs numpy.
"""
import os
import sys
import wave

import numpy as np

PAL_CLOCK = 985248
FRAME_CYCLES = 19656
DIGI_BUF = 1536                 # digi_c64.s: the buffer of a slot
TAIL_OFF = 0x600                # eNN: at the code slot + TAIL_OFF (race64.h
TAIL_BUF = 0xBC0 - TAIL_OFF     # RACE_TAIL_OFFSET) to the slot's end
BLOCK3 = 3 * 254 - 2            # 3 disk blocks, less the load address

# ships64.c order: UQM ship directory, rate (Hz), budget (bytes of the
# file), the weapon's sound, the special's sounds[, the extra sound:
# (name, rate, bytes of samples)]
RACES = [
    ("human",      3500, BLOCK3, "primary",  ["secondary"]),
    ("spathi",     3500, BLOCK3, "primary",  ["secondary"]),
    ("arilou",     3500, BLOCK3, "primary",  ["secondary"]),
    ("yehat",      3500, BLOCK3, "primary",  ["secondary"]),
    ("shofixti",   3500, BLOCK3, "primary",  ["secondary"]),
    ("ilwrath",    3500, BLOCK3, "primary",  ["cloak"]),
    ("mycon",      3500, BLOCK3, "primary",  ["secondary"]),
    ("urquan",     3500, BLOCK3, "primary",  ["secondary"]),
    ("androsynth", 3500, BLOCK3, "primary",  ["secondary"]),
    ("chenjesu",   3500, BLOCK3, "primary",  ["secondary"]),
    ("chmmr",      3500, BLOCK3, "primary",  ["secondary"]),
    ("druuge",     3500, BLOCK3, "primary",  ["secondary"]),
    ("kohrah",     3500, BLOCK3, "primary",  ["secondary"]),
    ("melnorme",   3500, BLOCK3, "primary",  ["secondary"]),
    ("mmrnmhrm",   3500, BLOCK3, "primaryx", ["secondary"]),
    ("orz",        3500, BLOCK3, "primary",  ["secondary"]),
    # the gun and three of its 14 insults, at 4 kHz (approved by ear),
    # and the start of the rebirth (2.1 s in UQM) at 2.5 kHz: e16
    ("pkunk",      4000, DIGI_BUF, "primary", ["insult04", "insult12"],
     ("rebirth", 2500, 700, ["insult11"])),
    ("slylandro",  3500, BLOCK3, "primary",  ["secondary"]),
    ("supox",      3500, BLOCK3, "primary",  []),
    ("syreen",     3500, BLOCK3, "primary",  ["secondary"]),
    ("thraddash",  3500, BLOCK3, "primary",  ["secondary"]),
    ("umgah",      3500, BLOCK3, "primary",  ["secondary"]),
    ("utwig",      3500, BLOCK3, "primary",  ["secondary"]),
    ("vux",        3500, BLOCK3, "primary",  ["secondary"]),
    ("zoqfotpik",  3500, BLOCK3, "primary",  ["secondary"]),
    ("flagship",   3500, BLOCK3, "primary",  ["secondary"]),
    # the Sa-Matra: its comet and its sentinel (races/samatra.c)
    ("samatra",    3500, BLOCK3, "primary",  ["secondary"]),
]
HDR = 5
WEAPON_SHARE = 0.4              # of the budget, when the special needs more


def load(path):
    w = wave.open(path)
    width, ch = w.getsampwidth(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    if width == 1:
        x = (np.frombuffer(raw, np.uint8).astype(float) - 128.0) / 128.0
    elif width == 2:
        x = np.frombuffer(raw, "<i2").astype(float) / 32768.0
    else:
        sys.exit("%s: 8 or 16 bits only" % path)
    if ch > 1:
        x = x.reshape(-1, ch).mean(1)
    return x, w.getframerate()


def trim(x, rate):
    a = np.abs(x)
    i = np.where(a > max(4 / 128.0, a.max() * 0.06))[0]
    pad = int(rate * 0.005)
    return x[max(0, i[0] - pad):i[-1] + pad + 1]


def resample(x, src, dst):
    # low-pass below the new Nyquist frequency (in the spectrum), then
    # interpolate
    n = len(x)
    f = np.fft.rfft(x)
    f[np.fft.rfftfreq(n, 1.0 / src) > dst * 0.45] = 0
    x = np.fft.irfft(f, n)
    t = np.arange(0, n / src, 1.0 / dst)
    return np.interp(t, np.arange(n) / src, x)


def cut(x, n):
    """at most n samples; a cut sound fades out over its last quarter"""
    if len(x) <= n:
        return x
    x = x[:n].copy()
    k = n // 4
    x[n - k:] *= np.linspace(1.0, 0.0, k)
    return x


def quantize(x):
    x = x - x.mean()
    x = x / max(1e-9, np.abs(x).max())
    q = np.clip(np.round((x + 1) * 7.5), 0, 15).astype(int)
    if len(q) & 1:
        q = np.append(q, 8)
    return [(q[i] << 4) | q[i + 1] for i in range(0, len(q), 2)]


def sound(x, rate):
    timer = round(PAL_CLOCK / rate) - 1
    b = quantize(x)
    frames = -(-len(b) * 2 * (timer + 1) // FRAME_CYCLES)
    return [timer & 255, timer >> 8, len(b) & 255, len(b) >> 8, frames] + b


def whole(ships, d, name, rate):
    x, src = load(os.path.join(ships, d, name + ".wav"))
    return resample(trim(x, src), src, rate)


def tail(ships, d, rate, extra):
    """the eNN file: the extra sound (cut to its bytes), then more of the
    special's, whole"""
    name, erate, ebytes, more = extra
    out = [1 + len(more)]
    out += sound(cut(whole(ships, d, name, erate), 2 * ebytes), erate)
    secs = [ebytes * 2 / erate]
    for m in more:
        x = whole(ships, d, m, rate)
        out += sound(x, rate)
        secs.append(len(x) / rate)
    assert len(out) <= TAIL_BUF, (d, len(out))
    return out, secs


def race(ships, d, rate, budget, weapon, specials, extra=None):
    xs = []
    for name in [weapon] + specials:
        x, src = load(os.path.join(ships, d, name + ".wav"))
        xs.append(resample(trim(x, src), src, rate))
    # samples (two a byte) that fit: the weapon its share if the others
    # need more, the specials split the rest
    room = 2 * (budget - 1 - HDR * len(xs))
    need = [len(x) for x in xs]
    if sum(need) > room:
        w = min(need[0], int(room * WEAPON_SHARE) if specials else room)
        rest = room - w
        each = rest // max(1, len(specials))
        need = [w] + [min(n, each) for n in need[1:]]
        # what a short special leaves goes to the weapon
        need[0] = min(len(xs[0]), room - sum(need[1:]))
    out = [len(xs) + (0x80 if extra else 0)]
    for x, n in zip(xs, need):
        out += sound(cut(x, n & ~1), rate)
    assert len(out) <= min(budget, DIGI_BUF), (d, len(out))
    return out, [n / rate for n in need]


def main():
    ships = sys.argv[1] if len(sys.argv) > 1 else "../uqm/content/base/ships"
    out = sys.argv[2] if len(sys.argv) > 2 else "data/digi"
    os.makedirs(out, exist_ok=True)
    for t, row in enumerate(RACES):
        d, rate = row[0], row[1]
        data, secs = race(ships, *row)
        with open(os.path.join(out, "d%02d" % t), "wb") as f:
            f.write(bytes([0, 0] + data))
        print("d%02d %-10s %4d bytes, %d Hz: %s" % (
            t, d, len(data), rate, " ".join("%.2fs" % s for s in secs)))
        if len(row) > 5:
            data, secs = tail(ships, d, rate, row[5])
            with open(os.path.join(out, "e%02d" % t), "wb") as f:
                f.write(bytes([0, 0] + data))
            print("e%02d %-10s %4d bytes: %s" % (
                t, d, len(data), " ".join("%.2fs" % s for s in secs)))


main()
