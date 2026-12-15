# Twirl

**A friendly music tracker for the M-VAVE FM-1 pocket synth.**

Twirl turns the FM-1 into a five-track song maker that a child can read. Tracks run left to right as coloured
lanes, notes are blocks you drop in with the keys, and patterns chain into a song.

> **Status: runs on a real FM-1.** Release 0.2 (2026-12-15) is on the [Firmware Hub](https://thefirmwarehub.com/firmware/twirl/),
> tried on an FM-1 with the newer flash chip, from the official V15. The tracker runs and wears its own look: the
> screens, note entry, recording with a count-in, eight songs, sounds to shape, a drum kit, lessons and a play-along
> game. The screens below are the firmware's own, from its host run on a computer. What comes next is in
> [ROADMAP.md](ROADMAP.md).

<p align="center">
<img src="docs/twirl-boot.png" width="240" alt="The opening screen: the Twirl mark, the name and the four tracks' pictures">
<img src="docs/twirl-tracks.png" width="240" alt="The tracks view while it plays: four lanes, time left to right, a green playhead">
<img src="docs/twirl-notes.png" width="240" alt="The note editor: piano-roll blocks beside a small keyboard">
<img src="docs/twirl-drums.png" width="240" alt="The drum editor: a row for each drum, named by its picture">
<img src="docs/twirl-song.png" width="240" alt="The song while it plays: pattern tiles in a row">
</p>

Twirl is an unofficial firmware. It is not made or endorsed by M-VAVE.

## What it does

- **Five tracks:** drums, bass, lead, keys and pad. The four pitched tracks play chords.
- **Long patterns (advanced):** OCT- and OCT+ together turn them on; then KNOB 1 on the song screen makes a pattern
  1, 2 or 4 bars. The screens show a bar at a time, with a mark under the pattern's tile for which bar.
- **Tracks view:** time runs left to right over 16 steps, one lane per track. Pitched lanes draw notes as bars
  placed by relative pitch; the drum lane draws each hit as a picture of its drum, low drums at the bottom.
- **Note editor:** the selected track as piano-roll blocks. A key drops a note at the cursor, and the cursor moves on
  when the keys are let go, so a chord lands on one step. Hold a key on for half a second and the note is LOUD (an
  accent: half as loud again, marked with a stroke). On the drum track the rows are the ten drums, each
  named by its picture.
- **Song:** eight patterns, A to H, chained into a song of up to 16 bars.
- **Twenty-five sounds and a ten-piece drum kit** (kick, three toms, snare, clap, two hats, crash, ride): BEEP, FLUTE, BUZZ, BELL, BASS, and seventeen more made from the same
  five (GAME, HONK, MOON, UFO, HORN, BEES, STAR, XYLO, HARP, PIPES, TUBA, and four whose pitch slides into the
  note: ZAP, JUMP, BOMB, SLIDE), plus SEAL (a ghostly sung "ah"), SAX (an e-sax) and BOT (a fuzzy synced-saw riff
  sound), SIREN (its pitch wailing up and down) and CLAV (a funky clavinet). No samples: each is worked out as it plays.
- **Sounds to shape:** ENV opens a track's sound, and the four knobs become START (how fast a note comes in),
  RING (how long it stays), BRIGHT (dull to sharp) and WOBBLE (how much the pitch moves), drawn as four columns
  that fill as a knob is turned. SELECT there picks the wave under it (seventeen: square, pulse, thin, soft, saw,
  saws, bell, glass, wood, pluck, organ, bass, vox, sync, mute, reed, aah, clav). Each track keeps its own.
- **Sounds of your own:** SAVE on the sound's screen keeps it as MY 1 to MY 8, for every song; PRESETS finds them
  after the twenty-three. ARP held there erases one.
- **Eight songs:** LFO shows them, a tile each with its number and its bars as coloured blocks. LFO again opens
  the one under the cursor; a + makes a new one. ARP held there erases a song; FX there brings it back.
- **A count-in:** PLAY with REC on counts a bar in first, with a click and the beat on the screen, and the click
  keeps the beat while it records.
- **Saves by itself** when nothing sounds, and with SAVE. FX takes back the last eight changes.
- **Says what to press:** one line at the bottom of every screen names the control that matters now. Colour means
  one thing each: white is the cursor, green is the music, red is recording.
- **Lessons built in:** FIRST STEPS walks a new player through ten things to try, from PLAY to a first note to the
  song. MAKE A BEAT builds a drum beat from nothing: kick, snare, hats, with a listen after each. MAKE A SONG shows what a song is made of:
  hear it, copy a part, change the copy, add it to the end. MAKE A SOUND goes through the four knobs of a sound,
  one at a time, with a key after each to hear it. RECORD A TUNE is REC, the count-in, the keys along with the
  music, keeping the take, and hearing it back. MY SONGS makes a new song and goes back to the old one. BASS AND BEAT
  puts in a ready-made beat and a bass note on every beat. A TUNE ON TOP picks HAPPY notes and adds a tune on LEAD. The line at the bottom says each step, its button
  blinks (or the keys that are meant glow), and a bar shows how far along she is. Nothing is locked while a lesson
  runs. FIRST STEPS starts with the FM-1 until it has been finished once; GLO shows all the lessons.
- **Play along:** the last row of the lessons' screen. Notes fall onto a keyboard drawn like the FM-1's own, and she
  plays each as it lands, in time with the music: her own song (its LEAD falls, the rest plays) or one of five old
  tunes (TWINKLE, ODE TO JOY, JINGLE BELLS, MARY'S LAMB, FRERE JACQUES) over a beat. The keys of the next notes glow.
  At the end: how many she caught, of how many, and a word for it.
- **Back to new:** hold ARP while switching on, through the opening screen. The demo song is back and the first
  lesson starts again. All the songs that were there are gone.

| Control | Does |
| --- | --- |
| HOME / EDIT / SEQ | Tracks view / note editor / song. EDIT again in the editor: the cursor stays put after a key, to try notes out (STAY) |
| PLAY | Loops the pattern; from the song view, plays the chain |
| OCT- and OCT+ together | Long patterns on or off; on, KNOB 1 on the song screen makes the pattern under the cursor 1, 2 or 4 bars |
| REC | While playing, the keys record into the pattern. PLAY with REC on: a bar is counted in first. When it stops, KEEP IT asks: SAVE keeps the take, FX throws all of it away |
| ARP | Erases at the cursor; held, clears the track |
| SEL | Copies the pattern into the next empty one. On the songs' screen: the song, into the next free place |
| FX | Undo |
| SELECT / ALGORITHM / PRESETS | Move the cursor / change track / change pattern |
| KNOB 1 to 4 | Note length, tempo, sound, track level (0 mutes the track; in the note editor, KNOB 4 picks chords: a key puts in a whole chord; on the drums it puts in a ready-made beat: ROCK, DISCO, FUNK, BOOM, ROBOT, MARCH; on the song screen it picks the song's scale: HAPPY, SAD or SPOOKY, and every key then plays a note in it; on the song screen KNOB 3 is the swing, SWING 1 to 3; on the songs' screen KNOB 1 gives the open song a picture: a star, a heart, a cat...) |
| ENV | The selected track's sound: KNOB 1 to 4 are START, RING, BRIGHT, WOBBLE; SELECT picks the wave; PRESETS picks another sound; LFO makes the wobble a slow, wide siren (and back); SAVE keeps it as MY 1 to 8 |
| LFO | The songs; again: opens the one under the cursor. There: ARP held erases a song, FX brings it back |
| GLO | The lessons; again: starts the one under the cursor; while one runs: ends it. Its last row, PLAY ALONG: the tunes, where PLAY starts the one under the cursor (KNOB 2: a tune's tempo) and GLO goes back |
| ARP held while switching on | Back to new |
| FX held while switching on | The voice test: how many voices the FM-1 plays at once before the sound breaks up (switch off to leave) |

The full design is in [docs/TWIRL-DESIGN.md](docs/TWIRL-DESIGN.md).

## Try the prototype

Open [prototype/index.html](prototype/index.html) in a browser. It draws the FM-1's 240 x 240 screen from the same
pictures and letters as the firmware and uses only controls the FM-1 has. The firmware was written from it, and it
is still the quickest place to try a change. Its sounds are the browser's, built from the same parts and numbers
as the firmware's, but not the firmware's: `sounds.wav` in a workflow run's `twirl-host` artifact is the firmware
itself playing all twenty-three.

## Your saved work

Twirl keeps up to eight songs, in its own place in the FM-1's flash, and saves the open one by itself. It cannot
read what another firmware saved, and that firmware cannot read Twirl's songs. All firmwares share the same flash,
so installing Twirl may overwrite another firmware's projects, and installing another firmware may overwrite
Twirl's songs. Back up with the firmware you are leaving before you switch. Back to new (ARP held while switching
on) erases all eight.

**Twirl for MustacheOS** ([android/](android/README.md)) backs the songs up to an Android player or tablet: plug
the FM-1 in with a USB-C cable and the app copies all eight over USB MIDI, plays them (the Twirl firmware itself makes
the sound, built for the player), saves them for Spotify, and can put a backup back on the FM-1. Not yet tried on
an FM-1.

**On a computer**, [web/backup.html](web/backup.html) does the backup in Chrome or Edge: download that one file, open
it, plug the FM-1 in by USB, FIND IT, then BACK UP (a `.twirl` file, the same as the app's) or pick a file and PUT IT
BACK. It talks to the FM-1 over Web MIDI and sends nothing anywhere else. Not yet tried on an FM-1.

## Build

You need Linux on x86-64 (or macOS / Windows with Docker or WSL), Python 3 with Pillow, the JieLi toolchain and
three files of the JieLi AC79 SDK:

```sh
pip3 install Pillow mido python-rtmidi
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
```

```sh
tests/run_host.sh tests/scripts/twirl.txt   # Twirl on your computer: build/host/twirl.wav and screen PNGs
tests/run_host.sh tests/scripts/sounds.txt  # every sound in turn, into build/host/twirl.wav
./build.sh                                  # -> build/twirl.fwsc (fails on what would brick the FM-1)
tests/run_tests.sh                          # the host tests (after a build of every board, as the workflow does)
python3 tools/fm1_install.py build/twirl.fwsc   # onto an FM-1 over USB; asks before it writes (--info: what runs there)
```

The host tests also hold the firmware's screens to the design, dot for dot (`tests/look_test.py` against
`design/screens`).

GitHub builds and tests every push ([.github/workflows/release.yml](.github/workflows/release.yml)). A tag `vX.Y`
publishes the FM-1 package as a release, built and attested by the Firmware Hub's shared workflow
([.github/workflows/hub-release.yml](.github/workflows/hub-release.yml)).

Installing firmware is at your own risk. Hold **OCT-** while switching the FM-1 on for the USB rescue (no sound,
only the updater), and the [FM-1 Firmware Hub](https://thefirmwarehub.com) takes it back to another firmware or to
the official one.

## What is where

```
firmware/src/twirl.c      <- Twirl: the song, the sound, the sequencer, the screens
firmware/src/twirl_art.h  <- its colours, letters, icons and mark as tables (written by tools/design_gen.py)
design/                   <- the look: the design system's hand-over file, what each screen must be, the font licences
firmware/src/platform.c   <- the plumbing (boot, USB, MIDI, updates, audio, storage). Dinghy's; left as it is.
firmware/src/kit_*.h      <- clock sync, MIDI basics, mirror, backup (from OberVave, through Dinghy)
prototype/index.html      <- the playable browser prototype
web/backup.html           <- the songs backed up from a computer, in Chrome (Web MIDI)
android/                  <- Twirl for MustacheOS: the songs on an Android player (backup, play, Spotify, restore)
docs/TWIRL-DESIGN.md      <- screens, controls, data model, the chip's budget
ROADMAP.md                <- what comes next
docs/                     <- the rest is Dinghy's own documentation: API.md, RULES.md, MAKE-IT-YOURS.md, SMK37.md.
                             Where it says dinghy.c, read twirl.c.
```

Twirl's package identity is `FM-1_928N` (N = the minor version, 0 for a development build). Its data in flash has
its own magic, so it never reads another firmware's settings as its own.

## Built on

Twirl stands on [Dinghy](https://github.com/zvenson/dinghy) by zvenson, the smallest firmware of the Felucca
family, and keeps its history: `git log` shows it, and `git fetch https://github.com/zvenson/dinghy` brings its
fixes. Dinghy is based on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments),
with its platform as [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it; the SMK-37 layer is by
M. Geisler (genkigenki); the loader's screen is after Skiff (illuminus5); the kit is from OberVave (zvenson).

## Licence

GPL-3.0-only, as Dinghy, Felucca and SLOOP: you may change and share it, and whoever gets the firmware gets its
source. A changed version goes out under its own name and its own mark: "Twirl" and the Twirl mark stand for this
project. Details, credits and third-party parts are in [LICENSING.md](LICENSING.md).
