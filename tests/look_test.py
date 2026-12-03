#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Twirl's look: the firmware's screens against the design's, dot for dot.

tests/run_host.sh tests/scripts/look.txt leaves the firmware's screens in build/host (twice the size); design/screens
holds what each must be, drawn by the prototype (tools/proto_shots.py), which draws as the design system's own
renderer does. A dot is compared as the panel stores it (RGB565). The shots, and a picture of what differs, are kept
in build/host/look for a look.
"""
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHOTS = {            # tests/scripts/look.txt: the time of a shot -> the screen it must be
    200: "boot",
    1800: "tracks",
    2200: "notes-pitched",
    2700: "notes-drum",
    3200: "empty",
    3600: "song",
    3900: "toast",
}


def dots(path, scale):
    im = Image.open(path).convert("RGB")
    if im.size != (240 * scale, 240 * scale):
        raise SystemExit("%s is %dx%d, not %dx%d" % (path, im.size[0], im.size[1], 240 * scale, 240 * scale))
    px = im.load()
    out = []
    for y in range(240):
        for x in range(240):
            r, g, b = px[x * scale, y * scale]
            out.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return out


def main():
    keep = ROOT / "build" / "host" / "look"
    keep.mkdir(parents=True, exist_ok=True)
    bad = 0
    for ms, name in SHOTS.items():
        shot = ROOT / "build" / "host" / ("twirl-%d.png" % ms)
        want = ROOT / "design" / "screens" / (name + ".png")
        if not shot.exists():
            print("%-14s no shot at %d ms (%s)" % (name, ms, shot.name))
            bad += 1
            continue
        a, b = dots(shot, 2), dots(want, 1)
        n = sum(1 for p, q in zip(a, b) if p != q)
        Image.open(shot).save(keep / (name + ".png"))
        if n:
            bad += 1
            diff = Image.new("RGB", (240, 240), (0, 0, 0))
            diff.putdata([(255, 0, 0) if p != q else (0, 0, 0) for p, q in zip(a, b)])
            diff.resize((480, 480), Image.NEAREST).save(keep / (name + "-differs.png"))
            ys = [i // 240 for i, (p, q) in enumerate(zip(a, b)) if p != q]
            xs = [i % 240 for i, (p, q) in enumerate(zip(a, b)) if p != q]
            print("%-14s %5d dots differ, within x %d..%d, y %d..%d" % (name, n, min(xs), max(xs), min(ys), max(ys)))
        else:
            print("%-14s as designed" % name)
    if bad:
        raise SystemExit("%d of %d screens are not as designed (build/host/look)" % (bad, len(SHOTS)))


if __name__ == "__main__":
    main()
