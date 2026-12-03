# Changelog

Every Twirl release. Identity: FM-1_928Y for release 0.Y. The base's own history is in
[docs/DINGHY-CHANGELOG.md](docs/DINGHY-CHANGELOG.md).

## Unreleased

- **The tracker**, ported from the browser prototype: four tracks, eight patterns, a song of up to 16 bars; the
  tracks view, the piano-roll note editor and the song view; step entry and recording; five sounds and a drum kit;
  undo; saving to a slot. Built and run on the host only, not yet on an FM-1.
- The repository starts from Dinghy 0.6.1 ([zvenson/dinghy](https://github.com/zvenson/dinghy) at `14cda7a`), with
  its history.
- Twirl's name, its package identity (FM-1_928N), its own storage magic and its update screen (TWIRL, in green). The
  app file is `firmware/src/twirl.c`.
- Every push is built and tested on GitHub. A release publishes the FM-1 package only.
- The playable browser prototype of the tracker (`prototype/`) and its design notes (`docs/TWIRL-DESIGN.md`).
