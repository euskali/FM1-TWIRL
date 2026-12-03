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
  SNARE, CLAP, HAT, OPEN.
- A song: the tempo, a sound and a level for each track, and a chain of up to 16 pattern slots.
- Pitched sounds in the prototype: BEEP, FLUTE, BUZZ, BELL, BASS.

## Screens (240 x 240)

The look is the Twirl design system's ([../design/README.md](../design/README.md)): 16 colours, three bitmap faces,
icons and the mark, drawn with filled rectangles and one-ink bitmaps only. A step is 11 dots wide from x = 64 on the
tracks and in the editor alike. The firmware's still screens are held to `design/screens`, dot for dot.

- **Opening**: the mark, TWIRL, the four tracks' pictures in their colours. It stays a moment, or until a control
  is touched.
- **TRACKS** (HOME): the pattern's tile, the tempo, and a shape for the transport (a green triangle playing, a grey
  square stopped, a red disc when REC is on). Four lanes of 38 dots, each with its colour bar and its name; the
  selected lane has the white cursor round it. A green playhead crosses all four. The song runs along the bottom
  as small tiles, a green tick under the bar that plays.
  - A pitched lane places each note by its pitch between the lane's lowest and highest note.
  - The drum lane draws each hit as an 11 x 11 picture of its drum, in three bands: kick and tom low, snare and
    clap in the middle, the hats high. Two drums of one band on the same step: the second takes the next free
    band. A fourth drum on one step shows as a dot.
  - A track turned down to level 0 draws its notes in grey.
- **NOTES** (EDIT): the selected track as piano-roll blocks, the same step grid. Pitched: 12 semitone rows of 14
  dots with a small keyboard down the left edge, and the note's name large at the top right. Drums: six rows of 28,
  each named by its drum's 24 x 24 picture with the name small beside it; the drum at the cursor is shown again at
  the top right. The step cursor is a frame round the column with a foot as long as the note the next key adds.
  The window fits itself to the pattern's notes and follows the last key played.
- **SONG** (SEQ): a 4 x 4 grid of pattern tiles, each with its slot's number, and a + slot after the last bar. A
  green bar sits under the bar that plays.
- **The hint line** at the bottom names the control that matters now, as the panel prints it, and says what it
  does: EDIT OPENS LEAD, KEYS ADD NOTES, PRESETS ADDS A BAR.
- **A toast** says what just happened in a word or two on a solid tile, for about a second: green for done (SAVED),
  white for a value (TEMPO 104), amber for a warning (NO EMPTY PATTERN), red for erased (CLEARED LEAD).
- **Recording** (REC on while it plays): a red border round the screen, a red playhead, and the hint REC PLAY THE
  KEYS.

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
| GLO | The lesson: starts it from the beginning, or ends it |
| ENV, LFO | Not used yet |

- In the editor a key puts a note at the cursor, or takes it away if it is there. When all keys are let go the
  cursor moves on by the note length, so a chord lands on one step.
- On the drum track the white keys from F3 go through the six drums in turn.

## The lesson

A first walk through Twirl, for someone who has never seen it. It starts each time the FM-1 is switched on until
it has been gone through to its end once (that is saved with the song); GLO starts it again at any time, or ends
it for now.

- Ten steps, each one thing to do. The hint line says it, the button it names blinks (for the keys, all of them
  glow), and a bar of ten pieces above the hint shows how far along: green done, white now, grey to come.
- Nothing is locked. Every control works as ever; the lesson only watches for the thing it asked for, and moves on
  when it happens. Anything else she tries is hers to try.
- If she is on another screen than the step needs, the hint first says the way there (HOME GOES BACK, EDIT OPENS
  IT, SEQ SHOWS THE SONG).
- It works on the real song. What she adds during the lesson stays (the lesson has her take one note back with FX).

| | The hint | Done when |
| --- | --- | --- |
| 1 | PLAY STARTS IT | the music starts |
| 2 | PLAY STOPS IT | it stops |
| 3 | SELECT PICKS A TRACK | another lane is selected on the tracks screen |
| 4 | EDIT OPENS IT | the editor is open |
| 5 | KEYS ADD NOTES (on the drums: KEYS ADD HITS) | a key has put a note at the cursor, or taken one away |
| 6 | SELECT MOVES ALONG | the cursor has moved |
| 7 | FX TAKES IT BACK | a change is undone |
| 8 | HOME GOES BACK | HOME is pressed |
| 9 | SEQ SHOWS THE SONG | the song is open |
| 10 | PLAY PLAYS THE SONG | the song starts from the song screen: WELL DONE |

The steps are a table in `twirl.c` (`LESSON`) and in the prototype; `tests/scripts/lesson.txt` goes through all ten
on the host and the tests compare what the screen shows on the way.

## The chip's budget

From Dinghy's [API.md](API.md) and [RULES.md](RULES.md):

- Integers only: no float or double, no 64-bit division.
- The audio callback fills 256 stereo frames at 44.1 kHz every 5.8 ms; stay under half of that.
- Memory: 568 KB of code, 96 KB of RAM, a pool of 336 KB, a stack of 24 KB.
- Storage: settings of 4 KB, 8 blobs of 4 KB, 8 slots of 16 KB. Save only while it is silent.
- `kit_clock.h` has the tempo, the transport and the MIDI clock.
- The screen draws filled rectangles, lines, pixels and 1-bit text. Twirl draws a view whole into a 240 x 240
  canvas (113 KB of the pool) and sends it; whether that is quick enough on the chip is not yet known.

## Not decided

- What ENV and LFO do.
- How songs are named and chosen among the save slots.

What comes next is in [../ROADMAP.md](../ROADMAP.md).
