#!/usr/bin/env python3
"""
mod2sid.py - convert a 4-channel ProTracker MOD (a UQM victory ditty)
into the MELEE64 music format played by game/music_c64.s.

  tools/mod2sid.py [-t semitones] [-n name] in.mod out.h
  tools/mod2sid.py --all          (every ditty: data/music/dittyNN.h,
                                   and the battle music data/music/battle.h)

Format (all offsets relative to the start of the tune):
  header: 3 x 16-bit offset of each voice's stream (0 = voice unused)
  stream bytes:
    $00-$5F  note (0 = C-0 ... $5E = A#7): restart the voice with the
             current instrument at that pitch, then wait `dur` frames
    $60      gate off (release), wait `dur` frames
    $61      wait `dur` frames
    $62      end of this voice
    $63 lo hi  jump to offset (loops; battle music)
    $64 lo hi  call the part at offset (one level; battle music)
    $65      return from a part
    $80-$BF  dur = (b & $3F) + 1 frames (persists)
    $C0-$DF  instrument (index into the player's table, INSTR below)
Frames are PAL frames (50 Hz).

How the MOD is read:
  - speed (Fxx, xx < 32) gives frames per row; tempo is assumed 125
    (one tick per frame), which all the ditties use;
  - a note plays until the next note on its channel, a C00 (volume 0) on
    it, or the end of its sample (a non-looping sample's length at the
    note's playback rate);
  - the four channels share the SID's three voices: a note takes the
    voice its channel used last if that is free, else a free voice, else
    the voice whose note started first (it is cut);
  - each sample maps to one SID instrument by its name (INSTR_BY_NAME);
  - pitch: ProTracker C-2 (period 428) is C-4 (261.6 Hz), shifted by the
    per-ditty transpose in DITTIES;
  - the tune ends after the pattern break (Dxx) or the last row; the
    voices still sounding then get a gate off.
Battle music (--all, BATTLE below) loops: the channels go to fixed
voices, each pattern's part of a voice is a subroutine (repeated
patterns are stored once), and a voice's main stream calls them in the
song order and jumps back to its start.  A note still sounding at the
end of a pattern is not cut: the next part waits for its first note.
Volume slides and other effects are not converted.

Strict Python 3, no extra modules.  The ditties are UQM content
(CC BY-NC-SA 2.5): the output headers say so.
"""

import math
import os
import struct
import sys

PAULA = 3546895                       # PAL Amiga clock / 2
SID_CLOCK = 985248                    # PAL C64

# SID instruments: wave, attack/decay, sustain/release, pulse width high
# (the order is the player's table, music_c64.s INSTR)
INSTR = [
    ("pluck",   0x41, 0x09, 0x00, 0x06),   # pulse, short decay
    ("brass",   0x21, 0x48, 0xA9, 0x00),   # sawtooth, swell
    ("strings", 0x21, 0x8A, 0xA8, 0x00),   # sawtooth, slow attack
    ("bass",    0x41, 0x0A, 0x40, 0x04),   # narrow pulse
    ("noise",   0x81, 0x08, 0x00, 0x00),   # drums
    ("hihat",   0x81, 0x04, 0x00, 0x00),
    ("lead",    0x41, 0x2A, 0x86, 0x08),   # square, sustained
    ("bell",    0x11, 0x0B, 0x00, 0x00),   # triangle, long decay
]
INUM = dict((n[0], i) for i, n in enumerate(INSTR))

# sample name (lower case) part -> instrument
INSTR_BY_NAME = [
    ("hihat", "hihat"), ("snare", "noise"), ("drum", "noise"),
    ("tom", "noise"), ("bassd", "noise"), ("techhit", "noise"),
    ("perco", "noise"),
    ("bas", "bass"),
    ("string", "strings"), ("pan", "strings"), ("breath", "strings"),
    ("vox", "strings"), ("alien", "lead"),
    ("bigbow", "brass"), ("synth", "lead"), ("oil", "lead"),
    ("unimoll", "lead"),
    ("piano", "pluck"), ("pluck", "pluck"), ("beep", "bell"),
    ("gato", "pluck"), ("klaxon", "lead"),
]

# ship type -> (mod file, transpose, {sample number: instrument} overrides)
DITTIES = [
    ("humditty", 0, {}),        # 0 Earthling
    ("spaditty", 0, {}),        # 1 Spathi
    ("ariditty", 0, {1: "strings", 2: "lead"}),  # 2 Arilou
    ("yehditty", 0, {}),        # 3 Yehat
    ("shoditty", 0, {}),        # 4 Shofixti
    ("ilwditty", 0, {}),        # 5 Ilwrath
    ("mycditty", 0, {}),        # 6 Mycon
    ("urqditty", 0, {}),        # 7 Ur-Quan
    ("andditty", 0, {1: "lead", 2: "pluck"}),  # 8 Androsynth
    ("cheditty", 0, {}),        # 9 Chenjesu
    ("chmditty", 0, {}),        # 10 Chmmr
    ("druditty", 0, {}),        # 11 Druuge
    ("bladitty", 0, {}),        # 12 Kohr-Ah
    ("melditty", 0, {}),        # 13 Melnorme
    ("mmrditty", 0, {}),        # 14 Mmrnmhrm
    ("orzditty", 0, {}),        # 15 Orz
    ("pkuditty", 0, {}),        # 16 Pkunk
    ("slyditty", 0, {}),        # 17 Slylandro
    ("supditty", 0, {}),        # 18 Supox
    ("syrditty", 0, {}),        # 19 Syreen
    ("thrditty", 0, {}),        # 20 Thraddash
    ("umgditty", 0, {}),        # 21 Umgah
    ("utwditty", 0, {}),        # 22 Utwig
    ("vuxditty", 0, {}),        # 23 VUX
    ("zoqditty", 0, {}),        # 24 Zoq-Fot-Pik
]

NOTE_MAX = 0x5E                     # A#7: the SID's top is about B-7


# battle music: file, {sample: (instrument, transpose)}, {channel: voice}
# (the effects use voice 0 most, then 1; voice 2 only for explosions)
BATTLE = ("rawmusic/battle.mod",
          {1: ("bass", -24), 2: ("bass", -24), 3: ("noise", 0),
           4: ("lead", -12)},
          {0: 0, 1: 0, 2: 2, 3: 1})


def instr_for(name, num, overrides):
    if num in overrides:
        o = overrides[num]
        return INUM[o[0] if isinstance(o, tuple) else o]
    low = name.lower()
    for part, ins in INSTR_BY_NAME:
        if part in low:
            return INUM[ins]
    return INUM["pluck"]


def period_to_note(period, transpose):
    """semitone index, 0 = C-0; period 428 = C-4 = 48"""
    n = 48 + 12 * math.log2(428.0 / period) + transpose
    n = int(round(n))
    while n > NOTE_MAX:
        n -= 12
    while n < 0:
        n += 12
    return n


def read_mod(path):
    d = open(path, "rb").read()
    if d[1080:1084] != b"M.K.":
        raise SystemExit("%s: not a 4-channel M.K. MOD" % path)
    samples = [None]
    for i in range(31):
        o = 20 + i * 30
        name = d[o:o + 22].rstrip(b"\0").decode("latin1")
        ln, ft, vol, rs, rl = struct.unpack(">HBBHH", d[o + 22:o + 30])
        samples.append((name, ln * 2, rl > 1))
    order = list(d[952:952 + d[950]])
    rows = []                       # (frame, cells, order index)
    starts = []                     # first frame of each order entry
    frame, speed = 0, 6
    done = False
    for k, p in enumerate(order):
        base = 1084 + p * 1024
        starts.append(frame)
        for r in range(64):
            cells = []
            brk = False
            for c in range(4):
                b = d[base + r * 16 + c * 4: base + r * 16 + c * 4 + 4]
                smp = (b[0] & 0xF0) | (b[2] >> 4)
                per = ((b[0] & 0x0F) << 8) | b[1]
                eff, par = b[2] & 0x0F, b[3]
                if eff == 0xF and 0 < par < 32:
                    speed = par
                if eff in (0xB, 0xD):
                    brk = True
                cells.append((per, smp, eff, par))
            rows.append((frame, cells, k))
            frame += speed
            if brk:
                done = True
                break
        if done:
            break
    return samples, rows, frame, order, starts


def read_song(path):
    """a song (UQM's mode and conversation music) as it plays: from order
    position 0, Bxx jumping to position xx, Dxx breaking to the next
    position at row xx (its decimal digits), until a position and row
    already played (the loop) or the order's end (the loop to 0).  As
    read_mod, with segments for order (each a played run of one
    pattern's rows: (position, first row, last row + 1)), and the
    segment the song loops back to."""
    d = open(path, "rb").read()
    if d[1080:1084] != b"M.K.":
        raise SystemExit("%s: not a 4-channel M.K. MOD" % path)
    samples = [None]
    for i in range(31):
        o = 20 + i * 30
        name = d[o:o + 22].rstrip(b"\0").decode("latin1")
        ln, ft, vol, rs, rl = struct.unpack(">HBBHH", d[o + 22:o + 30])
        samples.append((name, ln * 2, rl > 1))
    order = list(d[952:952 + d[950]])
    rows, starts, segs = [], [], []
    seen = {}
    frame, speed = 0, 6
    pos, row = 0, 0
    while True:
        if pos >= len(order):
            pos, row = 0, 0
        if (pos, row) in seen:
            loop = seen[(pos, row)]
            break
        seen[(pos, row)] = len(segs)
        base = 1084 + order[pos] * 1024
        starts.append(frame)
        r0, nxt = row, None
        for r in range(row, 64):
            cells = []
            for c in range(4):
                b = d[base + r * 16 + c * 4: base + r * 16 + c * 4 + 4]
                smp = (b[0] & 0xF0) | (b[2] >> 4)
                per = ((b[0] & 0x0F) << 8) | b[1]
                eff, par = b[2] & 0x0F, b[3]
                if eff == 0xF and 0 < par < 32:
                    speed = par
                if eff == 0xB:
                    nxt = (par, nxt[1] if nxt else 0)
                if eff == 0xD:
                    nxt = (nxt[0] if nxt and nxt[0] != pos + 1 else pos + 1,
                           min(63, (par >> 4) * 10 + (par & 15)))
                cells.append((per, smp, eff, par))
            rows.append((frame, cells, len(segs)))
            frame += speed
            if nxt:
                break
        segs.append((pos, r0, r + 1))
        pos, row = nxt if nxt else (pos + 1, 0)
    return (samples, rows, frame, segs, starts), loop


def sample_transpose(num, overrides):
    o = overrides.get(num)
    return o[1] if isinstance(o, tuple) else 0


def mod_notes(path, transpose, overrides, chmap=None, song=None):
    """the notes of each SID voice: [start, end, note, instrument, chan]
    (song: read_song's, else read_mod's)"""
    samples, rows, end, order, starts = song or read_mod(path)
    # 1. per channel notes: (start, end, note, instrument)
    notes = []
    last_smp = [0] * 4
    playing = [None] * 4            # index into notes
    for frame, cells, k in rows:
        for c, (per, smp, eff, par) in enumerate(cells):
            if smp:
                last_smp[c] = smp
            stop = eff == 0xC and par == 0
            if (per or stop) and playing[c] is not None:
                n = notes[playing[c]]
                n[1] = min(n[1], frame)
                playing[c] = None
            if per and last_smp[c] and samples[last_smp[c]][1]:
                name, length, loop = samples[last_smp[c]]
                if loop:
                    stop_at = 1 << 30
                else:
                    rate = PAULA / float(per)
                    stop_at = frame + max(1, int(length / rate * 50))
                tr = transpose + sample_transpose(last_smp[c], overrides)
                notes.append([frame, stop_at, period_to_note(per, tr),
                              instr_for(name, last_smp[c], overrides), c])
                playing[c] = len(notes) - 1
    for n in notes:
        n[1] = min(n[1], end)
    # 2. channels -> 3 voices
    voices = [[], [], []]
    if chmap is not None:           # fixed: a note cuts the voice's last
        for n in notes:
            v = voices[chmap[n[4]]]
            if v and v[-1][1] > n[0]:
                v[-1][1] = n[0]
            v.append(n)
        return voices, end, order, starts, len(notes)
    busy_until = [0, 0, 0]
    chan_voice = {}
    for n in notes:                 # already in time order
        start = n[0]
        free = [v for v in range(3) if busy_until[v] <= start]
        v = chan_voice.get(n[4])
        if v is None or v not in free:
            if free:
                v = free[0]
            else:                   # cut the note that started first
                v = min(range(3), key=lambda k: voices[k][-1][0])
                if voices[v][-1][0] == start:
                    continue        # 4 notes at once: drop this one
                voices[v][-1][1] = start
        voices[v].append(n)
        busy_until[v] = n[1]
        chan_voice[n[4]] = v
    return voices, end, order, starts, len(notes)


def encode(vn, start, end, last):
    """a voice's notes in [start, end) as stream bytes; last: the tune
    ends here (gate off), else a note sounding at `end` rings on"""
    out = bytearray()
    state = {"dur": None, "ins": None}
    if True:

        def timed(code, frames):
            while frames > 0:
                step = min(frames, 64)
                if state["dur"] != step:
                    out.append(0x80 | (step - 1))
                    state["dur"] = step
                out.append(code)
                code = 0x61         # the rest of a long one: wait
                frames -= step
        vn = [n for n in vn if start <= n[0] < end]
        t = start
        for i, (s, e, note, ins, c) in enumerate(vn):
            e = min(e, end)
            if s > t:
                timed(0x61 if t == start else 0x60, s - t)
            if state["ins"] != ins:
                out.append(0xC0 | ins)
                state["ins"] = ins
            nxt = vn[i + 1][0] if i + 1 < len(vn) else None
            if nxt is not None and e >= nxt:
                timed(note, nxt - s)
                t = nxt
            else:
                timed(note, e - s)
                t = e
        if last:
            timed(0x60, 1)
        elif t < end:
            timed(0x61 if (not vn or vn[-1][1] >= end) else 0x60, end - t)
    return out


def convert(path, transpose, overrides):
    voices, end, order, starts, nnotes = mod_notes(path, transpose, overrides)
    streams = []
    for vn in voices:
        if not vn:
            streams.append(None)
            continue
        streams.append(encode(vn, 0, end, True) + b"\x62")
    hdr = bytearray()
    body = bytearray()
    off = 6
    for st in streams:
        if st is None:
            hdr += b"\0\0"
        else:
            hdr += struct.pack("<H", off + len(body))
            body += st
    return bytes(hdr + body), end, nnotes


def convert_battle(path, overrides, chmap):
    """looping tune: parts per (pattern, voice), stored once each"""
    voices, end, order, starts, nnotes = mod_notes(path, 0, overrides, chmap)
    bounds = starts + [end]
    parts = []                      # unique part bytes
    calls = [[], [], []]            # per voice: part index per order entry
    for v in range(3):
        for k in range(len(order)):
            b = bytes(encode(voices[v], bounds[k], bounds[k + 1], False)) \
                + b"\x65"
            if b not in parts:
                parts.append(b)
            calls[v].append(parts.index(b))
    # layout: header, main streams, parts
    main_len = [3 * len(order) + 3] * 3
    part_off = []
    off = 6 + sum(main_len)
    for b in parts:
        part_off.append(off)
        off += len(b)
    out = bytearray()
    mo = 6
    for v in range(3):
        out += struct.pack("<H", mo)
        mo += main_len[v]
    mo = 6
    for v in range(3):
        for idx in calls[v]:
            out += b"\x64" + struct.pack("<H", part_off[idx])
        out += b"\x63" + struct.pack("<H", mo)
        mo += main_len[v]
    for b in parts:
        out += b
    return bytes(out), end, nnotes


def convert_song(path, overrides, loop=True, budget=None):
    """a song (read_song): looping, as convert_battle's, the voices
    found as convert's and each main stream jumping back to the loop's
    segment; or (loop False: the red alert, the slides' tunes) once to
    its end, as a ditty.  budget (bytes, looping only): the song's
    opening, as many segments as fit, looping back to its loop if that
    is among them, else to its start (a program's RAM: C64FULLUQMPORT.md
    section 7.16)"""
    song, back = read_song(path)
    voices, end, segs, starts, nnotes = mod_notes(path, 0, overrides,
                                                  None, song)
    if loop and budget is not None:
        n = len(segs)
        while n > 1 and len(song_data(voices, starts, end, n,
                                      back if back < n else 0)) > budget:
            n -= 1
        if n < len(segs):
            end = starts[n]
            segs = segs[:n]
            back = back if back < n else 0
    if loop:
        return song_data(voices, starts, end, len(segs), back), end, nnotes
    out, body = bytearray(), bytearray()
    for vn in voices:
        if not vn:
            out += b"\0\0"
            continue
        out += struct.pack("<H", 6 + len(body))
        body += encode(vn, 0, end, True) + b"\x62"
    return bytes(out + body), end, nnotes


def song_data(voices, starts, end, nsegs, back):
    """a looping song's bytes: its first nsegs segments (starts, the
    last ending at starts[nsegs] or end), looping back to segment
    back"""
    bounds = starts[:nsegs] + [starts[nsegs] if nsegs < len(starts)
                               else end]
    parts, calls = [], [[], [], []]
    for v in range(3):
        for k in range(nsegs):
            b = bytes(encode(voices[v], bounds[k], bounds[k + 1], False)) \
                + b"\x65"
            if b not in parts:
                parts.append(b)
            calls[v].append(parts.index(b))
    used = [any(voices[v]) for v in range(3)]
    main_len = [3 * nsegs + 3 if used[v] else 0 for v in range(3)]
    part_off, off = [], 6 + sum(main_len)
    for b in parts:
        part_off.append(off)
        off += len(b)
    out, mo = bytearray(), 6
    for v in range(3):
        out += struct.pack("<H", mo if used[v] else 0)
        mo += main_len[v]
    mo = 6
    for v in range(3):
        if not used[v]:
            continue
        for idx in calls[v]:
            out += b"\x64" + struct.pack("<H", part_off[idx])
        out += b"\x63" + struct.pack("<H", mo + 3 * back)
        mo += main_len[v]
    for b in parts:
        out += b
    return bytes(out)


def write_header(out_path, name, data, src, frames):
    with open(out_path, "w") as f:
        f.write("/* %s: %s converted by tools/mod2sid.py (%d bytes, %.1f s).\n"
                " * UQM content, CC BY-NC-SA 2.5.  Generated: do not edit. */\n"
                % (os.path.basename(out_path), src, len(data), frames / 50.0))
        f.write("static const unsigned char %s[%d] =\n{\n" % (name, len(data)))
        for i in range(0, len(data), 12):
            f.write("    " + ", ".join("0x%02X" % b for b in data[i:i + 12])
                    + ",\n")
        f.write("};\n")


def main(argv):
    if argv[1:2] == ["--all"]:
        os.makedirs("data/music", exist_ok=True)
        total = 0
        for t, (mod, tr, ov) in enumerate(DITTIES):
            data, frames, n = convert("dittys/%s.mod" % mod, tr, ov)
            write_header("data/music/ditty%02d.h" % t, "ditty_%02d" % t,
                         data, "dittys/%s.mod" % mod, frames)
            total += len(data)
            print("ditty%02d %-9s %4d bytes %4.1f s %3d notes"
                  % (t, mod, len(data), frames / 50.0, n))
        print("total %d bytes" % total)
        data, frames, n = convert_battle(BATTLE[0], BATTLE[1], BATTLE[2])
        write_header("data/music/battle.h", "battle_music", data, BATTLE[0],
                     frames)
        print("battle %d bytes, %.1f s loop, %d notes" % (len(data),
                                                         frames / 50.0, n))
        return
    tr, name = 0, "tune"
    args = argv[1:]
    while args and args[0].startswith("-"):
        if args[0] == "-t":
            tr = int(args[1])
        elif args[0] == "-n":
            name = args[1]
        args = args[2:]
    data, frames, n = convert(args[0], tr, {})
    write_header(args[1], name, data, args[0], frames)
    print("%s: %d bytes, %.1f s, %d notes" % (args[1], len(data),
                                              frames / 50.0, n))


if __name__ == "__main__":
    main(sys.argv)
