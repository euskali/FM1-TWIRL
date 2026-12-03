# Twirl: design

What the tracker does. The firmware (`firmware/src/twirl.c`) was written from the browser prototype
([../prototype/index.html](../prototype/index.html)) and should behave as it does; where they differ, that is a bug
in one of them.

## Aims

- A child can read the screen and make a song without a manual.
- Colour and shape before text. No hex, no effect codes, no menus more than one press deep.
- Only the controls the FM-1 has. Nothing on the screen is tappable.

## Data

- 4 tracks: DRUM (percussion), BASS, LEAD, KEYS (pitched, several notes at once).
- 8 patterns, A to H, 16 steps each (one bar of sixteenths).
- A note: its step, its length in steps, its pitch (a MIDI number) or its drum. The kit, low to high: KICK, TOM,
  SNAR, CLAP, HAT, OPEN.
- A song: the tempo, a sound and a level for each track, and a chain of up to 16 pattern slots.
- Pitched sounds in the prototype: BEEP, FLUTE, BUZZ, BELL, BASS.

## Screens (240 x 240)

- **TRACKS** (HOME): the pattern's letter, the tempo, the play state; four lanes of 38 px, time left to right, a
  step is 12 px; the playhead; the song as a strip of letters. The selected lane is outlined.
  - A pitched lane places each note by its pitch relative to the lane's lowest and highest note.
  - The drum lane draws each hit as a small picture of its drum (11 x 11 dots), in three bands: kick and tom low,
    snare and clap in the middle, the hats high. Two drums of one band on the same step: the second takes the next
    free band.
- **NOTES** (EDIT): the selected track as piano-roll blocks. Pitched: 12 semitone rows of 14 px with a small
  keyboard down the left edge, and the note's name large at the top right. Drums: six rows, each named by its
  drum's picture (the same 11 x 11 dots at twice the size), the hits drawn as the small one. No drum is named by a
  word anywhere. A column cursor shows
  the step. The window fits itself to the pattern's notes and follows the last key played.
- **SONG** (SEQ): a 4 x 4 grid of pattern blocks, with a + slot after the last bar.

Text is on a fixed grid: 8 x 16 for most of it, 16 x 32 capitals for the large letters, and digits of 3 x 5 dots
(drawn at one or two pixels a dot) for the smallest labels.

## Controls

| Control | Does |
| --- | --- |
| HOME / EDIT / SEQ | Tracks view / note editor / song |
| PLAY | Loops the current pattern; from the song view, plays the chain from the cursor |
| REC | While playing, the keys record at the playhead (to the nearest step, the length from how long a key is held) |
| ARP | Erases at the cursor; held for 0.7 s, clears the track in this pattern; in the song, cuts the slot |
| SEL | Copies the pattern into the next empty pattern and goes there |
| FX | Undo |
| SAVE | Saves |
| OCT- / OCT+ | The octave of the selected pitched track |
| SELECT | Moves: the lane (tracks), the step (editor), the slot (song) |
| ALGORITHM | Changes the track |
| PRESETS | Changes the pattern; in the song, changes or adds the slot |
| KNOB 1 to 4 | Note length (1, 2, 4, 8, 16 steps), tempo, sound, track level |
| ENV, LFO, GLO | Not used yet |

- In the editor a key puts a note at the cursor, or takes it away if it is there. When all keys are let go the
  cursor moves on by the note length, so a chord lands on one step.
- On the drum track the white keys from F3 go through the six drums in turn.

## The chip's budget

From Dinghy's [API.md](API.md) and [RULES.md](RULES.md):

- Integers only: no float or double, no 64-bit division.
- The audio callback fills 256 stereo frames at 44.1 kHz every 5.8 ms; stay under half of that.
- Memory: 568 KB of code, 96 KB of RAM, a pool of 336 KB, a stack of 24 KB.
- Storage: settings of 4 KB, 8 blobs of 4 KB, 8 slots of 16 KB. Save only while it is silent.
- `kit_clock.h` has the tempo, the transport and the MIDI clock.
- The screen draws filled rectangles, lines, pixels and 1-bit text. Draw only what changed.

## Not decided

- The look: colours, fonts, the logo and the drum pictures. Those in the firmware and the prototype are stand-ins
  (`DICON` in `twirl.c`, `ICON` in the prototype: eleven strings a picture, `#` a dot).
- What ENV, LFO and GLO do.
- How songs are named and chosen among the save slots.
