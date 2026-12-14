#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Songs kept by earlier builds are read as they were: version 6 (laid out as 7, but MY 1..8 at 23..30), version 5 (six tracks: BELL, the sixth, is dropped), version 4
(six tracks, and before BOT, MY 1..8 one lower), version 3 (four tracks, every pattern a bar) and version 2 (also
before a track had a wave and a slide of its own, 8 bytes shorter).

    python3 tests/old_song_test.py <store>

From a host store (DINGHY_STORE) that holds the song MAKE A SOUND left in place 1 (version 7), copies are made with
that song open, its LEAD set to the flute: as it is (version 7), as version 6, as version 5 (six tracks, BELL with notes in it, which
are dropped), as version 3 (its first four tracks, the flute's wave and slide written out) and as version 2 (version 3
cut short). tests/scripts/oldsong.txt runs on each; the screens and the sound must be the same, dot for dot and sample
for sample. (Were one not read, a new song would be open and LEAD would be the beep.) The song's PAD is empty and as a
new song has it, and its patterns a bar each: so the older versions hold all of it.
And that song as it was left, its LEAD on MY 1 (40), as it is, as version 6 (MY 1: 23) and as version 4 (six tracks,
MY 1: 22), the same way."""
import shutil, subprocess, sys, os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTOR_MAX, SLOT_MAX, NBLOB = 4084, 16372, 8
SET0 = 0
SLOT0 = (SECTOR_MAX + 4) * (1 + NBLOB)
V7, V6, V5, V4, V3, V2 = 0x54570007, 0x54570006, 0x54570005, 0x54570004, 0x54570003, 0x54570002
NPAT, MAXN, CHAIN = 8, 64, 16
LEAD, FLUTE, SOFT = 2, 1, 3
MY0 = 40                                            # where MY 1..8 are in song.snd, from version 7


def layout(ntrk, bars):
    """song_t's offsets for ntrk tracks (bars: version 4's bars[NPAT] after the chain)"""
    o = {"snd": 6, "lvl": 6 + ntrk, "oct": 6 + 2 * ntrk, "scale": 6 + 3 * ntrk, "shp": 8 + 3 * ntrk}
    o["chain"] = o["shp"] + 4 * ntrk
    o["bars"] = o["chain"] + CHAIN
    o["pats"] = o["bars"] + (NPAT if bars else 0)
    o["pat"] = ntrk + ntrk * MAXN * 4
    o["wav"] = o["pats"] + NPAT * o["pat"]
    o["sld"] = o["wav"] + ntrk
    o["size"] = (o["sld"] + ntrk + 3) // 4 * 4
    return o


L6, L4, L3 = layout(5, True), layout(6, True), layout(4, False)
SIZE6, SIZE4, SIZE3, SIZE2 = L6["size"], L4["size"], L3["size"], L3["wav"]
BELL_SND, BELL_LVL, BELL_OCT = 3, 4, 1


def to_six(s6, ver, bell_notes=()):
    """version 6 -> version 5 or 4 (six tracks): BELL as a new song had it, with these notes in pattern A"""
    s4 = bytearray(SIZE4)
    s4[0:4] = ver.to_bytes(4, "little")
    s4[4:6] = s6[4:6]
    for k, extra in (("snd", BELL_SND), ("lvl", BELL_LVL), ("oct", BELL_OCT), ("wav", 0), ("sld", 0)):
        s4[L4[k]:L4[k] + 5] = s6[L6[k]:L6[k] + 5]
        s4[L4[k] + 5] = extra & 0xFF
    s4[L4["scale"]:L4["scale"] + 2] = s6[L6["scale"]:L6["scale"] + 2]
    s4[L4["shp"]:L4["shp"] + 20] = s6[L6["shp"]:L6["shp"] + 20]
    s4[L4["shp"] + 20:L4["shp"] + 24] = bytes([2, 4, 4, 0])
    s4[L4["chain"]:L4["chain"] + CHAIN] = s6[L6["chain"]:L6["chain"] + CHAIN]
    s4[L4["bars"]:L4["bars"] + NPAT] = s6[L6["bars"]:L6["bars"] + NPAT]
    for p in range(NPAT):
        a6, a4 = L6["pats"] + p * L6["pat"], L4["pats"] + p * L4["pat"]
        s4[a4:a4 + 5] = s6[a6:a6 + 5]
        for t in range(5):
            s4[a4 + 6 + t * MAXN * 4: a4 + 6 + (t + 1) * MAXN * 4] = s6[a6 + 5 + t * MAXN * 4: a6 + 5 + (t + 1) * MAXN * 4]
        if p == 0 and bell_notes:
            s4[a4 + 5] = len(bell_notes)
            for i, (st, ln, n) in enumerate(bell_notes):
                o = a4 + 6 + 5 * MAXN * 4 + i * 4
                s4[o:o + 4] = bytes([st, ln, n, 0])
    return s4


def to_v3(s4):
    """version 4 -> version 3: the first four tracks of everything"""
    s3 = bytearray(SIZE3)
    s3[0:4] = V3.to_bytes(4, "little")
    s3[4:6] = s4[4:6]
    for k in ("snd", "lvl", "oct", "wav", "sld"):
        s3[L3[k]:L3[k] + 4] = s4[L4[k]:L4[k] + 4]
    s3[L3["scale"]:L3["scale"] + 2] = s4[L4["scale"]:L4["scale"] + 2]
    s3[L3["shp"]:L3["shp"] + 16] = s4[L4["shp"]:L4["shp"] + 16]
    s3[L3["chain"]:L3["chain"] + CHAIN] = s4[L4["chain"]:L4["chain"] + CHAIN]
    for p in range(NPAT):
        a4, a3 = L4["pats"] + p * L4["pat"], L3["pats"] + p * L3["pat"]
        assert s4[L4["bars"] + p] == 1 and s4[a4 + 4] == 0 and s4[a4 + 5] == 0, "a bar a pattern, PAD and BELL empty"
        s3[a3:a3 + 4] = s4[a4:a4 + 4]
        for t in range(4):
            s3[a3 + 4 + t * MAXN * 4: a3 + 4 + (t + 1) * MAXN * 4] = s4[a4 + 6 + t * MAXN * 4: a4 + 6 + (t + 1) * MAXN * 4]
    return s3


def le(b, o):
    return int.from_bytes(b[o:o + 4], "little")


def main():
    src = bytearray(Path(sys.argv[1]).read_bytes())
    slot = SLOT0                                    # place 1: the song MAKE A SOUND was made in
    assert src[slot] and (src[slot + 1] | src[slot + 2] << 8 | src[slot + 3] << 16) == SIZE6, "a version 7 song in place 1"
    song = bytearray(src[slot + 4: slot + 4 + SIZE6])
    assert le(song, 0) == V7
    mine = bytearray(song)                          # (its LEAD on MY 1, as MAKE A SOUND left it)
    assert mine[L6["snd"] + LEAD] == MY0, "LEAD on MY 1 (%d)" % MY0
    mine6 = bytearray(mine); mine6[0:4] = V6.to_bytes(4, "little"); mine6[L6["snd"] + LEAD] = 23   # (MY 1 was 23)
    mine4 = to_six(mine, V4); mine4[L4["snd"] + LEAD] = 22   # (six tracks; MY 1 was 22)
    song[L6["snd"] + LEAD], song[L6["wav"] + LEAD], song[L6["sld"] + LEAD] = FLUTE, SOFT, 0
    src[SET0 + 4 + 4] = 0                           # (settings: the open song is the first)
    v6 = bytearray(song); v6[0:4] = V6.to_bytes(4, "little")
    v5 = to_six(song, V5, [(0, 4, 84), (8, 4, 88)])  # (BELL with two notes: gone once read)
    v3 = to_v3(to_six(song, V5))
    v2 = bytearray(v3[:SIZE2]); v2[0:4] = V2.to_bytes(4, "little")
    out = {}
    for name, d in (("v7", song), ("v6", v6), ("v5", v5), ("v3", v3), ("v2", v2), ("my7", mine), ("my6", mine6), ("my4", mine4)):
        st = bytearray(src)
        st[slot + 1: slot + 4] = len(d).to_bytes(3, "little")
        st[slot + 4: slot + 4 + SIZE4] = bytes(SIZE4)   # (the biggest)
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
    ok = True
    for old, new in (("v6", "v7"), ("v5", "v7"), ("v3", "v7"), ("v2", "v7"), ("my6", "my7"), ("my4", "my7")):
        same_screens = out[old][0] == out[new][0] and len(out[new][0]) > 0
        same_sound = out[old][1] == out[new][1]
        ok = ok and same_screens and same_sound
        print("  %s  the screens of a %s song are those of the same song as version 7 (%d)" % ("ok " if same_screens else "NOT", old, len(out[new][0])))
        print("  %s  and so is its sound (%d bytes)" % ("ok " if same_sound else "NOT", len(out[new][1])))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
