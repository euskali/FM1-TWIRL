#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A song kept before a track had a wave and a slide of its own (song_t version 2, 8 bytes shorter) is read as it was.

    python3 tests/old_song_test.py <store>

From a host store (DINGHY_STORE) that holds the song MAKE A SOUND left in place 1, two copies are made with that song
open, its LEAD set to the flute: one as version 3 (the flute's wave and slide written out), one as version 2 (cut
short, as a build before waves kept it). tests/scripts/oldsong.txt runs on each; the screens and the sound must be the
same, dot for dot and sample for sample: version 2 was given what version 3 says. (Were it not read, a new song would
be open and LEAD would be the beep.)"""
import shutil, subprocess, sys, os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTOR_MAX, SLOT_MAX, NBLOB = 4084, 16372, 8
SET0 = 0
SLOT0 = (SECTOR_MAX + 4) * (1 + NBLOB)
V3, V2, SIZE3, SIZE2 = 0x54570003, 0x54570002, 8284, 8276
SND, WAV, SLD, LEAD, FLUTE, SOFT = 6, 8276, 8280, 2, 1, 3


def le(b, o):
    return int.from_bytes(b[o:o + 4], "little")


def main():
    src = bytearray(Path(sys.argv[1]).read_bytes())
    slot = SLOT0                                    # place 1: the song MAKE A SOUND was made in
    assert src[slot] and (src[slot + 1] | src[slot + 2] << 8 | src[slot + 3] << 16) == SIZE3, "a version 3 song in place 1"
    song = bytearray(src[slot + 4: slot + 4 + SIZE3])
    assert le(song, 0) == V3
    song[SND + LEAD], song[WAV + LEAD], song[SLD + LEAD] = FLUTE, SOFT, 0
    src[SET0 + 4 + 4] = 0                           # (settings: the open song is the first)
    out = {}
    for name, data in (("v3", song), ("v2", song[:SIZE2])):
        st = bytearray(src)
        d = bytearray(data)
        if name == "v2":
            d[0:4] = V2.to_bytes(4, "little")
        st[slot + 1: slot + 4] = len(d).to_bytes(3, "little")
        st[slot + 4: slot + 4 + SIZE3] = bytes(SIZE3)
        st[slot + 4: slot + 4 + len(d)] = d
        path = ROOT / "build" / ("store-" + name + ".bin")
        path.write_bytes(st)
        for p in (ROOT / "build" / "host").glob("twirl-*.png"):
            p.unlink()                              # (only this run's screens)
        subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/oldsong.txt"], cwd=ROOT, check=True,
                       env=dict(os.environ, DINGHY_STORE=str(path)), stdout=subprocess.DEVNULL)
        host = ROOT / "build" / "host"
        out[name] = (sorted((p.name, p.read_bytes()) for p in host.glob("twirl-*.png")), (host / "twirl.wav").read_bytes())
        for p in host.glob("twirl-*.png"):
            shutil.copy(p, ROOT / "build" / (name + "-" + p.name))
    same_screens = out["v2"][0] == out["v3"][0] and len(out["v3"][0]) > 0
    same_sound = out["v2"][1] == out["v3"][1]
    print("  %s  the screens of a version 2 song are those of the same song as version 3 (%d)" % ("ok " if same_screens else "NOT", len(out["v3"][0])))
    print("  %s  and so is its sound (%d bytes)" % ("ok " if same_sound else "NOT", len(out["v3"][1])))
    sys.exit(0 if same_screens and same_sound else 1)


if __name__ == "__main__":
    main()
