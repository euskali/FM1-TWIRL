#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""Twirl's look: the firmware's screens against the design's, dot for dot.

tests/run_host.sh tests/scripts/look.txt leaves the firmware's screens in build/host (twice the size); design/screens
holds what each must be, drawn by the prototype (tools/proto_shots.py), which draws as the design system's own
renderer does. A dot is compared as the panel stores it (RGB565). The shots, and a picture of what differs, are kept
in build/host/look for a look.

    python3 tests/look_test.py            after tests/scripts/look.txt: the screens that stand still
    python3 tests/look_test.py lesson     after tests/scripts/lesson.txt: the first lesson, gone through step by step
    python3 tests/look_test.py beat       ... beat.txt, songl.txt, soundl.txt, recl, mine, bassl, tunel: the other lessons; songs.txt: more
                                          than one song; rec.txt: the count-in; new.txt: back to new
"""
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHOTS = {            # tests/scripts/<name>.txt: the time of a shot -> the screen it must be
    "look": {200: "boot", 1800: "tracks", 2200: "notes-pitched", 2700: "notes-drum", 3200: "empty", 3600: "song",
             3900: "toast", 5400: "lessons", 5800: "sound"},
    # FIRST STEPS, gone through: what it asks first; after PLAY, PLAY and SELECT; in the editor; after a note, SELECT
    # and FX; on the song; and when it is over, the song as ever
    "lesson": {500: "lesson-1", 1600: "lesson-4", 1900: "lesson-5", 4000: "lesson-8", 4400: "lesson-10", 6100: "song"},
    # MAKE A BEAT: the lessons with it under the cursor; started, in an empty pattern; the drums open; the kicks in;
    # the snares in; the hats in; over; the lessons again, with DONE on it
    "beat": {1900: "lessons-2", 2200: "beat-1", 2500: "beat-2", 3800: "beat-3", 5900: "beat-4", 7300: "beat-5",
             9500: "beat-done", 9800: "lessons-beat"},
    # MAKE A SONG: started; after the song was heard, back on the tracks; the copy open; the song; on the +; the copy
    # added; over; the lessons again, with DONE on it
    "songl": {2000: "songl-1", 3100: "songl-5", 4600: "songl-7", 5200: "songl-9", 5500: "songl-10", 5800: "songl-11",
              8000: "songl-done", 8300: "lessons-songl"},
    # MAKE A SOUND: started; LEAD's sound open; the flute picked; its four knobs turned; over; the lessons, DONE on it
    "soundl": {2000: "soundl-1", 2300: "soundl-2", 2900: "soundl-4", 4800: "soundl-11", 6600: "soundl-done",
               6900: "lessons-soundl"},
    # the songs: the first day; the cursor on a free one; a new song; two songs, 3 open; 1 opened again; 3 erased;
    # 3 back; as it then stands; 3 copied to 4
    "songs": {1800: "songs", 2000: "songs-new", 2300: "song-new", 4100: "songs-two", 4500: "song-1",
              7000: "songs-erased", 8300: "songs-back", 9500: "songs-open-1", 9800: "songs-copied"},
    # RECORD A TUNE: started; REC on; counted in; a note recorded and stopped; over; the lessons, DONE on it
    "recl": {2000: "recl-1", 2300: "recl-2", 2700: "recl-count", 5600: "recl-5", 7900: "recl-done", 8200: "lessons-recl"},
    "take": {5600: "take-ask", 7200: "take-toss"},
    "scale": {1900: "scale-song", 3900: "scale-edit"},
    "swing": {1900: "swing-song"},
    "siren": {1900: "siren", 3400: "siren-quick"},
    "kit": {7400: "kit"},
    "grooves": {2100: "groove-rock", 3700: "groove-funk", 5300: "groove-undo"},
    # a lesson with no room in the song: the lessons, MAKE A BEAT under the cursor (ALGORITHM); started in a new song;
    # the songs: the demo kept in place 1, the new one open in place 2
    "fullbeat": {1900: "lessons-2", 2300: "fullbeat-1", 3500: "fullbeat-2"},
    "chords": {2500: "chord-1", 4200: "chord-2"},
    "stay": {2600: "stay-1", 4300: "stay-2"},
    # the count-in: REC on; its first beat; its third; the pattern on its third step, recording
    "rec": {1700: "rec-armed", 2100: "count-1", 3300: "count-3", 4575: "rec-step-3"},
    # switched off and on (the runs share what is saved): the lesson done is still done, the sound as it was left;
    # then the song that was open is open, the other beside it
    "keep": {1800: "lessons-soundl", 2200: "soundl-done"},
    "keep2": {1800: "songs-two"},
    # playing along: PLAY ALONG under the lessons; the tunes; TWINKLE counted in; two caught; three; the fourth missed;
    # stopped; YOUR SONG gone through, none caught
    # MY SONGS: started; the cursor on a free place; a note in the new song; the cursor back on the first; it open
    # again; the lessons, DONE on it
    "mine": {2000: "mine-1", 3300: "mine-3", 5200: "mine-5", 5500: "mine-7", 7000: "mine-8", 9000: "lessons-mine"},
    # BASS AND BEAT: started; the drums open; a beat in, the bass open with its boxes; the four notes; the lessons
    "bassl": {2000: "bassl-1", 3200: "bassl-2", 5600: "bassl-4", 6600: "bassl-8", 8800: "lessons-bassl"},
    # A TUNE ON TOP: started; the song's screen; HAPPY, LEAD to pick; four notes on LEAD; the lessons, DONE on it
    "tunel": {2000: "tunel-1", 3200: "tunel-2", 4600: "tunel-4", 5700: "tunel-6", 8300: "lessons-tunel"},
    # accents: a LOUD kick and a plain one on the drums; a LOUD C4 on LEAD
    "accent": {2900: "accent-drums", 5200: "accent-lead"},
    # a picture for each sound: UFO, BOT, SEAL on LEAD's sound screen; SEAL's wave changed: NEW, the engine's picture
    "sndpics": {1700: "sndpic-ufo", 1900: "sndpic-bot", 2100: "sndpic-seal", 2300: "sndpic-new"},
    # level 0, a mute: BASS MUTED; the tracks, BASS grey; a key on it: BASS IS MUTED
    "mute": {1900: "mute-toast", 3200: "mute", 3600: "mute-key"},
    # a picture for each song: a heart on song 1; a new song 3 with a cat; KNOB 1 on 1 while 3 is open
    "songpic": {3200: "songpic", 5200: "songpic-two", 5500: "songpic-warn"},
    "along": {1600: "lessons-along", 1900: "tunes", 2300: "along-count", 5700: "along-caught", 6900: "along-3",
              7400: "along-miss", 7700: "tunes-twinkle", 49000: "tunes-done"},
    # six tracks and long patterns: A two bars; PAD's second bar, a note put in; the tracks on that bar; playing it;
    # one bar and FX: two again
    "long": {2300: "long-song", 3100: "long-edit", 3400: "long-tracks", 6500: "long-playing", 9800: "long-song"},
    # back to new: ARP held through the opening screen
    "new": {1800: "like-new"},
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
    script = sys.argv[1] if len(sys.argv) > 1 else "look"
    shots = SHOTS[script]
    keep = ROOT / "build" / "host" / "look"
    keep.mkdir(parents=True, exist_ok=True)
    bad = 0
    for ms, name in shots.items():
        shot = ROOT / "build" / "host" / ("twirl-%d.png" % ms)
        want = ROOT / "design" / "screens" / (name + ".png")
        if not shot.exists():
            print("%-14s no shot at %d ms (%s)" % (name, ms, shot.name))
            bad += 1
            continue
        a, b = dots(shot, 2), dots(want, 1)
        n = sum(1 for p, q in zip(a, b) if p != q)
        Image.open(shot).save(keep / ("%s-%s.png" % (script, name)))
        if n:
            bad += 1
            diff = Image.new("RGB", (240, 240), (0, 0, 0))
            diff.putdata([(255, 0, 0) if p != q else (0, 0, 0) for p, q in zip(a, b)])
            diff.resize((480, 480), Image.NEAREST).save(keep / ("%s-%s-differs.png" % (script, name)))
            ys = [i // 240 for i, (p, q) in enumerate(zip(a, b)) if p != q]
            xs = [i % 240 for i, (p, q) in enumerate(zip(a, b)) if p != q]
            print("%-14s %5d dots differ, within x %d..%d, y %d..%d" % (name, n, min(xs), max(xs), min(ys), max(ys)))
        else:
            print("%-14s as designed" % name)
    if bad:
        raise SystemExit("%d of %d screens are not as designed (build/host/look)" % (bad, len(shots)))


if __name__ == "__main__":
    main()
