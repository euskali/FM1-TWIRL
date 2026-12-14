#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""The bigger kit, heard: tests/scripts/kit.txt plays the ten drums one after another, 0.6 s apart from 1 s, on the
host (build/host/twirl.wav). Each sounds and stays under full scale; the three toms go low to high (LO TOM under TOM
under HI TOM); the crash rings longer than the open hat, and the ride longer than the closed one.

    sh tests/run_host.sh tests/scripts/kit.txt && python3 tests/kit_test.py
"""
import array
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FS = 44100
NAMES = ["KICK", "TOM", "SNARE", "CLAP", "HAT", "OPEN", "LO TOM", "HI TOM", "CRASH", "RIDE"]


def main():
    w = wave.open(str(ROOT / "build" / "host" / "twirl.wav"))
    a = array.array("h")
    a.frombytes(w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        a.byteswap()
    x = a[0::2]
    bad = []

    def check(ok, what):
        print("  %s  %s" % ("ok " if ok else "NOT", what))
        if not ok:
            bad.append(what)

    feats = {}
    for i, name in enumerate(NAMES):
        t0 = (1000 + 600 * i) * FS // 1000
        seg = x[t0:t0 + 590 * FS // 1000]
        top = max(abs(v) for v in seg)
        on = next((j for j, v in enumerate(seg) if abs(v) > top / 4), 0)
        lv = [max(abs(v) for v in seg[j:j + 441]) for j in range(on, len(seg) - 441, 441)]   # 10 ms at a time
        ring = next((k * 10 for k, v in enumerate(lv) if v < top / 10), len(lv) * 10)        # ms to a tenth
        body = seg[on + 441:on + 441 + 2205]                                                 # 10 to 60 ms in
        zc = sum(1 for p, q in zip(body, body[1:]) if (p < 0) != (q < 0)) * 10              # crossings a second
        feats[name] = (top, ring, zc)
        print("  %-7s top %5d  rings %4d ms  %5d crossings a second" % (name, top, ring, zc))
        check(300 < top < 32000, "%s sounds, under full scale" % name)
    check(feats["LO TOM"][2] < feats["TOM"][2] < feats["HI TOM"][2], "the toms go low to high")
    check(feats["CRASH"][1] > feats["OPEN"][1], "the crash rings longer than the open hat")
    check(feats["RIDE"][1] > feats["HAT"][1], "the ride rings longer than the closed hat")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
