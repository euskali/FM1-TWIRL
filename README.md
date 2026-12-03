# Twirl

**A friendly music tracker for the M-VAVE FM-1 pocket synth.**

Twirl turns the FM-1 into a four-track song maker that a child can read. Tracks run left to right as coloured
lanes, notes are blocks you drop in with the keys, and patterns chain into a song.

> **Status: setting up. There is nothing to install yet.**
> What this repository builds today is still the base's sine-wave demo under Twirl's name and identity, so that the
> build, the tests and the update path are in place first. The tracker itself exists as a playable browser
> prototype ([prototype/index.html](prototype/index.html)) and is being ported to the firmware.

Twirl is an unofficial firmware. It is not made or endorsed by M-VAVE.

## What it will do

- **Four tracks:** drums, bass, lead and keys. The three pitched tracks play chords.
- **Tracks view:** time runs left to right over 16 steps, one lane per track. Pitched lanes draw notes as bars
  placed by relative pitch; the drum lane draws hits by drum, low drums at the bottom.
- **Note editor:** the selected track as piano-roll blocks. A key drops a note at the cursor, and the cursor moves on
  when the keys are let go, so a chord lands on one step. On the drum track the rows are the six drums.
- **Song:** eight patterns, A to H, chained into a song of up to 16 bars.
- **Simple sounds first:** a few synth voices and a drum kit. FM comes once the tracker works.

| Control | Does |
| --- | --- |
| HOME / EDIT / SEQ | Tracks view / note editor / song |
| PLAY | Loops the pattern; from the song view, plays the chain |
| REC | While playing, the keys record into the pattern |
| ARP | Erases at the cursor; held, clears the track |
| SEL | Copies the pattern into the next empty one |
| FX | Undo |
| SELECT / ALGORITHM / PRESETS | Move the cursor / change track / change pattern |
| KNOB 1 to 4 | Note length, tempo, sound, track level |

The full design is in [docs/TWIRL-DESIGN.md](docs/TWIRL-DESIGN.md).

## Try the prototype

Open [prototype/index.html](prototype/index.html) in a browser. It draws the FM-1's 240 x 240 screen and uses only
controls the FM-1 has, so it is the specification for the port. Its sounds are browser stand-ins.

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
tests/run_host.sh                           # the app on your computer: build/host/twirl.wav and screen PNGs
./build.sh                                  # -> build/twirl.fwsc (fails on what would brick the FM-1)
tests/run_tests.sh                          # the host tests (after a build of every board, as the workflow does)
```

GitHub builds and tests every push. A tag `vX.Y` also publishes the FM-1 package as a release, with a build
attestation ([.github/workflows/release.yml](.github/workflows/release.yml)).

Installing firmware is at your own risk. Hold **OCT-** while switching the FM-1 on for the USB rescue (no sound,
only the updater), and the [FM-1 Firmware Hub](https://thefirmwarehub.com) takes it back to another firmware or to
the official one.

## What is where

```
firmware/src/twirl.c      <- the app. Today: the base's demo. The tracker goes here.
firmware/src/platform.c   <- the plumbing (boot, USB, MIDI, updates, audio, storage). Dinghy's; left as it is.
firmware/src/kit_*.h      <- clock sync, MIDI basics, mirror, backup (from OberVave, through Dinghy)
prototype/index.html      <- the playable browser prototype
docs/TWIRL-DESIGN.md      <- screens, controls, data model, the chip's budget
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
source. Details, credits and third-party parts are in [LICENSING.md](LICENSING.md).
