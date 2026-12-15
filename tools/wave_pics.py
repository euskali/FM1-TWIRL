#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The little pictures of the seventeen waves on the sound's screen: two cycles each, 64 dots wide and 14 tall, worked
out here once and written into the firmware (twirl.c) and the prototype (index.html) as the same table, so both draw
the same dots. Each picture is 64 letters, a column each, 0 to d: how high the wave is in that column.

    python3 tools/wave_pics.py           write them in
    python3 tools/wave_pics.py --check   fail if either is not what this gives

They are the waves as they start (BRIGHT in the middle, no filter): what the engine begins from, not the sound it
ends up as."""
import math, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
W, H, CYC = 64, 14, 2
sys.path.insert(0, str(ROOT / "tools"))
NAMES = ["SQUARE", "PULSE", "THIN", "SOFT", "SAW", "SAWS", "BELL", "GLASS", "WOOD", "PLUCK", "ORGAN", "BASS", "VOX", "SYNC", "MUTE", "REED", "AAH", "CLAV"]


def table(name):                # a table wave (tools/tab_waves.py): how it goes on, C4..B4, read between its points
    import tab_waves
    t = tab_waves.build()[name, "B", 4 - tab_waves.O0]
    def f(p):
        x = (p % 1.0) * tab_waves.N; i = int(x); a, b = t[i % tab_waves.N], t[(i + 1) % tab_waves.N]
        return (a + (b - a) * (x - i)) / 32767
    return f


def pulse(p, duty): return 1.0 if p % 1.0 < duty else -1.0
def tri(p): p %= 1.0; return 4 * p - 1 if p < 0.5 else 3 - 4 * p
def saw(p): return 2 * (p % 1.0) - 1
def fm(p, ratio, depth=0.9): return math.sin(2 * math.pi * p + depth * math.sin(2 * math.pi * p * ratio))


WAVES = {
    "SQUARE": lambda p: pulse(p, 0.5),
    "PULSE": lambda p: pulse(p, 0.25),
    "THIN": lambda p: pulse(p, 0.125),
    "SOFT": tri,
    "SAW": saw,
    "SAWS": lambda p: (saw(p) + saw(p * 1.08 + 0.35)) / 2,   # two saws a little apart
    "BELL": lambda p: fm(p, 3.5),
    "GLASS": lambda p: fm(p, 7),
    "WOOD": lambda p: fm(p, 4),
    "PLUCK": lambda p: fm(p, 1),
    "ORGAN": lambda p: fm(p, 1, 0.5),                     # the same pitch twice, held: gentler
    "BASS": lambda p: 0.8 * tri(p) + 0.2 * pulse(p, 0.5),
    "SYNC": lambda p: math.tanh(1.5 * (saw((p % 1.0) * 2.6) + 0.5 * pulse(p, 0.5))),   # the saw started again each cycle, a square under it, fuzzed
    "MUTE": table("MUTE"),
    "REED": table("REED"),
    "AAH": table("AAH"),
    "CLAV": table("CLAV"),
    "VOX": lambda p: 0.55 * math.sin(2 * math.pi * p) + 0.45 * math.sin(2 * math.pi * 3 * p) * math.exp(-2 * (p % 1.0)),   # a voice: the pitch, and a ring near AH's first resonance each cycle
}


def pic(name):
    out = ""
    for x in range(W):
        v = WAVES[name]((x + 0.5) / W * CYC)
        out += "0123456789abcd"[max(0, min(H - 1, round((v + 1) / 2 * (H - 1))))]
    return out


def blocks():
    pics = [pic(n) for n in NAMES]
    c = "\n".join('    "%s",   /* %s */' % (p, n) for p, n in zip(pics, NAMES))
    js = "\n".join("  '%s',   /* %s */" % (p, n) for p, n in zip(pics, NAMES))
    return ("static const char WPIC[][65] = {   /* (tools/wave_pics.py) */\n" + c + "\n};",
            "const WPIC = [                     /* (tools/wave_pics.py) */\n" + js + "\n];")


def main():
    c, js = blocks()
    files = [(ROOT / "firmware/src/twirl.c", re.compile(r"static const char WPIC\[\]\[65\] = \{.*?\n\};", re.S), c),
             (ROOT / "prototype/index.html", re.compile(r"const WPIC = \[.*?\n\];", re.S), js)]
    bad = 0
    for path, rx, new in files:
        src = path.read_text()
        m = rx.search(src)
        if not m: print("no WPIC table in", path); bad = 1; continue
        if m.group(0) != new:
            if "--check" in sys.argv: print("stale:", path); bad = 1
            else: path.write_text(src[:m.start()] + new + src[m.end():]); print("written:", path)
    sys.exit(bad)


if __name__ == "__main__":
    main()
