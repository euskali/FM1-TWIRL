#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Accents, heard: tests/scripts/accent.txt puts a LOUD kick on step 1 and a plain one on step 5 of an empty pattern,
then plays it (from 5.3 s, on the host: build/host/twirl.wav). The first kick must be clearly louder than the second
(half as loud again, give or take), and both under full scale.

    sh tests/run_host.sh tests/scripts/accent.txt && python3 tests/accent_test.py
"""
import array
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FS = 44100


def main():
    w = wave.open(str(ROOT / "build" / "host" / "twirl.wav"))
    a = array.array("h")
    a.frombytes(w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        a.byteswap()
    x = a[0::2]
    t0 = 5300 * FS // 1000
    on = next(j for j in range(t0, len(x)) if abs(x[j]) > 2000)   # the first kick
    step = 60 * FS // (100 * 4)                                    # 100 BPM: a sixteenth
    loud = max(abs(v) for v in x[on:on + step])
    plain = max(abs(v) for v in x[on + 4 * step - step // 4:on + 5 * step])
    r = loud / max(plain, 1)
    print("  loud kick %d, plain kick %d: %.2f times" % (loud, plain, r))
    ok = 1.3 <= r <= 1.7 and loud < 32767
    print("  %s  the LOUD kick is half as loud again, under full scale" % ("ok " if ok else "NOT"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
