#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Twirl's sounds, measured: tests/scripts/sound.txt played on the host (build/host/twirl.wav).

    sh tests/run_host.sh tests/scripts/sound.txt && python3 tests/sound_test.py

The four knobs do what they are called: START makes a note rise slowly, RING makes it fall slowly, BRIGHT moves its
weight up and down, WOBBLE moves its pitch. And every sound in firmware/src/twirl.c's SOUND sounds, stays under full
scale, and is not another one under a second name: each pair differs in how it starts, how it lasts, how it ends,
how its pitch moves, or in the strength of one of its first eight harmonics.
A sound whose pitch slides into the note starts above it or below it, as its line in the table says.
No ear in this: what a sound is like to hear, only a listen tells (tests/scripts/sounds.txt plays them all)."""
import array
import math
import re
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FS = 44100
WIN = 128                       # the level is the largest swing in 128 frames: 2.9 ms, more than a cycle of A4


def ms(t):
    return int(t * FS / 1000)


def load(path):
    w = wave.open(str(path))
    if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (FS, 2, 2):
        raise SystemExit("%s is not 44.1 kHz, 2 channels, 16 bits" % path)
    a = array.array("h")
    a.frombytes(w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        a.byteswap()
    return a[0::2]


def level(x, a, b):
    return [max(abs(v) for v in x[i:i + WIN]) for i in range(a, b, WIN)]


def at(x, t):                   # the level at a time (ms)
    return max(abs(v) for v in x[ms(t):ms(t) + WIN])


def start(x, t_on, t_off):      # a note: (where it starts, ms; its top; how long from 5 % to 80 % of the top, ms)
    a = ms(t_on - 20)
    e = level(x, a, ms(t_off + 300))
    top = max(e)
    if top == 0:
        return t_on, 0, 0.0
    i = next(k for k, v in enumerate(e) if v > 0.05 * top)
    j = next(k for k, v in enumerate(e) if k >= i and v >= 0.8 * top)
    return (a + i * WIN) * 1000.0 / FS, top, (j - i) * WIN * 1000.0 / FS


def weight(x, t0, t1):          # how much of it is high: the size of its frame-to-frame steps over its own size
    s = x[ms(t0):ms(t1)]
    d = sum((s[i] - s[i - 1]) ** 2 for i in range(1, len(s)))
    q = sum(v * v for v in s)
    return math.sqrt(d / q) if q else 0.0


def loud(x, t0, t1):
    s = x[ms(t0):ms(t1)]
    return 20 * math.log10(max(math.sqrt(sum(v * v for v in s) / len(s)), 1) / 32768.0)


def wobble(x, t0, t1):          # how far the pitch moves: (highest - lowest) / mean, of the pitch over each 20 ms
    a, b = ms(t0), ms(t1)
    c = [i - 1 + (-x[i - 1]) / (x[i] - x[i - 1]) for i in range(a + 1, b) if x[i - 1] < 0 <= x[i]]
    f, step = [], ms(20)
    for s in range(a, b - step, step):
        cc = [v for v in c if s <= v < s + step]
        if len(cc) >= 3:
            f.append((len(cc) - 1) * FS / (cc[-1] - cc[0]))
    return (max(f) - min(f)) / (sum(f) / len(f)) if len(f) >= 3 else 0.0


def pitch(x, t0, t1):           # the pitch between two times, Hz: how often it goes up through zero
    a, b = ms(t0), ms(t1)
    c = [i - 1 + (-x[i - 1]) / (x[i] - x[i - 1]) for i in range(a + 1, b) if x[i - 1] < 0 <= x[i]]
    return (len(c) - 1) * FS / (c[-1] - c[0]) if len(c) >= 2 else 0.0


def harmonics(x, t0, f0=440.0, n=4410, k=8):    # the first k harmonics of f0 over 0.1 s, dB under the strongest (to -40)
    a = ms(t0)
    xs = [x[a + i] * (0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1))) for i in range(n)]
    amp = []
    for h in range(1, k + 1):
        c = 2 * math.cos(2 * math.pi * f0 * h / FS)
        s1 = s2 = 0.0
        for v in xs:
            s1, s2 = v + c * s1 - s2, s1
        amp.append(math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0)) * 4 / n)
    top = max(max(amp), 1e-9)
    return [max(20 * math.log10(max(v, 1e-9) / top), -40.0) for v in amp]


def main():
    x = load(ROOT / "build" / "host" / "twirl.wav")
    src = (ROOT / "firmware" / "src" / "twirl.c").read_text()
    table = src[src.index("static const sound_t SOUND[] = {"):]       # the twenty: {name, wave, slide, shape}
    rows = re.findall(r'^\s*\{"([A-Z]+)",\s*WV_[A-Z]+,\s*(\d+),', table[:table.index("\n};")], re.M)
    slide = re.search(r'static const slide_t SLIDE\[\] = \{(.*?)\};', src, re.S).group(1)
    sbend = [int(b) for b, _, _ in re.findall(r'\{(-?\d+),\s*(\d+),\s*(\d+)\}', slide)]   # each slide's bend
    names = [n for n, _ in rows]
    bends = dict((n, sbend[int(k)]) for n, k in rows if sbend[int(k)])   # (only the ones that slide)
    played = sum(1 for l in (ROOT / "tests" / "scripts" / "sound.txt").read_text().splitlines()
                 if l.split()[1:] == ["keys", "0x10000"] and int(l.split()[0]) >= 10000)
    bad = []

    def check(ok, what):
        print("  %s  %s" % ("ok " if ok else "NOT", what))
        if not ok:
            bad.append(what)

    print("the knobs (the beep, A4):")
    _, top0, rise0 = start(x, 1000, 1400)
    _, top1, rise1 = start(x, 2000, 3000)
    check(rise0 < 30, "START as it comes: it is there in %.0f ms" % rise0)
    check(rise1 > 300, "START all the way up: it takes %.0f ms to rise" % rise1)
    check(at(x, 1700) < 0.02 * top0, "RING as it comes: 0.3 s after it is let go it is gone (%.1f %% left)" % (100.0 * at(x, 1700) / top0))
    top2 = max(level(x, ms(4000), ms(4200)))
    check(at(x, 4700) > 0.5 * top2, "RING all the way up: 0.5 s after it is let go %.0f %% is left" % (100.0 * at(x, 4700) / top2))
    w_mid, w_lo, w_hi = weight(x, 1100, 1380), weight(x, 6100, 6380), weight(x, 7100, 7380)
    check(w_lo * 1.3 < w_mid and w_mid * 1.3 < w_hi, "BRIGHT down, as it comes, up: its weight goes %.3f, %.3f, %.3f" % (w_lo, w_mid, w_hi))
    p0, p1 = wobble(x, 1100, 1380), wobble(x, 8100, 8750)
    check(p0 < 0.01 and p1 > 0.06, "WOBBLE as it comes, all the way up: the pitch moves by %.1f %%, %.1f %%" % (100 * p0, 100 * p1))

    print("the sounds (A4, 0.3 s, each as it comes):")
    print("  %-6s %6s %6s %7s %7s %7s %7s %6s   %s" % ("", "top", "dB", "rise ms", "at 0.25", "ended", "weight", "wobble", "harmonics 1..8, dB under the strongest"))
    feat, slides = [], []
    for i, name in enumerate(names):
        t = 10000 + 1500 * i
        on, top, rise = start(x, t, t + 300)
        if top < 300:
            check(False, "%s sounds (its top is %d of 32767)" % (name, top))
            feat.append(None)
            continue
        held = at(x, on + 250) / top
        tail = at(x, t + 500) / top
        wob = wobble(x, on + 60, t + 290) if held > 0.8 else 0.0
        wt = weight(x, on + 40, on + 140)
        hm = harmonics(x, on + 40)
        feat.append((name, rise, held, tail, wob, wt, hm))
        print("  %-6s %6d %6.1f %7.0f %7.2f %7.2f %7.3f %5.1f%%   %s" % (name, top, loud(x, on + 40, on + 240), rise, held, tail, wt, 100 * wob, " ".join("%4.0f" % v for v in hm)))
        if top >= 32000:
            check(False, "%s stays under full scale (its top is %d)" % (name, top))
        if bends.get(name):
            p0, p1 = pitch(x, on + 2, on + 22), pitch(x, t + 250, t + 295)
            slides.append((bends[name] > 0 and p0 > 1.2 * p1) or (bends[name] < 0 and 0 < p0 < p1 / 1.2))
            print("         its pitch slides from %.0f Hz %s to %.0f Hz" % (p0, "down" if bends[name] > 0 else "up", p1))
    check(len(names) == played and all(feat), "all %d sounds sound, under full scale (sound.txt plays %d)" % (len(names), played))

    check(len(slides) == len(bends) and all(slides), "the %d that slide start above the note, or below it, as the table says" % len(bends))

    worst = None
    for i in range(len(feat)):
        for j in range(i + 1, len(feat)):
            if not feat[i] or not feat[j]:
                continue
            a, b = feat[i], feat[j]
            d = max(abs(math.log2(max(a[1], 3.0) / max(b[1], 3.0))),            # the rise, doubled or halved
                    abs(a[2] - b[2]) / 0.2, abs(a[3] - b[3]) / 0.2,             # what is left while held, after it ended
                    abs(a[4] - b[4]) / 0.01,                                    # the pitch's movement
                    max(abs(p - q) for p, q in zip(a[6], b[6])) / 6.0)          # a harmonic by 6 dB
            if worst is None or d < worst[0]:
                worst = (d, a[0], b[0])
    if worst:
        check(worst[0] >= 1.0, "no two are alike: the nearest pair is %s and %s (%.1f times the least difference that counts)" % (worst[1], worst[2], worst[0]))
    if bad:
        raise SystemExit("%d of the sound checks failed" % len(bad))


main()
