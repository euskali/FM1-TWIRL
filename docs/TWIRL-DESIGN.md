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
| GLO | The lessons; again: starts the one under the cursor; while one runs: ends it |
| ARP held while switching on | Back to new (below) |
| ENV, LFO | Not used yet |

- In the editor a key puts a note at the cursor, or takes it away if it is there. When all keys are let go the
  cursor moves on by the note length, so a chord lands on one step.
- On the drum track the white keys from F3 go through the six drums in turn.

## The lessons

Walks through Twirl for someone who has never seen it, and through making music with it. GLO shows the lessons (a
row each, the first one not yet done under the cursor; a lesson gone through has a green bar and DONE), GLO again
starts the one under the cursor, and GLO while one runs ends it for now. FIRST STEPS starts each time the FM-1 is
switched on until it has been gone through to its end once (that is saved with the song).

- A lesson is a row of steps, each one thing to do. The hint line says it, the button it names blinks (for the
  keys: all of them glow, or the white keys that play the drum it asks for), and a bar above the hint, a piece a
  step, shows how far along: green done, white now, grey to come.
- Nothing is locked. Every control works as ever; the lesson only watches for the thing it asked for, and moves on
  when it happens. Anything else she tries is hers to try.
- A step is done by something she does (PLAY pressed, a note put in), or by how things then stand (a kick on every
  beat), whichever way she got there.
- If she is on another screen than the step needs, the hint first says the way there (HOME GOES BACK, EDIT OPENS
  IT, SEQ SHOWS THE SONG); with another track open where the drums are meant, ALGORITHM TO DRUM.
- A lesson works on the real song. What she makes in it stays.

**FIRST STEPS**: what the controls are.

| | The hint | Done when |
| --- | --- | --- |
| 1 | PLAY STARTS IT | the music starts |
| 2 | PLAY STOPS IT | it stops |
| 3 | SELECT PICKS A TRACK | another lane is selected on the tracks screen |
| 4 | EDIT OPENS IT | EDIT is pressed |
| 5 | KEYS ADD NOTES (on the drums: KEYS ADD HITS) | a key has put a note at the cursor, or taken one away |
| 6 | SELECT MOVES ALONG | the cursor has moved |
| 7 | FX TAKES IT BACK | a change is undone |
| 8 | HOME GOES BACK | HOME is pressed |
| 9 | SEQ SHOWS THE SONG | SEQ is pressed |
| 10 | PLAY PLAYS THE SONG | the song starts from the song screen |

**MAKE A BEAT**: a drum beat from nothing. It starts in the first empty pattern, on the drums (with no empty
pattern left: NO EMPTY PATTERN, and it does not start).

| | The hint | Done when |
| --- | --- | --- |
| 1 | EDIT OPENS THE DRUMS | the drums are open in the editor |
| 2 | KICK ON 1 2 3 4 | there is a kick on each beat (steps 1, 5, 9, 13: the numbered ones) |
| 3 | SNARE ON 2 AND 4 | there is a snare on beats 2 and 4 |
| 4 | HAT IN BETWEEN | there are four closed hats, wherever |
| 5 | PLAY STARTS IT | the music starts |
| 6 | PLAY STOPS IT | it stops |

**MAKE A SONG**: a song is parts in a row, some the same, some changed. It needs an empty pattern for the copy and
room in the song for one more bar.

| | The hint | Done when |
| --- | --- | --- |
| 1 | SEQ SHOWS THE SONG | SEQ is pressed |
| 2 | PLAY PLAYS THE SONG | the song starts from the song screen |
| 3 | PLAY STOPS IT | it stops |
| 4 | HOME GOES BACK | HOME is pressed |
| 5 | SEL COPIES A PART | the pattern is copied into an empty one |
| 6 | EDIT OPENS THE COPY | the editor is open |
| 7 | KEYS CHANGE IT | a key has put a note in, or taken one away |
| 8 | SEQ SHOWS THE SONG | SEQ is pressed |
| 9 | SELECT GOES TO THE + | the song's cursor is on the + |
| 10 | PRESETS ADDS IT | a bar is added (the pattern on screen: the copy) |
| 11 | PLAY PLAYS THE SONG | the song starts from the song screen |

Each ends with WELL DONE. A lesson is a table in `twirl.c` (`L_FIRST`, `L_BEAT`, `L_SONG`) and the same in the
prototype; `tests/scripts/lesson.txt`, `beat.txt` and `songl.txt` go through them on the host and the tests compare
what the screen shows on the way.

Not there yet: a lesson on making sounds. Twirl has five ready sounds and nothing to shape them with, so there is
nothing to teach yet ([../ROADMAP.md](../ROADMAP.md)).

## Back to new

ARP held down while the FM-1 is switched on, and kept down until the opening screen has gone: the demo song is back,
no lesson counts as done, FIRST STEPS starts, and LIKE NEW says so. The song that was there is overwritten at the
next save. ARP has to be down within half a second of switching on, so it does not happen by a stray press later.
In the prototype the page's Back to new button does the same.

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
