#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Swing, timed: tests/scripts/swing.txt played on the host (build/host/twirl.wav): a hat on every step of a bar, at
100 BPM (a step 150 ms, a tick 25 ms), SWING 2. The second eighth of each beat comes 4 ticks late (100 ms), the
sixteenths either side of it 2 ticks (50 ms): the hats land at 0, 200, 400 and 500 ms of each beat (600 ms).

    sh tests/run_host.sh tests/scripts/swing.txt && python3 tests/swing_test.py
"""
import array
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FS = 44100
PLAY = 4100                                         # when the script presses PLAY, in ms


def main():
    w = wave.open(str(ROOT / "build" / "host" / "twirl.wav"))
    a = array.array("h")
    a.frombytes(w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        a.byteswap()
    x = a[0::2]
    hop = FS // 1000                                # the level a millisecond
    env = [max(abs(v) for v in x[i:i + hop]) for i in range(0, len(x) - hop, hop)]
    peak = max(env)
    if peak < 500:
        raise SystemExit("swing: nothing to hear")
    on, armed = [], True                            # a hat: the level jumps over a third of the loudest, from under a tenth
    for i, e in enumerate(env[PLAY:], PLAY):       # (from PLAY: the hats put in before sounded as they went in)
        if armed and e > peak / 3:
            on.append(i); armed = False
        elif e < peak / 10:
            armed = True
    if len(on) < 16:
        raise SystemExit("swing: %d hats heard, not 16 or more" % len(on))
    got = [[t - on[b * 4] for t in on[b * 4:b * 4 + 4]] for b in range(4)]   # each beat from its own first hat
    bad = [(b + 1, g) for b, g in enumerate(got) if any(abs(x - y) > 3 for x, y in zip(g, (0, 200, 400, 500)))]
    print("swing: the hats of each beat at", got, "ms")
    if bad:
        raise SystemExit("swing: hats off where SWING 2 puts them (0, 200, 400, 500 ms): beats %s" % bad)
    print("swing: 16 hats, each within 3 ms of where SWING 2 puts it")

if __name__ == "__main__":
    main()
