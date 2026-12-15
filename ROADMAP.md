# Twirl: roadmap

What comes next, in the order it should happen. Each step ends with something that can be checked. Sizes are rough:
S is an evening, M a few, L a week or more.

Last updated 2026-12-14 (the first hardware run and the voice test done; swing).

## Where Twirl stands

- The tracker runs: five tracks (long patterns of up to four bars as an option), eight patterns, a song of 16 bars, step entry, recording, undo, saving, a drum
  kit and twenty sounds, each track's shaped with four knobs (ENV).
- Eight lessons: FIRST STEPS (the controls; by itself until it has been finished once), MAKE A BEAT, MAKE A SONG,
  MAKE A SOUND, RECORD A TUNE, MY SONGS, BASS AND BEAT and A TUNE ON TOP. GLO shows them.
- Eight songs, picked from a screen of tiles (LFO); a new one in any free place; erase, and a way back.
- A count-in and a click for recording.
- Twirl for MustacheOS (`android/`): the songs backed up to an Android player, played there by the firmware itself,
  saved for Spotify, put back on the FM-1.
- Back to new: ARP held while switching on.
- It wears its own look, from its design system, and the tests hold the firmware's still screens to that design
  dot for dot.
- It runs on a real FM-1 (Eric's, the newer flash chip, from the official V15) since 2026-12-06, released as 0.1 on
  the Firmware Hub; the voice test on that unit set how many voices the tracks share (2026-12-14).

## 1. First run on an FM-1 (done 2026-12-06)

The aim: Twirl boots, plays and saves on a real unit, and comes off again.

- [x] Note which FM-1 it is (Eric's: the newer flash chip, from the official V15): the newer units (an M-VAVE logo under the display) have the other flash chip and
      screen. The base handles both; this is where that is proved for Twirl. (S)
- [x] Have the way back ready first: the [Firmware Hub](https://thefirmwarehub.com)'s return to the official
      firmware, and the USB rescue (hold OCT- while switching on). (S)
- [x] Boot the development package in an FM-1 emulator before the hardware, if one runs it (skipped: the hardware
      came first). The hub's knowledge
      base names one that takes a `.fwsc`. (S)
- [x] Install the development package (2026-12-06: it works as expected; the keys are very soft and count only
      when pressed all the way down) (`twirl-fwsc` from a workflow run; over USB with
      `python3 tools/fm1_install.py twirl.fwsc`, which needs `mido` and `python-rtmidi`) and go through the
      screens. Look for:
      the opening screen and colours right way up and the right colours; every key, button and knob doing what the
      screen says, the knobs turning the right way. (S)
- [x] **Sound** (the voice test, 2026-12-14): ten PIPES 1.09 ms of a block of 5.80, with the drums 1.25 ms, ten BEES
      0.38, SEAL 0.34, SAX 0.38, against a line of 2.9 ms. So the tracks now share 16 voices (`NV_USE`, about 1.9 ms
      of PIPES with the drums). Ten voices and the drums at once without crackle or dropouts. If the audio interrupt runs out of
      time, fewer voices or cheaper ones. Try it with PIPES, the dearest sound: ten keys held, then PLAY. On a
      computer that case counts 770 instructions a sample, where the base says about 1000 to 1500 fit (below), so
      it should; the FM-1 has the last word. (S to M)
      **The voice test** does it with numbers: FX held while switching on, then KNOB 1 for how many voices (up to
      24), KNOB 2 for the sound, PLAY for the drums on top. Find, for the dearest sound with the drums, the most
      voices whose WORST stays under 50 and BROKE UP at 0; that is how many the tracks can share (`NV_USE`).
- [ ] **Screen speed:** a view is drawn whole and sent on every step. At 200 BPM that is a full screen every 75 ms.
      If it lags or the keys feel slow, redraw only what moved: the playhead's column, the lane that changed. (M)
- [ ] Saving: make a song, switch off, switch on. Then the same after an install of another firmware and back. (S)
- [ ] MIDI in plays the selected track; the MIDI clock runs the transport. (S)
- [ ] The lessons' lights: the button a step asks for blinks, the keys it asks for glow. And back to new: ARP held
      while switching on shows LIKE NEW. Neither can be seen on a computer. (S)

Done when: a pattern can be made, played, saved and found again after a power cycle, on the unit it is meant for.
Done on 2026-12-06 as far as anyone has looked; the open boxes above are still worth a look on the unit.

## 2. Sounds worth playing

Nobody has listened to Twirl's sounds yet. The numbers are right, and the tests measure them
(`tests/sound_test.py`); the ears have not been asked.

- [ ] Listen to `sounds.wav` (every sound in turn, the firmware's own; in a workflow run's `twirl-host` artifact)
      and say which of the twenty earn their names, which need another, and which should go. A sound is one line
      of a table. (S)
- [ ] Listen to the twenty sounds and the kit on the FM-1's own output and tune them: levels between tracks and
      between sounds, the kick's weight, the hats' length, the bell's ring. (M)
- [x] A count-in and a click for recording, so the first note has something to land on.
- [ ] Listen to the click: its pitch, its level against the tracks, and whether it should stop once there are
      drums to play to. (S)
- [x] The level knob in more useful steps (2.5 dB each, so 1 is still clearly heard), and level 0 a true mute:
      BASS MUTED, its colour bar grey, and its keys silent (BASS IS MUTED; the notes still go in).

Done when: the demo song sounds like something one would want to add to.

## 3. More than one song

- [x] Seven more songs in the slots that were already there, chosen from a grid of tiles (LFO). A song is told by
      its number and by its bars drawn small in their patterns' colours.
- [x] Back to new: the demo song again, alone, and the first lesson starting by itself again (ARP held while
      switching on).
- [x] A new, empty song: any free place. Erasing a song (ARP held), and FX to bring it back.
- [ ] On an FM-1: open, erase and bring back songs and listen for how long the sound stops (a song is four sectors
      of flash, some 0.2 s to write); switch off and on and find the open song open. (S)
- [x] A song's own picture, picked with KNOB 1 on the songs' screen (Eric chose a picture over a colour). (2026-12-15)
- [x] Copy a song into a free place, to try something on a copy: SEL on the songs' screen.
- [x] The songs off the FM-1: Twirl for MustacheOS (`android/`) uses the kit's backup over USB MIDI.
- [ ] On a real FM-1 and the G7: plug in, back up, erase a song, put it back; does the G7's USB-C work as a host,
      does it have Android's MIDI service, does the lock let the app open by itself. (S)
- [ ] Bring a backup file to the app another way (a tablet makes it, the player takes it), if the G7 cannot be a
      USB host. (S)
- [x] A backup page for a computer, in Chrome or Edge (Web MIDI): `web/backup.html`, one file to open; backs up and
      puts back the same `.twirl` file as the app. Not yet tried on a real FM-1.

## 4. More to play with

Roughly in order of how much they add for how much they cost.

- [x] More lessons, chosen from a list: MAKE A BEAT and MAKE A SONG.
- [x] A lesson on recording: RECORD A TUNE.
- [x] More lessons still: MY SONGS (the songs' screen: a new song, then back to the old one), BASS AND BEAT (a
      ready-made beat, then a bass note on each beat into boxes) and A TUNE ON TOP (HAPPY notes, then a tune on LEAD).
      The lessons' screen has narrower rows so all eight and PLAY ALONG fit; eight is as many as the saved bits hold.
- [x] **Shaping sounds, and a lesson on it.** ENV opens a track's sound; the four knobs are how fast a note
      starts, how long it rings, how bright it is, how much it wobbles; MAKE A SOUND teaches them one at a time.
      Done ahead of step 1, so it has the same standing as the rest of the sound: measured, not heard.
- [x] More sounds: twenty, from the five engines turned and shaped, with the design's sound icons on the sound's
      screen.
- [x] A picture for each sound: nineteen new 24 x 24 icons in the design file, so each of the 24 presets has its own
      on the sound's screen (NEW and MY sounds keep their engine's).
- [x] Sounds whose pitch slides into the note: ZAP, JUMP, BOMB, SLIDE.
- [x] A siren, or anything whose pitch keeps moving: WOBBLE at a slower rate, as one more thing a sound's line
      can say: the slide says it, LFO on the sound's screen turns it on, and SIREN is a sound with it. (2026-12-14)
- [x] A bigger kit: high and low tom, crash and ride; the drum editor shows ten rows of 16 with the small pictures,
      and a beat, FILL, uses them. (2026-12-14)
- [x] Louder notes (an accent): a key held on for half a second in the editor makes its note LOUD, half as loud
      again, marked with a stroke. (Softer notes, and velocity from a keyboard that has it, are still to come.)
- [x] Swing: KNOB 3 on the song's screen, SWING 1 to 3; the second eighth of each beat comes late (58, 67 or 75 %),
      the sixteenths either side of it half as much, so eighths swing and sixteenths stay in order. The song's
      screen says SWING 2 under the tempo. (2026-12-14)
- [x] Long patterns: 1, 2 or 4 bars, an advanced option (OCT- and OCT+ together); five tracks (PAD; a sixth, BELL, taken out again 2026-12-14 as six looked squished).
      (2026-12-06)
- [ ] **Fuller FM voices.** Five of the twenty sounds are two sines, one bending the other. The FM-1 is an FM
      synth with more of them a voice; a fuller voice with a few named sounds, not an editor, if the chip has the
      time for it. (L)
- [x] A job for LFO: on the sound's screen it is the siren (above); elsewhere it opens the songs. (2026-12-14)

## 5. A release, and the Firmware Hub

The hub lists open-source music firmwares for the FM-1 and installs them from the browser. What it asks for, and
where Twirl stands (checked against the hub's knowledge base and submission page on 2026-12-03):

| The hub asks | Twirl |
| --- | --- |
| The source public, under an open licence | GPL-3.0-only. **The repository is still private.** |
| A GitHub release with the `.fwsc` attached | Not yet: no tag has been pushed. `hub-release.yml` publishes one on a tag `vX.Y`, always named `twirl.fwsc` (the hub: same asset name, so Install updates it). |
| An update loader in the package | Yes, the base's. |
| An identity starting `FM-1_` that no other firmware uses | `FM-1_928N` (0.1: `FM-1_9281`). Not in the hub's catalogue on 2026-12-06 (Monohull is `FM-1_928`: a different number; the catalogue already has such pairs, e.g. `FM-1_910` and `FM-1_91061`). |
| Both flash chips accepted, in the app and the loader | Yes, the base's (0x856014 and 0xB36014). |
| `fmhub.json` in the root of the default branch | Ready ([fmhub.json](fmhub.json)): card text (284 of 300 characters), `author`, `sounds: own`; `verify` is added after the hub's e-mail. |
| A square picture, 240 to 1024, under 300 KB | [docs/card.png](docs/card.png) (960 x 960, 8 KB). |
| Sounds you may share | `sounds: own`: every sound is made by code, there are no samples. |
| The README says what happens to saved work | Yes ("Your saved work"). |
| **Tested on a real FM-1 with the release file** | Dev builds run on Eric's FM-1 (new flash chip, from V15) on 2026-12-06; the hub's list below still to do with the release file. |

The hub's own test list, to be done with the exact release file:

- [ ] Install from the official V15, and from another custom firmware. Both end with Twirl running, and the hub
      names it after Connect.
- [ ] Leave: with Twirl running, install another package. Twirl must start that package's update loader.
- [ ] USB: the FM-1 shows as a MIDI device, answers with Twirl's identity, under a port name the hub knows
      ("FM-1", or tell the hub the name).
- [ ] Pull the cable during "Writing", plug in again, press Install: the update goes on. **2026-12-06: it did not
      resume (started over, then worked).** Twirl's identity has four
      digits where the base's has three; if the hub cannot pick the update up again, ask the hub for a free
      three-digit one.

Then:

- [x] What the name and the mark may be used for by others: in LICENSING.md (a changed version takes its own name
      and mark).
- [x] Make the repository public. (2026-12-06)
- [x] Releases through the hub's shared workflow (`zvenson/fm1-build@v1`, `hub-release.yml`), for the hub's
      "Built from source on GitHub" key.
- [x] Tag `v0.1` (2026-12-06): released `twirl.fwsc`, attested by `zvenson/fm1-build@v1`.
- [x] Tag `v0.2` (2026-12-15): five tracks, the bigger kit, new sounds, swing, accents, song pictures, eight lessons.
- [x] Send the form at thefirmwarehub.com/submit (2026-12-06); `verify` (hub-f7a4a211) in `fmhub.json`. Eric still
      opens the confirmation link in the hub's e-mail: the check starts only then.
- [ ] Nice to have on the card: the quick-reference card as `cheat`, the prototype hosted somewhere public as
      `play`, a one-minute video. (S each)

## Room to grow

Twirl is small for the FM-1 (numbers from the build of 2026-12-03):

| | Used | Of | Free |
| --- | --- | --- | --- |
| Program (code, letters, pictures) | 86 KB | 568 KB | 85 % |
| Memory while it runs | 51 KB | 96 KB | nearly half |
| The pool (big buffers; the screen's canvas is in it) | 121 KB | 336 KB | nearly two thirds |
| Songs | up to 8, one a slot (a song is 8 KB) | 8 slots of 16 KB | half of each slot |
| Other saved data | none | 4 KB of settings, 8 blobs of 4 KB | all |

There are no samples: every sound is worked out as it plays, which is why it is small. The first three lessons cost
about three kilobytes together; shaping sounds, its screen, its lesson and the eleven new sounds another 2.3;
eight songs, their screen and the count-in 2.9, and a second song in memory (to look into the slots, and to hold
the one erased last) 8 of the pool; a fifth lesson, four sounds that slide and copying a song 0.8. What is scarce is not space but time: the sound has to be worked out within 2.9 ms, 172 times a second,
and the chip has no floating point.

What the sound costs, counted on a computer in the workflow (`tests/perf_count.py`; a computer's instructions,
not the FM-1's, but the base's yardstick is in the same: engines of about 1000 to 1500 a sample fit its audio
interrupt):

| Ten voices of | Instructions a sample, the whole program | Of that, the voices |
| --- | --- | --- |
| PIPES (two sines a voice: the dearest) | 770 | 640 |
| BEES (two saws and two filters a voice) | 410 | 280 |
| nothing | 130 | |

The drums on top of ten voices are not counted yet.

## Keeping things in step

- The look has one source, `design/twirl-lcd.json`. A change there goes through `tools/design_gen.py` and
  `tools/proto_shots.py`, and the tests say whether the firmware followed ([design/README.md](design/README.md)).
- The prototype and the firmware should behave alike. A new feature is tried in the prototype first.
- The base moves on: `git fetch https://github.com/zvenson/dinghy` and merge, mostly for the platform's fixes.

## Known limits

- 64 notes a track in a pattern; undo goes back eight steps.
- Four drums on one step: the tracks screen shows three pictures and a dot.
- The sounds' names are from how they are built, not from how they sound: nobody has heard them yet.
