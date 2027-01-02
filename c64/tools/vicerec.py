#!/usr/bin/env python3
"""vicerec.py - a VICE test run recorded as a video with its sound (make
vice-record: the playthrough, tools/viceplay.py), to look over the game
at the C64's own pace.

The run gets a screen and a sound card of its own, so the desktop and
the speakers are left alone:
  - a private X display (Xvfb) for VICE's window;
  - a PulseAudio null sink for VICE's sound (VICE_RECORD: the run's VICE
    at the C64's speed with its sound on, tools/viceplay.py);
  - ffmpeg records both as they go (x11grab, the sink's monitor), in
    real time: the moments the test stops the C64 to look at it (the
    remote monitor) stop its picture and sound alike, so they stay
    together.
Then the recording is cut to the C64's screen (found at its start: the
bluish rectangle of the BASIC start screen and its border), scaled 2x
(the nearest pixel) and encoded (H.264, AAC).  The run's output lines
become subtitles (OUT.srt and in the file, off by default) and its steps
chapters (tools/viceplay.py's say lines that are not a conversation's
picks), so a player can jump between them.

usage: vicerec.py [--keep] [--crop WxH+X+Y] OUT.mp4 -- COMMAND ...
  --keep   keep the raw recording (OUT.raw.mkv)
  --crop   the C64's screen in the raw recording, if not found
"""
import os
import re
import signal
import subprocess
import sys
import tempfile
import time

SCREEN_W, SCREEN_H = 1024, 768          # Xvfb's screen
FPS = 50


def free_display():
    n = 91
    while os.path.exists("/tmp/.X11-unix/X%d" % n) \
            or os.path.exists("/tmp/.X%d-lock" % n):
        n += 1
    return n


def srt_time(t):
    t = max(t, 0.0)
    ms = int(round(t * 1000))
    return "%02d:%02d:%02d,%03d" % (ms // 3600000, ms // 60000 % 60,
                                    ms // 1000 % 60, ms % 1000)


def find_crop(raw, tmp):
    """the C64's screen in the raw recording: the first second (of the
    first 30) whose bluish pixels (the BASIC screen and its border) make
    a large rectangle: its box"""
    from PIL import Image
    d = os.path.join(tmp, "frames")
    os.mkdir(d)
    subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-i", raw,
                    "-t", "30", "-vf", "fps=2", os.path.join(d, "f%03d.png")],
                   check=True)
    for f in sorted(os.listdir(d)):
        im = Image.open(os.path.join(d, f)).convert("RGB")
        w, h = im.size
        px = im.load()
        xs, ys = [], []
        for y in range(0, h, 2):
            for x in range(0, w, 2):
                r, g, b = px[x, y]
                if b > r + 40 and b > g + 20:
                    xs.append(x)
                    ys.append(y)
        if len(xs) < 20000:
            continue
        x0, x1, y0, y1 = min(xs), max(xs) + 2, min(ys), max(ys) + 2
        if x1 - x0 >= 300 and y1 - y0 >= 200:
            return x1 - x0, y1 - y0, x0, y0
    return None


def main():
    args = sys.argv[1:]
    keep = "--keep" in args
    if keep:
        args.remove("--keep")
    crop = None
    if "--crop" in args:
        i = args.index("--crop")
        m = re.match(r"(\d+)x(\d+)\+(\d+)\+(\d+)$", args[i + 1])
        crop = tuple(int(v) for v in m.groups())
        del args[i:i + 2]
    if len(args) < 3 or args[1] != "--":
        sys.exit(__doc__)
    out, command = os.path.abspath(args[0]), args[2:]
    base = re.sub(r"\.mp4$", "", out)
    raw = base + ".raw.mkv"
    tmp = tempfile.mkdtemp(prefix="vicerec")
    disp = free_display()
    sink = "uqm64rec%d" % os.getpid()
    procs = []
    module = None
    lines = []                          # (seconds, line)
    rc = 1
    t0 = t_end = time.time()
    # (stopped: the same clean-up, the screen and the sink gone)
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(143))
    try:
        xvfb = subprocess.Popen(["Xvfb", ":%d" % disp, "-screen", "0",
                                 "%dx%dx24" % (SCREEN_W, SCREEN_H),
                                 "-nolisten", "tcp"],
                                stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL)
        procs.append(xvfb)
        module = subprocess.run(
            ["pactl", "load-module", "module-null-sink",
             "sink_name=" + sink,
             "sink_properties=device.description=UQM64-recording"],
            stdout=subprocess.PIPE, universal_newlines=True,
            check=True).stdout.strip()
        for _ in range(50):
            if os.path.exists("/tmp/.X11-unix/X%d" % disp):
                break
            time.sleep(0.1)
        ff = subprocess.Popen(
            ["ffmpeg", "-nostdin", "-loglevel", "error", "-y",
             "-thread_queue_size", "512",
             "-f", "x11grab", "-draw_mouse", "0", "-framerate", str(FPS),
             "-video_size", "%dx%d" % (SCREEN_W, SCREEN_H),
             "-i", ":%d" % disp,
             "-thread_queue_size", "512",
             "-f", "pulse", "-i", sink + ".monitor",
             "-c:v", "libx264", "-preset", "ultrafast", "-crf", "12",
             "-c:a", "flac", raw])
        procs.append(ff)
        t0 = time.time()
        env = dict(os.environ, DISPLAY=":%d" % disp, PULSE_SINK=sink,
                   VICE_RECORD="1", PYTHONUNBUFFERED="1")
        run = subprocess.Popen(command, env=env, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT,
                               universal_newlines=True)
        procs.append(run)
        for line in run.stdout:
            sys.stdout.write(line)
            sys.stdout.flush()
            lines.append((time.time() - t0, line.rstrip("\n")))
        rc = run.wait()
        t_end = time.time()
        time.sleep(1)
        ff.send_signal(signal.SIGINT)   # (ffmpeg ends its file)
        ff.wait(timeout=60)
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    p.kill()
        if module:
            subprocess.run(["pactl", "unload-module", module])

    # the subtitles (each line until the next, 1 .. 5 s) and chapters
    srt = base + ".srt"
    with open(srt, "w") as f:
        for k, (t, ln) in enumerate(lines):
            nxt = lines[k + 1][0] if k + 1 < len(lines) else t + 5
            end = t + min(max(nxt - t, 1.0), 5.0)
            f.write("%d\n%s --> %s\n%s\n\n" % (
                k + 1, srt_time(t), srt_time(end),
                re.sub(r"[^ -~]", "", ln) or "..."))
    steps = [(t, re.sub(r"^viceplay: +[0-9.]+ s: ", "", ln))
             for t, ln in lines if re.match(r"viceplay: +[0-9.]+ s: \S", ln)]
    meta = os.path.join(tmp, "chapters.txt")
    with open(meta, "w") as f:
        f.write(";FFMETADATA1\n")
        for k, (t, what) in enumerate(steps):
            end = steps[k + 1][0] if k + 1 < len(steps) \
                else max(t + 1, lines[-1][0] + 1)
            what = re.sub(r"[^ -~]", "", what)[:80].strip() or "..."
            what = re.sub(r"([=;#\\])", r"\\\1", what)
            f.write("[CHAPTER]\nTIMEBASE=1/1000\nSTART=%d\nEND=%d\n"
                    "title=%s\n" % (int(t * 1000), int(end * 1000), what))

    if crop is None:
        crop = find_crop(raw, tmp)
    if crop is None:
        print("vicerec: the C64's screen not found: the whole screen kept"
              " (--crop WxH+X+Y)")
        vf = "null"
    else:
        w, h, x, y = crop
        print("vicerec: the C64's screen: %dx%d+%d+%d" % crop)
        vf = "crop=%d:%d:%d:%d,scale=%d:%d:flags=neighbor" % (
            w, h, x, y, (w * 2) & ~1, (h * 2) & ~1) if w < 500 else \
            "crop=%d:%d:%d:%d" % (w & ~1, h & ~1, x, y)
    subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-y",
                    "-i", raw, "-i", srt, "-i", meta,
                    "-map", "0:v", "-map", "0:a", "-map", "1:s",
                    "-map_metadata", "2", "-map_chapters", "2",
                    "-vf", vf, "-c:v", "libx264", "-preset", "medium",
                    "-crf", "20", "-tune", "animation", "-pix_fmt", "yuv420p",
                    "-c:a", "aac", "-b:a", "160k", "-c:s", "mov_text",
                    "-disposition:s:0", "0", "-movflags", "+faststart", out],
                   check=True)
    if not keep:
        os.remove(raw)
    for root, dirs, files in os.walk(tmp, topdown=False):
        for f in files:
            os.remove(os.path.join(root, f))
        for d in dirs:
            os.rmdir(os.path.join(root, d))
    os.rmdir(tmp)
    dur = t_end - t0
    print("vicerec: %s (%d min %d s, %d chapters), subtitles %s; the run's"
          " status %d" % (out, int(dur) // 60, int(dur) % 60, len(steps),
                          srt, rc))
    sys.exit(rc)


if __name__ == "__main__":
    main()
