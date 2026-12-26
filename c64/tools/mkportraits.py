#!/usr/bin/env python3
"""mkportraits.py - the dialogue's portraits for the COMM program
(C64FULLUQMPORT.md section 7.9, make portraits): each script's UQM
background (comm/<race>/<race>-000.png) converted by tools/mkportrait
(Go, with mc64convert's engine: 32 x 13 multicolour cells, the bitmap,
the colours and colour RAM a byte a cell, the background) and packed
(tools/pack.py's format).  tools/mkcomm.py puts it in the script's
overlay file before the overlay; game/main_comm.c load_script unpacks
it to $E000 and portrait_show sets it out on the screen.  The Yehat
rebels have the Yehat's portrait, the starbase the commander's (as
UQM's).

    OUTDIR/v<id>        the portrait of script id (2 digits), packed

usage: mkportraits.py UQM_CONTENT_BASE MKPORTRAIT OUTDIR [SHEET.png]
(run from c64/; MKPORTRAIT: the built tools/mkportrait)
"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mktext as mt  # noqa: E402

COLS, ROWS = 32, 13                 # (tools/mkportrait/main.go)
RAW = COLS * ROWS * 10 + 1

# the scripts in their ids' order (tools/commwalk.c --texts), each with
# the comm/ folder of its portrait
SCRIPTS = ["arilou", "kohrah", "chmmr", "commander", "druuge", "ilwrath",
           "melnorme", "mycon", "orz", "pkunk", "yehat", "shofixti",
           "probe", "slylandro", "safeones", "spathi", "commander",
           "supox", "syreen", "talkingpet", "thraddash", "umgah",
           "urquan", "utwig", "vux", "yehat", "zoqfotpik"]
OWNER = {"commander": 3, "yehat": 25}


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    base, tool, out = sys.argv[1:4]
    sheet = sys.argv[4] if len(sys.argv) == 5 else None
    os.makedirs(out, exist_ok=True)
    previews = []
    packed = {}
    with tempfile.TemporaryDirectory() as tmp:
        for sid, race in enumerate(SCRIPTS):
            owner = OWNER.get(race, sid)
            if owner != sid:
                continue
            raw = os.path.join(tmp, "%02d.raw" % sid)
            pv = os.path.join(tmp, "%02d.png" % sid)
            subprocess.run([tool, os.path.join(base, "comm", race,
                                               race + "-000.png"), raw, pv],
                           check=True)
            data = open(raw, "rb").read()
            if len(data) != RAW:
                sys.exit("mkportraits: %s: %d bytes, not %d"
                         % (race, len(data), RAW))
            f = mt.pk.encode(data, mt.pk.parse(data))
            segs = mt.pk.decode(f, -0x10000)
            if len(segs) != 1 or segs[0][1] != data:
                sys.exit("mkportraits: %s: does not unpack to itself" % race)
            packed[race] = f
            previews.append(pv)
            print("%2d %-11s packed %4d bytes" % (sid, race, len(f)))
        try:
            from PIL import Image
        except ImportError:
            if sheet:
                print("mkportraits: no PIL, no sheet")
            sheet = None
        if sheet:
            ims = [Image.open(p).convert("RGB") for p in previews]
            w, h = ims[0].size
            cols = 3
            s = Image.new("RGB", (cols * (w + 8), (len(ims) + cols - 1)
                                  // cols * (h + 8)))
            for i, im in enumerate(ims):
                s.paste(im, (i % cols * (w + 8), i // cols * (h + 8)))
            s.save(sheet)
    total = 0
    for sid, race in enumerate(SCRIPTS):
        with open(os.path.join(out, "v%02d" % sid), "wb") as g:
            g.write(packed[race])
        total += len(packed[race])
    print("mkportraits: %d portraits, %d scripts' files, %d bytes"
          % (len(packed), len(SCRIPTS), total))


if __name__ == "__main__":
    main()
