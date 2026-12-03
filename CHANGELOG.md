# Changelog

Every Twirl release. Identity: FM-1_928Y for release 0.Y. The base's own history is in
[docs/DINGHY-CHANGELOG.md](docs/DINGHY-CHANGELOG.md).

## Unreleased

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
