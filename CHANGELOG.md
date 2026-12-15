# Changelog

Every Twirl release. Identity: FM-1_928Y for release 0.Y. The base's own history is in
[docs/DINGHY-CHANGELOG.md](docs/DINGHY-CHANGELOG.md).

## 0.2

The second release (2026-12-15).

- **A picture for each song.** On the songs' screen KNOB 1 gives the open song a picture: a star, a heart, the
  moon, a flower, a cat, a UFO, a robot, a seal, a bee, a gamepad, a zap or a note. It stands on the song's tile, so
  eight songs are told apart at a glance. Songs kept before have none and show their number, as ever.

- **Level 0 mutes.** KNOB 4 down to 0: BASS MUTED, the track goes grey, and its keys are silent too (BASS IS
  MUTED). The other levels are now 2.5 dB apart, so level 1 is still clearly heard and the top steps differ more.

- **A backup page for a computer.** `web/backup.html`: open it in Chrome or Edge with the FM-1 plugged in by USB, and
  it saves all eight songs (and which one is open) to a `.twirl` file, or puts such a file back. The same file as Twirl
  for MustacheOS. MY sounds are not in it. Not yet tried on a real FM-1.

- **A new sound: CLAV.** A funky clavinet, the bright, nasal, choppy keyboard of early-70s soul: bright and hollow
  the moment a key goes down, gone the moment it comes up. A new wave, CLAV, drawn from overtone levels measured in a
  clavinet (no samples), with its own picture: strings over keys.

- **A picture for each sound.** All 25 preset sounds have their own picture on the sound's screen: a gamepad for
  GAME, a crescent for MOON, a flying saucer for UFO, a seal with a ball for SEAL, a robot head for BOT, a siren light
  for SIREN, a clavinet for CLAV, and so on. A sound you have changed (NEW) or kept (MY) shows its engine's picture.

- **Accents.** In the editor, hold a key on for half a second and the note is LOUD: it plays half as loud again and
  shows a stroke. Drums and pitched tracks alike; kept with the song (older songs load as they were).

- **Three more lessons.** MY SONGS: the songs' screen, a new song in a free place, a note in it, then back to the
  one before. BASS AND BEAT: a ready-made beat with KNOB 4, then a bass note on 1 2 3 4 (boxes show where; the cursor
  moves on a beat each time). A TUNE ON TOP: HAPPY notes on the song's screen, LEAD, four keys, hear it all, SAVE.
  The lessons' screen has narrower rows so all eight and PLAY ALONG fit.

- **Five tracks.** PAD joins DRUM, BASS, LEAD and KEYS: one more pitched track with its own sound (MOON to start),
  chords, scales and level. ALGORITHM and SELECT go through all five. Each pitched lane on the tracks screen is 28 dots
  high, so pitches and chords read clearly. (A sixth, BELL, was tried and taken out: six looked squished.)
- **Long patterns (advanced).** OCT- and OCT+ together turn them on (LONG PATTERNS ON); then KNOB 1 on the song's
  screen makes the pattern under the cursor 1, 2 or 4 bars (X2, X4 on its tiles). The editor and the tracks show a bar
  at a time, SELECT goes on into the next, and a mark under the pattern's tile says which bar. Off, nothing changes.
- **Two new sounds: SEAL and SAX.** SEAL is a ghostly sung "ah", each note scooped up into from a half step
  under, the kind of line mid-80s dance records played on a sampler; SAX is the e-sax of early-90s pop. Both come
  from a new kind of wave, drawn from a list of overtone levels measured from that kind of sound (no recording is in
  the firmware, only the numbers): AAH (two of it a little apart, with air) and REED; and a third, MUTE (a muted
  trumpet). Each note starts round (and, on REED, with a breath) and opens up. PRESETS finds them after SLIDE; your
  own sounds (MY 1 to 8) come after them. A new wave, VOX (a breathy saw shaped by a voice's resonances, BRIGHT
  picks the vowel), is there too.
- **A new sound: BOT.** A fuzzy, talking synth riff sound, from a new wave, SYNC: a saw made to start again with
  every cycle of the note while its own pitch sweeps up and settles (oscillator sync), with a square under it, through
  a fuzz. BRIGHT sets how far the sweep goes. PRESETS finds it after SAX.
- **Swing.** On the song screen KNOB 3 swings the song: SWING 1 (a little), 2 (a shuffle) or 3 (hard). The second
  eighth of each beat comes late, so hats on the eighths bounce; it shows under the tempo. Songs from before have none.
- **A siren, and a job for LFO.** On the sound screen LFO turns the wobble into a siren: slow (once a second) and
  wide (WOBBLE 7 swings a quarter of the pitch each way); LFO again turns it back. The WOBBLE column says SIREN while
  it is on. A new sound, SIREN, has it ready. Elsewhere LFO still opens the songs.
- **A bigger drum kit.** LO TOM, HI TOM, CRASH and RIDE join the six drums. The drum editor shows all ten as rows,
  cymbals at the top and the kick at the bottom, each with its picture; the white keys from F3 play them in turn.
  A new ready-made beat, FILL, ends each bar with the toms.
- Songs are kept as version 7. Songs from 0.1 and before open as they were, with PAD empty; songs kept with six
  tracks open without BELL; songs kept before BOT or before SIREN keep their own sounds (MY 1 to 8) by name.

## 0.1

The first release (2026-12-06), first run on a real FM-1 (newer flash chip, from the official V15).

- **Play along.** The last row of the lessons' screen: notes fall onto a keyboard drawn like the FM-1's, and you play
  each as it lands, in time with the music. Your own song (its LEAD falls, the rest plays) or one of five old tunes
  over a beat: TWINKLE, ODE TO JOY, JINGLE BELLS, MARY'S LAMB, FRERE JACQUES. The keys of the next notes glow; GOOD
  or MISS says how it went, and at the end how many you caught.
- **Ready-made beats.** In the note editor on the drums, KNOB 4 puts a beat in the pattern: ROCK, DISCO, FUNK, BOOM,
  ROBOT, MARCH, one after another as it turns (it keeps playing, so turn and listen). Turned back to the start, YOUR
  BEAT is the drums as they were; FX brings them back as well. The header shows the beat's name.
- **A scale for the song, so every key fits.** On the song screen KNOB 4 picks ALL, HAPPY (major pentatonic), SAD
  (minor pentatonic) or SPOOKY. With one, a key outside it plays the scale's note below it (played, step entry,
  recording, chords); the scale's keys glow and the editor's lighter rows are its notes.
- **Keep or throw away a take.** When recording stops, KEEP IT asks: SAVE keeps what was just recorded, FX throws all
  of it away (TRY AGAIN), so a muddled go needs no erasing. Anything else keeps it. A take is one undo a pattern, not
  one a note. RECORD A TUNE has the step SAVE KEEPS IT; throwing the take away goes back to the count-in.
- **The wave drawn**: on the sound's screen, beside the wave's name, two cycles of its shape in the track's colour
  (square, pulses, triangle, saws, the bells' FM shapes, the bass).
- **Pick the wave, keep your sounds.** On the sound's screen SELECT picks the wave under a sound, one of twelve
  (square, pulse, thin, soft, saw, saws, bell, glass, wood, pluck, organ, bass); the shape stays. SAVE there keeps the
  sound as MY 1 to MY 8, for every song (PRESETS finds them after the twenty); ARP held erases one. A sound with
  another wave, not kept, is called NEW. MAKE A SOUND has two more steps: SELECT PICKS A WAVE, SAVE KEEPS IT.
- The song keeps each track's wave and slide (`song_t` version 3). Songs kept before are read as they were
  (`tests/old_song_test.py`). Twirl for MustacheOS reads both.
- **EDIT again keeps the cursor where it is**, to try notes out: STAY shows at the bottom left, and on a pitched track a
  new key replaces the notes on that step (keys held together still make a chord). EDIT again: it moves on as before.
- **Chords.** In the note editor on BASS, LEAD or KEYS, KNOB 4 picks what a key puts in: single notes, or a HAPPY,
  SAD, POWER, DREAMY or SPOOKY chord on that note. The header names the chord and the small keyboard lights its notes.
- **The editor's cursor stops at step 16**: SELECT, and the step forward after a note, no longer go round to step 1.
- **MAKE A BEAT has a listen after each drum**: PLAY HEARS THE KICK, PLAY HEARS THE SNARE, PLAY HEARS THE BEAT,
  each followed by PLAY STOPS IT, so what each drum adds is heard on its own (ten steps, from six).
- **MAKE A BEAT shows where the hits go.** It said KICK ON 1 2 3 4 but not how to get from one beat to the next: a hit
  moves the cursor on by one, so pressing the kick again and again filled every step. Now each step of it draws an
  empty box where a hit still goes, and when the cursor is not on one the hint says SELECT TO A BOX.
- **A sweep for bugs** (random input and every lesson followed by its hints alone, in the prototype; firmware and
  prototype held to the same fixes):
  - MAKE A BEAT and MAKE A SONG could not start once every pattern of the song was used (NO EMPTY PATTERN, and no way
    on): now they open a new song in the next free place and start there.
  - RECORD A TUNE stuck on KEYS PLAY ALONG when the music was stopped or REC switched off: the hint now says the way
    back (PLAY COUNTS YOU IN, REC IS FOR RECORDING).
  - FIRST STEPS stuck on FX TAKES IT BACK when there was nothing to undo: FX now counts all the same.
  - PRESETS on the lessons' screen changed the pattern out of sight: it does nothing there now.
  - EDIT from the song opens the bar under the cursor (it opened whatever pattern was last on the tracks).
  - The song's header said 1 BARS.
  - The prototype let a track hold more than 64 notes in a pattern (the firmware stops at 64: PATTERN IS FULL).
  - The prototype's panel says what each knob does on the screen shown (SELECT, ALGORITHM, PRESETS), and the mouse
    wheel moves down a list when turned down.
  - Twirl for MustacheOS: why an instrument gave no songs (not running Twirl, no answer) was overwritten at once;
    it now stays on the screen until the instrument is unplugged or songs come.
- **The lessons' screen:** ALGORITHM moves up and down the list too (as SELECT does), and a lesson started there
  says its name on a white tile, so it is plain that it began. The count-in's tile clears any tile in the middle.
- **Twirl for MustacheOS** (`android/`), an Android app for the MustacheOS player: the FM-1 plugged in, its eight
  songs are backed up over USB MIDI (the backup already in the firmware), shown as tiles, played by the firmware
  itself built for the player, and saved to Music/Twirl for Spotify; a backup can be put back on the FM-1. Its own
  workflow builds the APK and plays the demo song start to end with the firmware as the app does.
- **A fifth lesson, RECORD A TUNE:** REC, PLAY counts a bar in, the keys along with it, stop, REC off, and PLAY to
  hear it back. The lessons' screen has narrower rows, so that six fit.
- **Four sounds whose pitch slides** into the note, twenty in all: ZAP and BOMB come down from two octaves up, fast
  and slowly; JUMP and SLIDE come up from an octave down, fast and slowly.
- **A song copied:** SEL on the songs' screen copies the song under the cursor into the next free place.
- **Eight songs.** LFO shows them, a tile each: its number, and its bars as small blocks in their patterns'
  colours. LFO again opens the one under the cursor; on a + it makes a new, empty song. ARP held there erases a
  song, and FX there brings the last one erased back. The song that is open and the lessons done are remembered
  when the FM-1 is switched off. Back to new erases all of them.
- **A count-in.** PLAY with REC on counts a bar in before the pattern starts: four clicks, the beat on a red tile.
  A click keeps the beat for as long as it records. A key a moment before the first beat lands on it.
- **Sounds to shape.** ENV opens the selected track's sound: its name and picture, and four columns for the four
  knobs. START is how fast a note comes in, RING how long it stays after it is let go, BRIGHT how dull or sharp it
  is, WOBBLE how much its pitch moves. Each track keeps its own shape, saved with the song.
- **Sixteen sounds** instead of five. The first five are as before; eleven more are the same five ways of making a
  sound, turned and shaped: GAME, HONK, MOON, UFO, HORN, BEES, STAR, XYLO, HARP, PIPES, TUBA. KNOB 3 goes through
  them as before; on the sound's screen PRESETS does. Choosing a sound sets the four knobs to where that sound
  starts from.
- **A fourth lesson, MAKE A SOUND:** open the sound, play it, pick another, then the four knobs one at a time with
  a key after each to hear what it did.
- The tests measure the sounds (`tests/sound_test.py`): each knob does what it is called, every sound sounds and
  stays under full scale, and no two measure alike. The workflow keeps `sounds.wav`, every sound played in turn.
- **Two more lessons.** MAKE A BEAT: a drum beat from nothing in an empty pattern, a kick on every beat, a snare on
  2 and 4, hats in between; the keys that play the drum asked for glow. MAKE A SONG: hear the song, copy a part,
  change the copy, add it to the end. GLO now shows the lessons; GLO again starts the one under the cursor.
- **Back to new:** ARP held while switching on, through the opening screen, brings the demo song back and the first
  lesson with it.
- **A lesson.** Twirl walks a new player through ten things to try: PLAY, stop, pick a track, open it, add a note,
  move along, undo, back, the song, play the song. The hint line says each one, its button blinks, a bar shows how
  far along. Nothing is locked while it runs. It starts with the FM-1 until it has been finished once; GLO starts
  it again or ends it.
- **Twirl's own look**, from its design system (`design/`): 16 colours, three bitmap faces, pictures for the tracks
  and the drums, the mark and an opening screen. Tracks have a colour each, patterns are lettered tiles, the cursor
  is white, the playhead green, recording red. Play, stop and record are shapes. A line at the bottom names the
  control that matters now, and a short word on a tile says what just happened. The step is 11 dots on every screen.
- The firmware and the prototype draw from the same tables (`tools/design_gen.py`), and the tests hold the
  firmware's still screens to the design dot for dot (`tests/look_test.py`).
- Drum hits in the tracks view use the design's drum pictures; the drum editor's rows have the larger ones and the
  drum's name.
- REC no longer shows a message: the red disc and the hint line say it. Some messages are shorter.
- **The tracker**, ported from the browser prototype: four tracks, eight patterns, a song of up to 16 bars; the
  tracks view, the piano-roll note editor and the song view; step entry and recording; five sounds and a drum kit;
  undo; saving to a slot. Built and run on the host only, not yet on an FM-1.
- The repository starts from Dinghy 0.6.1 ([zvenson/dinghy](https://github.com/zvenson/dinghy) at `14cda7a`), with
  its history.
- Twirl's name, its package identity (FM-1_928N), its own storage magic and its update screen (TWIRL, in green). The
  app file is `firmware/src/twirl.c`.
- Every push is built and tested on GitHub. A release publishes the FM-1 package only.
- The playable browser prototype of the tracker (`prototype/`) and its design notes (`docs/TWIRL-DESIGN.md`).
