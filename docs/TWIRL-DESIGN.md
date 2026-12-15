# Twirl: design

What the tracker does. The firmware (`firmware/src/twirl.c`) was written from the browser prototype
([../prototype/index.html](../prototype/index.html)) and should behave as it does; where they differ, that is a bug
in one of them.

## Aims

- A child can read the screen and make a song without a manual.
- Colour and shape before text. No hex, no effect codes, no menus more than one press deep.
- Only the controls the FM-1 has. Nothing on the screen is tappable.

## Data

- 5 tracks: DRUM (percussion), BASS, LEAD, KEYS, PAD (pitched, several notes at once). PAD (grape) starts as
  MOON an octave down, at level 4. (BELL, a sixth, came and went: see "Five tracks again".)
- 8 patterns, A to H, 16 steps a bar, one bar each; with long patterns on, 1, 2 or 4 bars each (`song.bars`).
- A note: its step, its length in steps, its pitch (a MIDI number) or its drum. The kit, as the song numbers it: KICK,
  TOM, SNARE, CLAP, HAT, OPEN, LO TOM, HI TOM, CRASH, RIDE (the last four: the bigger kit, 2026-12-14).
- A song: the tempo, a sound (its wave, slide and shape) and a level for each track, and a chain of up to 16
  pattern slots.
- Eight songs, one a slot of the FM-1's storage; one of them is open. Which one, and the lessons done, are kept
  apart from the songs (in the settings).
- Twenty-three pitched sounds on seventeen waves, and for each track four numbers from 0 to 8 that shape its sound (below).
  Up to eight sounds of one's own (MY 1 to 8), kept apart from the songs.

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
  - A track turned down to level 0 is muted: its notes and its colour bar in grey, toast BASS MUTED (for one).
    Level steps are 2.5 dB apart (`LVL_Q15`), 8 full; 0 leaves the track out of the music, and its keys sound
    nothing (toast BASS IS MUTED; in the editor the notes still go in). Playing along still hears its own track.
- **NOTES** (EDIT): the selected track as piano-roll blocks, the same step grid. Pitched: 12 semitone rows of 14
  dots with a small keyboard down the left edge, and the note's name large at the top right. Drums: ten rows of 16
  (the cymbals at the top, the toms by pitch, the kick at the bottom), each named by its drum's 11 x 11 picture with
  the name small beside it; the drum at the cursor is shown again at
  the top right. The step cursor is a frame round the column with a foot as long as the note the next key adds.
  The window fits itself to the pattern's notes and follows the last key played.
- **SONG** (SEQ): a 4 x 4 grid of pattern tiles, each with its slot's number, and a + slot after the last bar. A
  green bar sits under the bar that plays.
- **The hint line** at the bottom names the control that matters now, as the panel prints it, and says what it
  does: EDIT OPENS LEAD, KEYS ADD NOTES, PRESETS ADDS A BAR.
- **A toast** says what just happened in a word or two on a solid tile, for about a second: green for done (SAVED),
  white for a value (TEMPO 104), amber for a warning (NO EMPTY PATTERN), red for erased (CLEARED LEAD).
- **Recording** (REC on while it plays): a red border round the screen, a red playhead, and the hint REC PLAY THE
  KEYS. PLAY pressed with REC on counts a bar in first: a click on each of four beats (the first higher), the beat
  on a red tile over the middle, the hint REC GET READY; then the pattern starts. While it counts the keys only
  sound, but one played up to half a step before the first beat is recorded on it. The click goes on, a beat at a
  time, for as long as REC is on and it plays. Under a master's MIDI clock there is no count-in.
- **SONGS** (LFO): the eight songs as tiles of 56 x 86 in two rows of four (from x 2 and y 36, on a pitch of 60 by
  92). A song's tile has its number in the display face and, under it, its bars as blocks of 10 x 8 in their
  patterns' colours, four to a row: a song looks like what is in it. The open one has its number on a white block.
  A free place is an outline with its number small in the corner and a +. The hint line: LFO GOES BACK on the open
  one, LFO OPENS IT on another, LFO MAKES A NEW ONE on a free place.

## Controls

| Control | Does |
| --- | --- |
| HOME / EDIT / SEQ | Tracks view / note editor / song. EDIT from the song opens the bar under the cursor |
| PLAY | Loops the current pattern; from the song view, plays the chain from the cursor |
| REC | While playing, the keys record at the playhead (to the nearest step, the length from how long a key is held). PLAY with REC on: a bar is counted in first. When recording ends, KEEP IT asks about the take (below) |
| ARP | Erases at the cursor; held for 0.7 s, clears the track in this pattern; in the song, cuts the slot |
| SEL | Copies the pattern into the next empty pattern and goes there. On the songs' screen: copies the song under the cursor into the next free place (COPIED TO 4), the cursor with it |
| FX | Undo (with nothing to undo: NOTHING TO UNDO; a lesson that asks for FX still goes on) |
| SAVE | Saves. On the sound's screen: keeps the sound as MY 1 to 8 |
| OCT- / OCT+ | The octave of the selected pitched track |
| SELECT | Moves: the lane (tracks), the step (editor; it stops at 1 and 16), the slot (song), the lesson, the song (songs' screen) |
| ALGORITHM | Changes the track; up and down the lessons and the songs' screen; in the song, as PRESETS |
| PRESETS | Changes the pattern; in the song, changes or adds the slot; on the sound's screen, picks a sound; on the lessons' and songs' screens, nothing |
| KNOB 1 on the songs' screen | The open song's picture |
| KNOB 1 to 4 | Note length (1, 2, 4, 8, 16 steps), tempo, sound, track level. In the editor on a pitched track KNOB 4 is the chord instead, on the drums a ready-made beat (below); on the song's screen, the song's scale (below), and KNOB 3 its swing (below) |
| ENV | The selected track's sound, to shape (below); again: back to the tracks. On the drums: NOT FOR THE DRUMS |
| GLO | The lessons; again: starts the one under the cursor; while one runs: ends it |
| EDIT again | In the editor: the cursor stays put after a key (below); again: it moves on |
| ARP held while switching on | Back to new (below) |
| FX held while switching on | The voice test (below, The chip's budget); nothing is saved, switch off to leave |
| LFO | The songs; again: opens the one under the cursor (a free place: a new song), or goes back if it is the open one. There SELECT moves along, ALGORITHM up and down, ARP held erases the song under the cursor, FX brings the last one erased back |

- In the editor a key puts a note at the cursor, or takes it away if it is there. When all keys are let go the
  cursor moves on by the note length, so a chord lands on one step. At step 16 it stays: neither SELECT nor a note
  takes the cursor round to step 1.
- Accents: a key held on for 450 ms in the editor makes the notes it put in LOUD (toast LOUD). A LOUD note plays half
  as loud again (drums and pitched tracks alike) and has a stroke two dots wide cut into its first step. It is kept
  with the song in the note's spare byte (`X_LOUD`), so no new song version. The FM-1's keys have no velocity, hence
  the hold; pressing the key again takes the note away as ever, FX undoes it. `tests/scripts/accent.txt` and
  `tests/accent_test.py` check it.
- EDIT again, in the editor: the cursor stays on its step after a key (STAY shows at the bottom left; toast CURSOR
  STAYS), to try notes out. On BASS, LEAD or KEYS the first key down then takes the place of the notes that start on
  that step (keys held together still add, the same key again still takes its note away, FX undoes); on the drums
  hits only add or go, since drums share steps. EDIT again: CURSOR MOVES ON, as before. Not saved; a lesson starting
  sets it back to moving on.
- Chords: in the editor on BASS, LEAD or KEYS, KNOB 4 chooses what a key puts in: NOTES (one, as ever), HAPPY (major),
  SAD (minor), POWER (root, fifth, octave), DREAMY (major seventh), SPOOKY (diminished). A key then puts in the whole
  chord on its note, the note at the bottom (and plays it, and records it with REC); the same key again takes the
  chord away. The header shows the note, small, with the chord's name under it in the track's colour, the small
  keyboard lights the chord's notes, and the hint says KEYS ADD CHORDS. A chord is only its notes, side by side on one
  step: nothing new is saved, and the 64 notes a pattern holds count each of them. The choice is per track, is not
  saved, and applies in the editor only (on the tracks screen KNOB 4 is still the level).
- On the drum track the white keys from F3 go through the ten drums in turn (F3 KICK ... A4 RIDE), then again.

## The sounds

There are six ways of making a sound (the engines), all light enough for ten voices at once on a chip without
floating point:

| Engine | What it is | What BRIGHT does to it |
| --- | --- | --- |
| BEEP | a square wave, or a narrower pulse, its edges rounded by a filter | opens the filter |
| FLUTE | a triangle wave | below the middle a filter dulls it; above, some square is mixed in |
| BUZZ | a saw wave (or two, a little apart) through a filter that closes as the note goes on | moves where the filter starts and ends |
| BELL | two sine waves, the second bending the first (FM); it dies away by itself, or is held | how far the second bends the first |
| BASS | a triangle with a little square, through a filter | opens the filter |
| VOX | a saw through two resonances (two state-variable filters), as a mouth shapes a vowel | picks the vowel: OO, OH, AW, UH, AH (the middle), A, EH, AY, EE |
| SYNC | a saw synced to the note (restarted every cycle) while its own pitch sweeps up and settles, a square under it, a soft-clip fuzz, two filters at 3 kHz | how far the sweep goes: its top and where it settles |
| TAB | two stored cycles (how a note starts, how it goes on) drawn from measured overtone levels, one for each octave, read between their points and faded one into the other; a breath while it starts; a filter | opens the filter (open from 7) |

A **wave** is an engine with a turn to it and a level: twelve of them, the table `WAVE` in `twirl.c` (and the same
in the prototype). SELECT picks one on the sound's screen, in this order:

| Wave | Engine | What it is |
| --- | --- | --- |
| SQUARE | BEEP | the square |
| PULSE | BEEP | a pulse a quarter of the cycle wide |
| THIN | BEEP | a pulse an eighth wide |
| SOFT | FLUTE | the triangle |
| SAW | BUZZ | the saw |
| SAWS | BUZZ | two saws 13 cents apart, beating against each other |
| BELL | BELL | the second sine 3.5 times the first |
| GLASS | BELL | 7 times |
| WOOD | BELL | 4 times |
| PLUCK | BELL | the same pitch twice |
| ORGAN | BELL | the same pitch twice, held |
| BASS | BASS | the triangle with a little square |
| VOX | VOX | a breathy saw through a vowel's resonances |
| SYNC | SYNC | the synced saw, fuzzed |
| MUTE | TAB | a trumpet with a straight mute: round as it starts, then a nasal OH |
| REED | TAB | a saxophone: a breath, then its reed |
| AAH | TAB | a ghostly sung AH: three of it, at the note and 7 cents either side (spread left and right), and air from 2.5 to 9 kHz |
| CLAV | TAB | a clavinet: struck with a click, bright and hollow, its top gone in a tenth of a second, the note itself dying away while held |

A **sound** is a wave, a slide (none, or one of four, the table `SLIDE`) and where its four shapes start from: one
line of the table `SOUND`. A new sound costs a few bytes and no time. A track's own sound is kept in the song as its
wave, its slide and its shape, so changing any of them changes only that track; `song.snd` says where it came from.

| Sound | Engine (wave) | What it is | START RING BRIGHT WOBBLE |
| --- | --- | --- | --- |
| BEEP | BEEP | the square | 2 2 4 0 |
| FLUTE | FLUTE | the triangle, coming in softly, wobbling a little | 4 3 4 4 |
| BUZZ | BUZZ | the saw | 2 2 4 0 |
| BELL | BELL | the second sine 3.5 times the first: out of tune with it, as a bell is | 2 4 4 0 |
| BASS | BASS | the dull triangle | 2 2 4 0 |
| GAME | BEEP | a pulse a quarter of the cycle wide, sharp and bright: an old game console | 0 1 7 0 |
| HONK | BEEP | a pulse an eighth wide: thin, through the nose | 2 2 6 0 |
| MOON | FLUTE | slow, dull and long: for chords held under a tune | 6 6 2 4 |
| UFO | FLUTE | with a wobble half a note wide | 5 5 4 7 |
| HORN | BUZZ | blown: a slower start, the filter left more open | 4 3 6 3 |
| BEES | BUZZ | two saws 13 cents apart, beating against each other | 3 4 5 0 |
| STAR | BELL | the second sine 7 times the first: glassy, high | 0 6 3 0 |
| XYLO | BELL | 4 times, and gone at once: a bar of wood struck | 0 2 5 0 |
| HARP | BELL | the same pitch twice: bright as it is plucked, then plain | 0 6 6 0 |
| PIPES | BELL | the same pitch twice, and held: an organ's pipes | 2 3 5 0 |
| TUBA | BASS | blown: a slower start, brighter | 4 3 6 0 |
| ZAP | BEEP | the quarter pulse from two octaves up, down at once: a ray gun | 0 1 7 0 |
| JUMP | BEEP | the square from an octave down, up at once: a jump in a game | 0 1 5 0 |
| BOMB | FLUTE | from two octaves up, falling slowly: a whistle coming down | 0 3 4 0 |
| SLIDE | FLUTE | from an octave down, rising slowly: a slide whistle | 2 3 4 3 |

(Each sound's wave is the one whose description it shares above: GAME is PULSE, HONK THIN, STAR GLASS, and so on;
MOON is SOFT, which plays it a little quieter than before there were waves.) The first five are the engines as they
come, with BRIGHT in the middle. The names of the other fifteen say what
each was built to be like; whether they are, only a listen tells, and nobody has listened yet.

The last four slide: a sound's line can say where its pitch starts (so many 256ths of the note's pitch above it, or
below) and how fast it comes to the note (a part of what is left, every 5.8 ms). Any engine can; it costs nothing
while a sound does not use it. ZAP is on the note within a tenth of a second, JUMP within a quarter, SLIDE takes
half a second, and BOMB about a second, so in a quick tune it never arrives: these four are for effects more than
for tunes.

**The shape**, four numbers from 0 to 8 for each pitched track, saved with the song:

| Knob | | 0 | 8 |
| --- | --- | --- | --- |
| 1 | START: how long a note takes to come in | 1 ms | 0.6 s |
| 2 | RING: how long it takes to go once it is let go (a bell: how long it rings by itself) | 10 ms | 4 s |
| 3 | BRIGHT: dull to sharp, as each engine takes it | | |
| 4 | WOBBLE: how far the pitch moves up and down, 5 times a second (the siren: once a second, eight times as far) | not at all | a semitone each way (the siren: half the pitch) |

**The sound's screen** (ENV): the track's colour bar and name and the word SOUND at the left as in the editor, the
sound's name in the display face at the right with its picture before it (each preset its own: `PICON`; NEW and
MY 1..8 the engine's); under them four columns of eight
pieces (36 x 14 on a 16 pitch from y 40, centred on x 30, 90, 150, 210), filled from the bottom in the track's
colour as far as the knob stands, the rest outline; under each its word in the tiny face and its knob's number.
KNOB 1 to 4 turn the four; PRESETS picks another sound, which sets the four to where that sound starts from (so
does KNOB 3 on the other screens); ALGORITHM changes the track, but not to the drums; the keys play. The hint line:
KNOBS SHAPE IT. LFO makes the wobble the siren's and back (toast SIREN WOBBLE, QUICK WOBBLE; the fourth column's word
is then SIREN, and LFO's light is on). Under the columns, at y 203: WAVE in text-2 and the wave's name in white (SELECT changes it; the
shape stays as it is), and at x 166 to 229, y 204 to 217, two cycles of the wave drawn in the track's colour, a
column at a time joined to the one before. The pictures are the waves as they start, before any filter (the bells
with a middling FM depth), worked out once by `tools/wave_pics.py` and written into both the firmware and the
prototype as the table `WPIC` (twelve strings of 64 heights, 0 to d); `--check` in the tests keeps the two the same.

**What a sound is called**: the sound it came from, while its wave and slide are still that sound's (a shape turned
does not change a name); with another wave, NEW.

**Sounds kept** (MY 1 to MY 8): SAVE on the sound's screen keeps the track's sound (wave, slide, shape) as the first
free MY, toast SAVED AS MY 3, and the track's sound is called MY 3 from then on. SAVE on a sound that is MY 3 keeps it
again in its place (MY 3 SAVED). All eight kept: ERASE ONE FIRST. They are kept in a blob of their own (blob 0,
`mysnd_t`, 60 bytes), not in a song, so every song can have them: PRESETS (and KNOB 3) goes through the twenty and
then the kept ones. ARP held on the sound's screen, the track's sound being MY 3: MY 3 ERASED (tapped: HOLD ARP TO
ERASE); the track keeps sounding as it did, and is called NEW. A song keeps its own copy of each track's sound, so a
kept sound changed or erased later does not change any song; a song only stops calling it MY 3. Back to new erases
them all. The blob is written when it is quiet, as the settings are. Twirl for MustacheOS backs up the songs and the
settings, not this blob.

**Songs from before waves**: `song_t` version 3 adds `wav[4]`, `sld[4]` at its end. A version 2 song (8 bytes shorter)
is still read: each track is given its sound's wave and slide (`song_read`), and it sounds as it did (MOON a little
quieter). `tests/old_song_test.py` checks a song read as version 2 against the same song as version 3, screens and
sound sample for sample.

`tests/sound_test.py` measures all of this in the host's sound: the knobs' two ends, and each sound's start, how it
lasts, how it ends, how its pitch moves and its first eight harmonics, so that no two are one sound under two names.

## The lessons

Walks through Twirl for someone who has never seen it, and through making music with it. GLO shows the lessons (a
row each, 18 dots on a pitch of 20 so that all eight and PLAY ALONG fit, the first one not yet done under the cursor; a lesson gone through has a green bar and DONE; SELECT or ALGORITHM move along it), GLO again
starts the one under the cursor (its name on a white tile for a moment), and GLO while one runs ends it for now. FIRST STEPS starts each time the FM-1 is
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

**MAKE A BEAT**: a drum beat from nothing. It starts in the first empty pattern, on the drums. With no empty
pattern left, it opens a new song in the next free place and starts there (the song that was open is kept first);
with no free place either: NO EMPTY PATTERN, and it does not start. MAKE A SONG does the same when it finds no empty
pattern or the song has 16 bars.

| | The hint | Done when |
| --- | --- | --- |
| 1 | EDIT OPENS THE DRUMS | the drums are open in the editor |
| 2 | KICK ON 1 2 3 4 | there is a kick on each beat (steps 1, 5, 9, 13: the numbered ones) |
| 3 | PLAY HEARS THE KICK | the music starts |
| 4 | PLAY STOPS IT | it stops |
| 5 | SNARE ON 2 AND 4 | there is a snare on beats 2 and 4 |
| 6 | PLAY HEARS THE SNARE | the music starts |
| 7 | PLAY STOPS IT | it stops |
| 8 | HAT IN BETWEEN | there are four closed hats, wherever |
| 9 | PLAY HEARS THE BEAT | the music starts |
| 10 | PLAY STOPS IT | it stops |

A listen after each drum, so what each one adds is heard: the kick alone, then with the snare, then the whole beat.

In the three drum steps the editor draws an empty box in the drum's row on each step where a hit still goes (kicks on 1 2 3
4, snares on 2 and 4, hats on the steps between the beats). With the cursor on a box the hint is the step's own and
the drum's keys glow; anywhere else it says SELECT TO A BOX, since a hit moves the cursor on by one step and the
step after a kick is not the next beat.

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

**MAKE A SOUND**: what a sound is made of. If the drums are selected it goes to LEAD.

| | The hint | Done when |
| --- | --- | --- |
| 1 | ENV OPENS THE SOUND | the sound's screen is open |
| 2 | KEYS PLAY IT | a key is played there |
| 3 | PRESETS PICKS ONE | another sound is chosen |
| 4 | SELECT PICKS A WAVE | the wave has changed |
| 5 | KEYS PLAY IT | a key is played |
| 6 | KNOB 1 IS THE START | START has changed |
| 7 | KEYS PLAY IT | a key is played |
| 8 | KNOB 2 IS THE RING | RING has changed |
| 9 | KEYS PLAY IT | a key is played |
| 10 | KNOB 3 IS HOW BRIGHT | BRIGHT has changed |
| 11 | KEYS PLAY IT | a key is played |
| 12 | KNOB 4 IS THE WOBBLE | WOBBLE has changed |
| 13 | KEYS PLAY IT | a key is played |
| 14 | SAVE KEEPS IT | SAVE is pressed there (kept as a MY sound; if all eight are taken it still counts) |

**RECORD A TUNE**: playing along with the music and keeping it. On whatever track is selected, in the pattern on
the screen.

| | The hint | Done when |
| --- | --- | --- |
| 1 | REC IS FOR RECORDING | REC is on |
| 2 | PLAY COUNTS YOU IN | the music starts (a bar is counted in first) |
| 3 | KEYS PLAY ALONG | a key has been recorded (while it still counts in, the keys only sound; with REC off or nothing playing, the hint says REC IS FOR RECORDING or PLAY COUNTS YOU IN instead) |
| 4 | PLAY STOPS IT | it stops (KEEP IT asks) |
| 5 | SAVE KEEPS IT | SAVE is pressed (the take kept; if it was kept already some other way, SAVE saves). FX instead throws the take away (TRY AGAIN) and the lesson goes back to step 2 |
| 6 | REC SWITCHES IT OFF | REC is off |
| 7 | PLAY PLAYS IT BACK | the music starts |
| 8 | PLAY STOPS IT | it stops |

**MY SONGS**: the songs' screen. The open song is kept first (it counts as changed), so there is an old one to go
back to; it needs a free place (else NO FREE PLACE and it does not start). The lesson goes on across the new song
opening (any other lesson ends when another song opens).

| | The hint | Done when |
| --- | --- | --- |
| 1 | LFO SHOWS YOUR SONGS | the songs' screen is open (from the sound's screen, where LFO is the siren, HOME GOES BACK first) |
| 2 | SELECT TO A SPACE | the cursor is on a free place |
| 3 | LFO MAKES A NEW ONE | a new song is made there (on a kept one: SELECT TO A SPACE) |
| 4 | KEYS ADD NOTES | a note goes in (EDIT OPENS IT first) |
| 5 | LFO SHOWS YOUR SONGS | the songs' screen is open |
| 6 | SELECT TO THE OLD ONE | the cursor is on a kept song that is not the open one |
| 7 | LFO OPENS IT | a kept song is opened |
| 8, 9 | PLAY STARTS IT, PLAY STOPS IT | the music starts, stops |

**BASS AND BEAT**: in an empty pattern, as MAKE A BEAT; the note length is set to 4, so the cursor goes on a beat
each time.

| | The hint | Done when |
| --- | --- | --- |
| 1 | EDIT OPENS THE DRUMS | the drums are open in the editor |
| 2 | KNOB 4 PICKS A BEAT | a ready-made beat is put in |
| 3, 4 | PLAY HEARS THE BEAT, PLAY STOPS IT | the music starts, stops |
| 5 | ALGORITHM TO BASS | BASS is open in the editor |
| 6 | KEYS ON 1 2 3 4 | a bass note starts on each beat: the beats still empty are boxes the height of the grid (SELECT TO A BOX when the cursor is off them) |
| 7, 8 | PLAY HEARS THEM BOTH, PLAY STOPS IT | the music starts, stops |

**A TUNE ON TOP**: in a pattern with a beat or a bass and no LEAD yet, if there is one (as BASS AND BEAT leaves it),
else the one on the screen.

| | The hint | Done when |
| --- | --- | --- |
| 1 | SEQ SHOWS THE SONG | the song's screen opens |
| 2 | KNOB 4 PICKS HAPPY | the song's scale is HAPPY |
| 3 | HOME GOES BACK | the tracks |
| 4 | SELECT PICKS LEAD | LEAD is selected (in the editor: ALGORITHM TO LEAD) |
| 5 | KEYS ADD A TUNE | four keys played into LEAD in the editor |
| 6, 7 | PLAY HEARS IT ALL, PLAY STOPS IT | the music starts, stops |
| 8 | SAVE KEEPS IT | SAVE is pressed |

Each ends with WELL DONE. A lesson is a table in `twirl.c` (`L_FIRST`, `L_BEAT`, `L_SONG`, `L_SOUND`, `L_REC`,
`L_MINE`, `L_BASS`, `L_TUNE`) and the same in the prototype; `tests/scripts/lesson.txt`, `beat.txt`, `songl.txt`,
`soundl.txt`, `recl.txt`, `mine.txt`, `bassl.txt` and `tunel.txt` go
through them on the host and the tests compare what the screen shows on the way.

## Swing

On the song's screen KNOB 3 swings the song: NO SWING, SWING 1, SWING 2, SWING 3 (the toast says which, and while it
is on the song's screen says SWING 2 under the tempo, in place of the scale or the bars: it is only heard, the scale
shows in the editor and on the keys). The second eighth of each beat (step 3 of 1 to 4) comes 2, 4 or 6 ticks of its
12 late (58, 67, 75 %), the sixteenths either side of it 1, 2 or 3 (`swing_late`), so the eighths swing and the
sixteenths still fall in order. A swung note is as much shorter, so it ends where it would. It is the song's
(`song.swing`, the other spare byte after the octaves: no new version). Playing along is not swung (the notes fall
on the grid). `tests/scripts/swing.txt` puts a hat on every step and `tests/swing_test.py` times them.

## The song's scale

So that whatever is played fits, a song can have a scale. On the song's screen (SEQ) KNOB 4 picks it, toast HAPPY
NOTES and so on, and the screen says it under the tempo (in place of the count of bars, which the tiles show anyway):

| Scale | Notes | |
| --- | --- | --- |
| ALL | all twelve | as ever (songs from before scales are this) |
| HAPPY | C D E G A | the major pentatonic |
| SAD | C Eb F G Bb | the minor pentatonic |
| SPOOKY | C Db E F G Ab Bb | the Phrygian dominant |

With a scale, a key on BASS, LEAD or KEYS whose note is not in it plays the scale's note just below it, whatever it
is doing: played, put in step by step, recorded; a chord's notes are moved into the scale the same way. The keys in
the scale glow (in place of the notes at the cursor), and in the editor the lighter rows are the scale's notes, not
the white keys. The drums are not touched. MIDI from outside plays as it is. It is the song's (`song.scale`, the
spare byte after the octaves: no new version). `tests/scripts/scale.txt` sets HAPPY, plays C#4 and F#4 in the
editor, and compares both screens (C4 and E4 go in).

## A take

What one go of recording puts in, from PLAY with REC on (or REC switched on while it plays) until either stops, is a
take. Each pattern a take records into goes on the undo list once, as it was before the take, not once a note. When
the take ends a white tile asks KEEP IT, SAVE YES FX NO (hint SAVE KEEPS IT):

- SAVE: KEPT. FX afterwards still takes the take back, a pattern at a time.
- FX: TRY AGAIN. Every pattern the take touched is as it was before.
- Anything else (a key, a knob, another button, PLAY again): kept, and that does what it does.

Something else changed while it records (an erase, a copy) ends the take there, kept; FX while it records undoes as
ever. A take recorded nothing asks nothing. In the prototype the take is one step on its undo list (the prototype
keeps whole songs there). `tests/scripts/take.txt` records a note, stops, throws it away with FX and compares both
screens; `recl.txt` keeps one with SAVE.

## The songs

- Opening another song keeps the open one first, if anything was done to it since it was last saved. A new song
  nothing was done to is not kept: its place is free again.
- A new song is empty: one bar of pattern A, the tempo and the sounds of the demo song.
- SEL on the songs' screen copies the song under the cursor, as it stands, into the next free place, and puts the
  cursor on the copy. (Copying a song that is not the open one uses the spare place, so the song erased last can
  no longer be brought back.)
- Erasing is ARP held for 0.7 s on the songs' screen. The song goes to a spare place in memory first, and FX on
  the songs' screen puts it back (SONG 3 IS BACK), until another song is erased, something new is made where it
  was, or the FM-1 is switched off. The open song can be erased too: a new one takes its place.
- A song can have a picture, so eight are told apart at a glance: KNOB 1 on the songs' screen turns through them
  for the open song (NO PICTURE, STAR, HEART, MOON, FLOWER, CAT, UFO, ROBOT, SEAL, BEE, GAME, ZAP, NOTE; the toast
  says which). It stands on the song's tile in place of its big number, which goes small at the top left. KNOB 1 on
  another song: OPEN IT FIRST (or MAKE IT FIRST on a free place), as picking it would write the flash. The picture is
  a byte of the song (`pic`) that was padding, so the layout is still version 7's and older songs have none.
- All of this writes the flash, which stalls the sound: the music is stopped and every voice cut first, and the
  write happens on the pass when all is silent (`job_ask`, `job_do` in `twirl.c`).
- On the first day the demo song is in place 1 and is kept by itself after two quiet seconds.
- When the FM-1 is switched on, the song that was open is open again.

## Back to new

ARP held down while the FM-1 is switched on, and kept down until the opening screen has gone: all eight songs are
erased, the demo song is back in place 1, no lesson counts as done, FIRST STEPS starts, and LIKE NEW says so. ARP has to be down within half a second of switching on, so it does not happen by a stray press later.
In the prototype the page's Back to new button does the same.

## The chip's budget

From Dinghy's [API.md](API.md) and [RULES.md](RULES.md):

- Integers only: no float or double, no 64-bit division.
- The audio callback fills 256 stereo frames at 44.1 kHz every 5.8 ms; stay under half of that. Ten voices of the
  dearest sound count about 770 instructions a sample on a computer, under the base's yardstick of 1000 to 1500
  ([../ROADMAP.md](../ROADMAP.md)); not yet timed on the chip.
- The voice test times it on the chip: FX held while switching on. KNOB 1 sets how many voices (0 to 24) are held as
  one chord on LEAD, struck again every two seconds; KNOB 2 picks the sound; PLAY adds all the drums on every eighth
  note. NOW, MOST and WORST are how much of a block's 5.8 ms the sound took (the last quarter second on the whole, its
  longest block, the longest since the last change), out of 100; BROKE UP counts blocks that ran late. The tracks
  share `NV_USE` (16) voices; the room is there for `NV` (24).
- Timed on the FM-1 (2026-12-14, a timing build): ten voices of PIPES 1.08 ms a block, with the drums 1.25 ms at
  the longest; ten of BEES 0.37 ms. About 0.1 ms a voice of PIPES, so 16 voices and the drums come to about 1.9 ms,
  under the 2.9 ms (half) the base asks for. CHOP (VOX) counts a little more than PIPES on a computer (869
  instructions a sample against 791) and has not been timed on the chip yet.
- Memory: 568 KB of code, 96 KB of RAM, a pool of 336 KB, a stack of 24 KB.
- Storage: settings of 4 KB, 8 blobs of 4 KB, 8 slots of 16 KB. Save only while it is silent.
- `kit_clock.h` has the tempo, the transport and the MIDI clock.
- The screen draws filled rectangles, lines, pixels and 1-bit text. Twirl draws a view whole into a 240 x 240
  canvas (113 KB of the pool) and sends it; whether that is quick enough on the chip is not yet known.

What comes next is in [../ROADMAP.md](../ROADMAP.md).

## Beats

So that a song can start from a good groove, the drums have ready-made beats. In the note editor on DRUM, KNOB 4 puts
the next one into this pattern's drums in place of what is there (toast ROCK BEAT; the header's second line shows its
name in the track's colour). Playing, it plays on, so turning is listening. The drums as they were are the start of the
list (YOUR BEAT) and go on the undo list once, at the first turn, so FX also brings them back. Anything else done (a
key, a button, another control) ends the looking: what is there stays, and the next turn starts from YOUR again.

| Beat | Kick | Tom | Snare | Clap | Hat | Open hat |
|---|---|---|---|---|---|---|
| ROCK | 1, 9, 11 | | 5, 13 | | every other step | |
| DISCO | 1, 5, 9, 13 | | | 5, 13 | | 3, 7, 11, 15 |
| FUNK | 1, 4, 11 | | 5, 13 | | every step but 15 | 15 |
| BOOM (boom bap) | 1, 8, 11 | | 5, 13 | | every other step | |
| ROBOT | 1, 7, 11 | 4, 12 | | 5, 13 | every other step | |
| MARCH | 1, 9 | | 1, 3, 5, 6, 7, 9, 11, 13, 14, 15 | | | |
| FILL | 1, 9 | 15 | 5 | | 1, 3, 5, 7, 9, 11 | |

FILL also has the CRASH on 1, the HI TOM on 13 and 14 and the LO TOM on 16: a crash, then the toms down.

Steps count from 1. A beat is a line of `BEATS` in `twirl.c` (a 16-bit mask of steps per drum) and the same in the
prototype. KNOB 4 was the drums' level in the editor; their level is still KNOB 4 on the tracks screen.
`tests/scripts/grooves.txt` turns to ROCK, then FUNK, then FX, and `tests/look_test.py grooves` compares the three.

## Playing along

A game for the keys, asked for by Eric (2026-12-06: "a play along game guitar hero style"): her own songs and built-in
tunes, the notes falling onto a keyboard, the music keeping time. The lessons' screen has a last row under the eight
lessons, PLAY ALONG (a pink bar); GLO on it opens TUNES, six rows: YOUR SONG (the open song) and five tunes old enough
to be anyone's, each with a beat (kick, snare and hat masks in `TUNE`): TWINKLE (90 BPM), ODE TO JOY, JINGLE BELLS
(the chorus), MARY'S LAMB, FRERE JACQUES. SELECT or ALGORITHM picks one, PLAY starts it, GLO goes back to the
lessons. A row shows the last go at it: caught of how many, in green.

- **YOUR SONG:** once through the song's chain. Her LEAD falls (else KEYS, else BASS: the first with notes); the other
  tracks play at their levels. The keys play that track's sound, octave and scale, as they would.
- **A tune:** its notes fall, the keys play LEAD's sound at their own pitch (F3 to G5, no scale), the drums play its
  beat at DRUM's level. KNOB 2 is the tune's tempo (not kept); for YOUR SONG it is the song's, as ever.
- **The screen:** the tune's name and how many in a row at the top left, the notes caught at the right (during the
  bar counted in: the beat, red). The FM-1's 27 keys across the bottom (y 187, a white key 14 dots of 15, the black
  ones 9 over the gaps); a line at each C; a white line at y 184 where notes land. A note falls 25/16 dots a tick
  (a bar above the line, 150 dots), as long as it lasts; caught, it is gone and its key flashes green for 0.15 s;
  missed, it goes grey. GOOD (green) or MISS (red) over the notes for half a second. The keys of the notes landing
  within a beat glow on the screen and on the FM-1. Hint: GET READY, then KEYS PLAY ALONG.
- **Catching:** a key catches the nearest uncaught note of its pitch within 8 ticks of where it lands (about a fifth
  of a second at 100 BPM): kind, since the keys need pressing all the way down. A key with nothing near only sounds;
  there is no penalty for extra notes.
- **The end:** a beat after the last bar, back to TUNES with SUPER! (90 % or more), GREAT (60 %), GOOD (30 %) or
  KEEP GOING. PLAY stops it early (no score); any other button but SEL, FX, REC and the octaves (which do nothing
  here) stops it and does what it does.
- **The music:** the interrupt plays it from the sequencer's tick (`gm_tick`, from `seq_tick` while `gm_run`), from
  its own tick 0 (`gm_go`): a bar counted in with the click, then the song or the beat; it writes where it is
  (`gm_now`). The main loop writes the notes before it starts (`gm_note`, up to 512, in `.pool`), judges the keys
  and the misses (`gm_key_down`, `gm_poll`) and draws every other tick while it runs.
- Tests: `tests/scripts/along.txt` (TWINKLE: counted in, two caught, three, a miss, stopped; YOUR SONG gone through),
  `tests/look_test.py along`. The names, the five tunes, the window, the words and the screen are Claude's, open to
  change. Not known: whether the screen keeps up on the FM-1 (it is drawn whole, every other tick).

## Six tracks and long patterns

Asked for by Eric (2026-12-06: "more than 4 tracks", "each sequence more than 4 bars", the long patterns "as an
advanced option to toggle on"; he picked six tracks and more synth tracks).

- **Six tracks:** PAD and BELL after KEYS, pitched as the others (chords, scales, their own sound, octave and level).
  The tracks screen gives the drums 38 dots as before and each other track 22 (y 36, then 76, 100, 124, 148, 172:
  the same 158 dots); a pitched lane draws its notes from its foot up in its height less ten. The opening screen keeps
  the first four tracks' pictures. Play along picks LEAD, KEYS, BASS, PAD, BELL: the first with notes.
- **Long patterns, off until asked for:** OCT- and OCT+ pressed together (one moved the octave; the other moves it
  back) says LONG PATTERNS ON or OFF, kept in the settings (`prefs.rsv[0]`, `PREF_LONG`; back to new leaves it). With
  it on, KNOB 1 on the song's screen makes the pattern under the cursor (or the screen's, on the +) 1, 2 or 4 bars;
  fewer takes away what was past the new end (FX brings it back: the bars are on the undo list). A song tile of a long
  pattern says X2 or X4 at its top right; the song's bar count counts a long pattern's bars.
- **A long pattern on the screen:** a bar at a time. A piece a bar under the pattern's tile (white: the bar shown). The
  editor shows the cursor's bar: SELECT goes on into the next (and stops at the last step), the step number is the
  step in its bar, a note from the bar before is cut at the edge. The tracks screen shows the cursor's bar, and the
  bar that plays while this pattern plays. The beats (KNOB 4 on the drums) fill every bar.
- **The sequencer:** steps on to the end of the pattern (`pat_steps`) before the next slot or the next loop; a pattern
  changed meanwhile is taken at that end. Recording takes the step that sounds (or the next, past its middle) in the
  pattern, and a note is as long as held up to the pattern's end.
- **The song kept:** version 4 (12424 bytes: six tracks, `bars` after the chain). Versions 3 and 2 are read as before
  and made version 4: their four tracks, PAD and BELL as a new song has them, every pattern a bar
  (`tests/old_song_test.py` checks both against the same song as version 4). Twirl for MustacheOS reads all three.
- Tests: `tests/scripts/long.txt`, `tests/look_test.py long`. The names, colours and sounds of the two tracks, the
  OCT chord and KNOB 1 on the song's screen are Claude's, open to change. MAXN stays 64 notes a track a pattern, so
  a four-bar pattern holds 16 a bar on average (a busy hat beat in all four bars can run out).

## CHOP and BRASS

Asked for by Eric (2026-12-06): a preset like the vocal-chop hook of a mid-80s dance record he named, and one like the
synth horns of an early-90s pop record he named. Twirl has no samples (everything is worked out as it plays), so these
are made, not copied: what they share with those records is the kind of sound.

- **VOX:** a new engine and wave: a saw with a little breath (noise, var 2) through three resonances, a vowel's first
  two (BRIGHT picks the vowel, AH in the middle) and a fixed third at 2600 Hz for presence; state-variable filters
  damped to Q 5 (the third Q 3.3).
- **Fitted by measuring, not by ear** (2026-12-06): from Eric's own copies, the stab's onsets in a few seconds of each
  record: attack about 40 to 60 ms; the chop falls 12 dB in about 75 ms, the horn in about 180 ms; and the median
  of the first eight harmonics, compared with a grid of candidates rendered on the host (only the sound was measured:
  no notes taken). **CHOP:** VOX, START 4 (34 ms), RING 1, BRIGHT 1 (OH: it fitted best, 4.4 dB RMS off), WOBBLE 0.
  **BRASS:** SAWS, START 4, RING 3, BRIGHT 4, WOBBLE 1 (a single saw at BRIGHT 4 fitted a little closer, 3.4 dB, but
  is too like HORN for `sound_test.py`). The records' mixes (bass and drums under the stabs) bend the measures,
  the low harmonics most.
- MY 1 to 8 are now sounds 22 to 29 (were 20 to 27): a song from before is read with its MY sounds moved along.
- `tests/sound_test.py` measures both (sound.txt and sounds.txt play 22). Nobody has heard them yet: the names,
  vowels and shapes are Claude's first guesses, to be tuned by ear.

## BOT

Asked for by Eric (2026-12-14): a preset like the synth hook of a mid-2000s French robot-rock single he named. That
riff is itself a sample of a late-70s funk record's keyboard line; what is known of the sound (the single's own
credits and press, and how synth players rebuild it): an **oscillator-sync** lead, a saw synced to a second oscillator
and swept by an envelope, played through **guitar pedals** (distortion, a phaser). Made from that recipe, not from
the record: no audio was measured or copied.

- **SYNC:** a new engine and wave. The synced saw's phase is the note's phase times the sweep ratio (Q8): the 32-bit
  multiply wraps it round, so it starts again with every cycle of the note at no cost. A square at the note sits
  under it (the patch's second oscillator), then a soft clip (3x/2 - x^3/2, driven 1.5 times: the fuzz) and two
  one-pole filters at about 3 kHz (the guitar speaker; it also takes most of the sync's aliasing away).
- **The sweep:** from the note's own pitch up to BR_SYNC_HI in about 50 ms, then down to BR_SYNC_LO over about
  0.2 s (once a block, `voice_block`). BRIGHT 4: 2.6 times the note, settling at 1.7.
- **BOT:** SYNC, START 1, RING 2, BRIGHT 4, WOBBLE 0. Ten voices of it cost 486 instructions a sample under
  valgrind (BEES 284, measured on the FM-1 at 0.38 ms of 5.8): about 0.65 ms, far under the 2.9 ms line.
- `tests/scripts/robot.txt` plays a riff of our own with it (and the demo song with BOT on LEAD) to listen to;
  `tests/scripts/perf-robot.txt` is ten held. MY 1 to 8 are now sounds 23 to 30: a version 4 song is read with its MY
  sounds moved along (version 5).

## SEAL and SAX (in CHOP's and BRASS's places)

Asked for by Eric (2026-12-14), a second go at the two hooks of 2026-12-06: the ethereal "oh oh oh" of a mid-80s
dance hit (an E-mu Emulator II sample of a trumpet with a straight mute) and the e-sax of an early-90s Swedish pop
single. CHOP (VOX) and BRASS (two saws) were each a recipe fitted by a few numbers; these are drawn from the sound's
overtones, as measured. Still no samples: a table is a sum of sines, its levels the numbers in `tools/tab_waves.py`.

- **Measured** (2026-12-14, Eric's own copies of the two records and of the Emulator II library, on his PC; none of
  it is in the repository). MUTE: the library's strait-mute-trumpet sample, four notes, overtones as dB against Hz,
  pooled in third-octave bands; that curve matches the record's hook (r 0.86 to 0.91 in 50 ms windows) more than any
  other part of the song, and the record's stabs open the same way (dull for 10 ms, open by 30, the top going first
  as they fall). REED: the e-sax in the record itself, six held notes of its riff (D#4 to G#4) where it is the
  loudest thing, overtone by overtone (they agree to 2 dB); its first 10 ms have the top 12 dB lower.
- **TAB:** a new engine. 256 points a cycle (and the first again), one table for each octave (C2 to B8 and over), each
  drawn for its octave's middle with only the overtones that stay under 20 kHz at its top: the resonances stay where
  they are in Hz, and nothing folds back. Two timbres, faded by the voice (`env`, moved along each block): to the
  second by 1/2^up of what is left a block as a note starts, back by 1/2^down as it is let go, with noise (a
  breath) in proportion to how much of the first is left. 14 KB of tables in all.
- **SEAL, third go** (Eric, 2026-12-14: not the stab, the ghostly "ah ah ah" line; 1:46 to 1:56 of his copy of the
  record). That line, measured where its notes are held (A4 to D#5, 1:47 to 1:50): a strong first and second
  overtone (round, near a sine), little from 1.5 to 3 kHz, a bright airy hump from 3.5 to 7.5 kHz; and every note
  scooped up into from about a half step under, in about 40 ms (452 to 468 Hz for A#4). So a new wave, **AAH**
  (TAB, a choir: the second timbre read three times, at the note, 7 cents sharp on the left and 7 cents flat on the right, and air, noise between 2.5 and 9 kHz, all along) and
  a new slide, the scoop (from 15/256 under, 1/4 of what is left a block). SEAL: AAH, the scoop, START 3, RING 2,
  BRIGHT 4, WOBBLE 2. Ten voices: 899 instructions a sample under valgrind (PIPES 642): about 1.5 ms on the FM-1,
  under the 2.9 ms line. MUTE stays a wave to pick.
- **SAX:** REED, START 2, RING 3, BRIGHT 4, WOBBLE 0.
- Ten voices cost about what PIPES does on a computer (635 instructions a sample under valgrind; PIPES 642, measured
  on the FM-1 at 1.09 ms of 5.8). The tables are read from flash: worth the voice test on the unit.
- `tests/scripts/seal.txt` and `sax.txt` play stabs and a line of our own with each (and the demo song with it on
  LEAD) to listen to; `perf-seal.txt`, `perf-sax.txt` are ten held. CHOP and BRASS are gone from the list (a song that
  had them keeps its own wave, VOX or SAWS, and shows NEW); VOX stays a wave to pick.
- Also: the sound screen's picture of the wave's engine had no line for SYNC (it read past its table); each engine
  has one now.
- **SEAL fuller** (Eric, 2026-12-14: "better but still thin"). More voices would not help: a voice is one note, and
  the 16 are shared by the tracks for chords and overlaps. So each AAH note is fuller in itself: a third copy, 7
  cents flat, the sharp copy on the left and the flat one on the right (a wide, steady chorus in stereo; in mono
  the three still thicken), the two read at their nearest point (under the air, it is not heard) so ten voices cost
  930 instructions a sample (899 before), and the middle overtones (1.3 to 3 kHz) 3 to 9 dB fuller.

## Five tracks again

Eric, 2026-12-14: six tracks looked squished on the tracks screen; he asked how much roomier five would be, saw the
two side by side, and chose five ("I never made any new songs with 6").

- BELL, the sixth, is gone. The tracks screen gives the drums 38 dots as before and each other track 28 (y 36, then
  76, 106, 136, 166: the same 158 dots). A pitched lane's notes now move over 18 dots, not 12: about 2.6 dots a
  semitone over the least span of seven, so a whole step clears a 4-dot note and a chord's notes stand apart.
- Songs are version 6. Version 5 and 4 songs (six tracks) open with their first five tracks as they were and BELL's
  notes dropped (`song5_t`, read through a buffer shared with the four-track reader); versions 3 and 2 as before.
  tests/old_song_test.py holds a version 5 song with notes on BELL to the same screens and sound as version 6. The
  MustacheOS app reads version 6, 5, 4, 3 and 2.
- Play along picks LEAD, KEYS, BASS, PAD: the first with notes.

## The siren, and a job for LFO

The roadmap asked for a siren, "or anything whose pitch keeps moving: WOBBLE at a slower rate". The wobble had one
speed, 5.2 times a second, the same phase for every voice. Now a sound's slide (`SLIDE`, kept with the song and with
a kept sound) also says which wobble it has: the six slides as they were (0 to 5), then the same six with the
**siren** (6 to 11). So nothing new is kept: a song from before has slides 0 to 5, and a track's slide already went
everywhere a sound goes.

- **The siren's wobble:** once a second, from the note's own start (each voice its own phase, moved once a block),
  eight times as wide as the quick one: at WOBBLE 7 a quarter of the pitch either way, at 8 half; at 3 or 4 it is a
  slow drift. A short note hardly moves; a held one wails.
- **LFO on the sound's screen** turns it on and off for the track (SIREN WOBBLE, QUICK WOBBLE). Its word under the
  fourth column is SIREN, and LFO's light is on, while it is. Elsewhere LFO still shows the songs.
- **SIREN**, a new sound after BOT: SOFT (the flute's triangle), START 1, RING 4, BRIGHT 6, WOBBLE 7, the siren.
- **Version 7.** The kept sounds (MY 1 to 8) were the sounds after the presets, so each new preset moved them (and
  needed a new version). From version 7 they are 40 to 47 (`MY0`), with room for sixteen more presets before them. A
  version 6 song is read with its MY sounds moved from 23..30, as older ones were already moved; Twirl for
  MustacheOS reads both.
- `tests/scripts/siren.txt` picks SIREN, holds a note, and turns the siren off and on; `sound.txt` plays SIREN with
  the others (its pitch moves 12 % in a quarter second).

## CLAV

Eric asked (2026-12-15) for the keyboard of a famous early-70s funk-soul single: a Hohner Clavinet, a string struck
by a tangent near its end and read by a pickup close to it, bright and nasal as a key goes down and gone the moment
it comes up. Built like MUTE, REED and AAH, from measured overtone levels and nothing else:

- **Measured:** the Emulator II library's own clavinet (on Eric's PC, not in the repository), three notes (98, 196
  and 392 Hz), overtones as dB against Hz pooled in third-octave bands. The first 30 ms: near flat to 650 Hz, -12 dB
  at 1.3 kHz, -19 from 2 to 3.2 kHz, -40 at 10 kHz. 0.3 s on: the top gone (-38 at 3.2 kHz, -50 at 5).
- **A new wave, CLAV** (S_TAB, `tools/tab_waves.py`): A, the strike, a little brighter than measured for the bite; B,
  the measured tail. Over both, the pickup's comb by overtone number (0.35 + 0.65 |sin(pi k / 8.5)|), so the hollow,
  nasal "quack" moves with the note as a string's does. Its `TABW` line: A to B by 1/16 of what is left a block
  (about 0.1 s), hardly back as it is let go (the string is damped, not opened up), a click (breath 1500), and a new
  field, `fall`: a held note dies away by 1/2^8 a block (half in about a second). The other table waves have 0.
- **CLAV, the sound** (after SIREN, so 24; MY 1..8 stay at 40..47, songs stay version 7): START 0, RING 1, BRIGHT 6,
  WOBBLE 0: struck and let go at once, for short, choppy, funky lines. Its picture: a clavinet's strings over its keys.
- **Cost:** ten held CLAV voices, 645 instructions a sample on the host (valgrind; SAX 634): about 1.1 ms on the
  FM-1, under the 2.9 ms line. `tests/scripts/perf-clav.txt`; the release workflow counts it with the others.
- `tests/scripts/clav.txt`: a funky A minor line of our own at 100 bpm (as it comes, BRIGHT down 2), held notes, then
  the demo song with CLAV on its LEAD. `sound.txt` plays CLAV with the others; `siren.txt` goes back two to SIREN.

## A bigger kit

The design had four more drum pictures (high and low tom, crash, ride) than the kit had drums. Now the kit has them:
ten drums, numbered on from the first six so songs from before read as they were (`NDRUM`, 10).

- **The sounds** (`drum_render`): LO TOM a sine swept 150 to 75 Hz, ringing a little longer than TOM; HI TOM 330 to
  170 Hz; CRASH washy noise from about 3 kHz up, about two seconds; RIDE the very top of the noise for half a second
  with a ping (two squares at 3.2 and 3.6 kHz, shorter). No samples, as ever.
- **The editor** shows all ten at once: rows of 16 dots (were 28), from the top RIDE, CRASH, OPEN, HAT, CLAP,
  SNARE, HI TOM, TOM, LO TOM, KICK (`DROW`), each with its 11 x 11 picture (the tracks screen's) and its name in
  the tiny face; a hit is a block of 10 x 12. The 24 x 24 picture of the drum at the cursor stays at the top right.
  Rows of 16 hold a child's finger as well as rows of 28 did: one row is one key.
- **The tracks screen** keeps its three bands: the toms low, the cymbals high (`DBAND`).
- **The keys:** the white keys from F3 go through the ten in turn, and from C5 the first six again. MAKE A BEAT's
  kick, snare and hat are where they were (F3, A3, C4).
- **A beat:** FILL, a crash and then the toms down (KNOB 4 on the drums, after MARCH).
- The four 11 x 11 pictures were drawn for Twirl in the style of the first six and added to `twirl-lcd.json`
  (`drumIcons`, and their 22 x 22 doubles); the 24 x 24 ones are the design's.
- `tests/scripts/kit.txt` puts each drum in on its own step (screen `kit`); `tests/kit_test.py` hears each, the
  toms low to high and the cymbals ringing.

