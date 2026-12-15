#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The table waves (engine S_TAB in twirl.c): MUTE, REED, AAH and CLAV, each one cycle drawn from a list of overtone levels, not
from a recording. Written into firmware/src/twirl_tabs.h (the firmware's tables) and prototype/index.html (the same
levels, for the browser's PeriodicWave).

    tools/tab_waves.py            write both
    tools/tab_waves.py --check    only say whether they are what this file gives (tests/run_tests.sh)

How the levels were found (2026-12-14, all of it measured, none of it copied: a table is made from these numbers
alone, every overtone a sine). Each wave has two timbres, how a note starts (A) and how it goes on (B): the voice
fades from A to B as it starts and back towards A as it is let go.

  MUTE  a trumpet with a straight mute: the hook of a mid-80s dance record was an E-mu Emulator II sample of one.
        The overtones of the Emulator II library's own strait-mute-trumpet sample (four notes, 207 to 1071 Hz), as
        dB against frequency, pooled in third-octave bands, and checked against the record's hook (its spectrum
        matches that shape at r = 0.86..0.91, more than anything else in the song): weak below 1 kHz, a broad
        hump from 1.4 to 3.6 kHz (the mute's nasal "oh"), falling away above 4.5 kHz. A: the first 40 ms of each
        note, rounder (more of the low overtones, far less above 3 kHz); the record's stabs move the same way,
        dull for 10 ms, open by 30, the top falling first as they die.
  AAH   the ghostly "ah ah ah" line of the same record (1:47 to 1:50, A4 to D#5), overtone by overtone where its
        notes are held: a strong first and second, little from 1.5 to 3 kHz, an airy hump from 3.5 to 7.5 kHz. Read
        twice by the voice, 7 cents apart, with air (noise) all along: a choir sample's ghost.
  CLAV  a clavinet, the funky keyboard of early-70s soul (a string struck by a tangent near its end, read by a
        pickup close to it). The overall slope: the Emulator II library's own clavinet (three notes, 98 to 392 Hz,
        pooled in third-octave bands), measured the same way: A, the first 30 ms, near flat to 650 Hz, -12 at 1.3 kHz,
        -19 from 2 to 3.2 kHz, -40 at 10 kHz; B, 0.3 s on, the top gone (-38 at 3.2 kHz, -50 at 5 kHz). A was made a
        little brighter, for the bite. Over it the pickup's comb, by overtone number (so it moves with the note, as a
        string's does): each overtone times 0.35 + 0.65 |sin(pi k / 8.5)|, the hollow, nasal "quack".
  REED  the e-sax of an early-90s Swedish pop single: its own riff in the record (D#4 to G#4, six notes held over
        80 ms, where nothing else plays as loud there), overtone by overtone: a strong first and second, a dip at
        the fourth and fifth, a hump at the sixth and seventh (2.2 to 2.9 kHz), a step down at the eighth and again
        at the twelfth (above 4.6 kHz: a sampler's filter). A: its first 10 ms, the overtones above 2 kHz 12 dB
        lower, with the breath of the reed (noise, in twirl.c).

A table is 256 points of one cycle (257: the first again at the end, for the in-between). There is one for each
octave of the note, C2 up to C8 and over (TAB_NB): each is drawn for its octave's middle F#, the levels read off the
curve at each overtone's own frequency (so the resonances stay where they are in Hz, as a real horn's do) and only
the overtones that stay under 20 kHz at the octave's top B, so no octave folds back. Phases: Newman's (pi k^2 / n),
which keep a cycle's peak low. Every table is scaled to the same loudness (rms), all by one number, so that the
loudest point of any of them is full scale."""
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
N, NB, O0 = 256, 7, 2           # points a cycle; octaves; the first (MIDI octave 2: C1 = 24 .. so 24..35 is octave 2)
FS = 44100

# (Hz, dB): the curves above
WAVES = {
    "MUTE": {
        "A": [(220, -6), (450, -3), (565, -4), (900, -5), (1130, -5), (1425, -4), (1800, -5), (2260, -2), (2850, -8),
              (3590, -13), (4525, -23), (5700, -24), (7180, -31), (9050, -36), (11400, -45), (16000, -60)],
        "B": [(220, -17), (280, -18), (450, -10), (565, -8), (900, -8), (1130, -10), (1425, -2), (1800, -1),
              (2260, -1), (2850, -4), (3590, -4), (4525, -15), (5700, -18), (7180, -24), (9050, -35), (11400, -46),
              (16000, -60)],
    },
    "REED": {
        # the riff's overtones (1 to 24) at its middle, 392 Hz
        "B": [(392 * (h + 1), db) for h, db in enumerate(
            [0, -2, -7, -14, -15, -10, -10, -18, -17, -20, -18, -33, -32, -35, -45, -39, -45, -47, -49, -52, -48, -50,
             -58, -55])] + [(14000, -62), (20000, -70)],
    },
    "CLAV": {
        "A": [(100, 0), (300, -1), (650, -1), (1000, -5), (1300, -9), (2000, -13), (3200, -15), (4000, -19),
              (6400, -26), (10000, -36), (16000, -55)],
        "B": [(100, 0), (400, 0), (650, -4), (1000, -10), (1600, -17), (2500, -27), (3200, -36), (5000, -50),
              (8000, -60), (16000, -70)],
        "comb": 8.5,
    },
    "AAH": {
        # the ghostly "ah" line of a mid-80s dance hit, in the record (1:47 to 1:50, A4 to D#5, its notes where they
        # are held), overtone by overtone: a strong first and second (a near-sine, round), the middle falling gently
        # (there the notes differ, A#4's thin, D5's full: this is between them, as the thinner one sounded thin to
        # Eric), then a bright, airy hump from 3.5 to 7.5 kHz. A: the first of a note, rounder still
        "A": [(400, 0), (900, -6), (1300, -14), (2000, -24), (3000, -32), (4000, -28), (6000, -34), (9000, -45),
              (16000, -65)],
        "B": [(400, 0), (900, -3), (1300, -6), (1800, -9), (2300, -12), (2800, -15), (3300, -14), (3900, -12),
              (4600, -13), (5500, -16), (6500, -18), (7500, -20), (9000, -28), (12000, -40), (16000, -55)],
    },
}
WAVES["REED"]["A"] = [(hz, db - (12 if hz > 2000 else 4 * max(0.0, (hz - 1000) / 1000))) for hz, db in WAVES["REED"]["B"]]


def db_at(curve, hz):           # straight lines between the points, in dB against log frequency; flat below the first
    if hz <= curve[0][0]:
        return curve[0][1]
    for (h0, d0), (h1, d1) in zip(curve, curve[1:]):
        if hz <= h1:
            return d0 + (d1 - d0) * math.log(hz / h0) / math.log(h1 / h0)
    (h0, d0), (h1, d1) = curve[-2], curve[-1]
    return d1 + (d1 - d0) * math.log(hz / h1) / math.log(h1 / h0)


def midi_hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def levels(curve, octave, comb=0):   # the overtones' amplitudes for an octave (linear, the first overtone's own)
    mid, top = midi_hz(12 * (octave + 1) + 6), midi_hz(12 * (octave + 1) + 11) * 1.03   # (+1: MIDI 60 is C4, octave 4)
    n = min(N // 2 - 1, int(20000 / top))
    return [10 ** (db_at(curve, mid * k) / 20) * (0.35 + 0.65 * abs(math.sin(math.pi * k / comb)) if comb else 1)
            for k in range(1, n + 1)]


def cycle(amps):
    n = len(amps)
    return [sum(a * math.sin(2 * math.pi * (k + 1) * i / N + math.pi * (k + 1) ** 2 / n) for k, a in enumerate(amps))
            for i in range(N)]


def build():
    raw = {}
    for name, w in WAVES.items():
        for st in "AB":
            for b in range(NB):
                c = cycle(levels(w[st], O0 + b, w.get("comb", 0)))
                rms = math.sqrt(sum(v * v for v in c) / N)
                raw[name, st, b] = [v / rms for v in c]
    scale = 32767 / max(max(abs(v) for v in c) for c in raw.values())
    return {k: [round(v * scale) for v in c] for k, c in raw.items()}


def c_text(t):
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */",
           "/* The table waves' cycles (S_TAB in twirl.c), written by tools/tab_waves.py: do not edit; change the levels",
           " * there. [timbre: 0 how a note starts, 1 how it goes on][octave of the note, from %d][point] */" % O0,
           "#define TAB_N %du" % N, "#define TAB_NB %du" % NB, "#define TAB_O0 %du" % O0]
    for name in WAVES:
        out.append("static const int16_t TAB_%s[2][TAB_NB][TAB_N + 1] = {" % name)
        for st in "AB":
            out.append("  {")
            for b in range(NB):
                c = t[name, st, b] + [t[name, st, b][0]]
                rows = [", ".join("%d" % v for v in c[i:i + 16]) for i in range(0, N + 1, 16)]
                out.append("    {" + ",\n     ".join(rows) + "},")
            out.append("  },")
        out.append("};")
    return "\n".join(out) + "\n"


def js_text():                  # the overtones of octave 4 (C4..B4), both timbres, for the prototype's PeriodicWave
    rows = []
    for name, w in WAVES.items():
        a, b = levels(w["A"], 4, w.get("comb", 0)), levels(w["B"], 4, w.get("comb", 0))
        rows.append("  %s: [[%s], [%s]]," % (name, ", ".join("%.4f" % v for v in a), ", ".join("%.4f" % v for v in b)))
    return "const TAB_HARM = {               /* (tools/tab_waves.py) the table waves' overtones, C4..B4: [start, on] */\n" + "\n".join(rows) + "\n};"


def main():
    check = "--check" in sys.argv
    bad = 0
    hdr = ROOT / "firmware/src/twirl_tabs.h"
    new = c_text(build())
    if not hdr.exists() or hdr.read_text() != new:
        if check: print("stale:", hdr); bad = 1
        else: hdr.write_text(new); print("written:", hdr)
    html = ROOT / "prototype/index.html"
    src = html.read_text()
    rx = re.compile(r"const TAB_HARM = \{.*?\n\};", re.S)
    m = rx.search(src)
    js = js_text()
    if not m: print("no TAB_HARM table in", html); bad = 1
    elif m.group(0) != js:
        if check: print("stale:", html); bad = 1
        else: html.write_text(src[:m.start()] + js + src[m.end():]); print("written:", html)
    sys.exit(bad)


if __name__ == "__main__":
    main()
