# Twirl's look

Twirl is drawn as its design system has it. The design system is kept outside this repository (a Claude Design
artifact, "TWIRL"); what the firmware needs from it is here.

| File | What it is |
| --- | --- |
| `twirl-lcd.json` | The design system's hand-over file: the 16 colours, the layout numbers, the three bitmap faces glyph by glyph, the icons and the mark, as rows of `#` and `.`. **The source of everything drawn.** |
| `firmware-handoff.md` | The design system's own notes for the firmware: every screen as coordinates. Kept as it came. |
| `screens/*.png` | What each screen must be, 240 x 240, a dot a pixel. Drawn by the prototype (`tools/proto_shots.py`). |
| `licenses/` | The SIL Open Font License notices of the fonts the faces are baked from. |

## How it reaches the screen

```
design/twirl-lcd.json
   └─ tools/design_gen.py ──> firmware/src/twirl_art.h          (the firmware's tables)
                         └──> prototype/index.html, ART block    (the prototype's)
prototype/index.html
   └─ tools/proto_shots.py ──> design/screens/*.png              (what the screens must be)
firmware, on the host (tests/scripts/look.txt)
   └─ tests/look_test.py: its screens against design/screens, dot for dot
```

The prototype draws as the design system's reference renderer does: checked dot for dot on its eight reference
states when this was brought in (2026-12-03), all the same but for the drum lane below. The firmware draws as the
prototype does, call for call, and the workflow fails when a still screen differs by a single dot.

To change the look: change `twirl-lcd.json` (or the drawing, in the prototype and in `twirl.c` alike), then

```sh
python3 tools/design_gen.py      # the tables
python3 tools/proto_shots.py     # what the screens must be (needs Playwright)
```

and push: `tests/look_test.py` says whether the firmware followed.

## The rules, in short

- 240 x 240, no touch. Only filled rectangles and one-ink bitmaps; no gradient, shadow, blend or curve. A corner is
  square, or stepped by one or two dots.
- Sixteen colours, none added. Five neutrals and three signals from MustacheOS: green is play and done, amber a
  warning, red record and erase. Four bright colours are the tracks (drum lilac, bass sky, lead pink, keys aqua);
  those and four deep ones are the patterns A to H.
- A track is a bar, its notes and its name. A pattern is a solid tile with its letter. Only patterns are tiles.
- White is you (the cursor). Green is the music (the playhead, the bar that plays). Red is recording.
- Three faces, capitals and digits only: `display` (32-dot line, Unbounded 700), `small` (16, Atkinson
  Hyperlegible 700), `tiny` (8, hand-set 5 x 7). Never scaled.
- A step is 11 dots: a line slot of one, a block of ten, from x = 64. The same on the tracks and in the editor, so a
  note never moves sideways between them.
- One cursor, one hint line that names the control as the panel prints it, then two or three plain words.
- A toast is the result in a word or two on a solid tile: SAVED, TEMPO 104, CLEARED LEAD.
- Play is a green triangle, stop a grey square, record a red disc: shapes, not words.

## Where Twirl departs from the hand-over

- **Drum hits on the tracks screen are pictures, not bars** (decided 2026-12-03). The hand-over draws a hit as a
  10 x 5 bar in one of six rows. Twirl draws the design's 11 x 11 picture of the drum instead, in three bands at y + 1, y + 13 and y + 25
  (kick and tom low, snare and clap, the hats high), so a child sees which drum it is without learning which row
  is which. A second drum of one band on a step takes the next free band; a fourth on one step is a dot.
- **The bigger kit** (2026-12-14): the note editor's drums are ten rows of 16 (the hand-over: six of 28), each named
  by the 11 x 11 picture and the name in the tiny face. LO TOM, HI TOM, CRASH and RIDE got 11 x 11 pictures drawn in
  the style of the first six (and their 22 x 22 doubles, unused), added to `twirl-lcd.json`; their 24 x 24 pictures
  are the design's own and show at the top right.
- **The songs' screen and the count-in are Twirl's own** too (docs/TWIRL-DESIGN.md): tiles as on the song screen,
  taller, a song's bars as small blocks in the pattern colours, the open one's number on a white block (white is
  you); the count-in's beat on the red toast tile (red is recording).
- **The sound's screen is Twirl's own** and not in the hand-over (docs/TWIRL-DESIGN.md lays it out): the editor's
  header with the sound's name in the display face and its picture, and four columns of eight stepped blocks for the
  four knobs. Every preset sound has its own 24 x 24 picture: the design's four sound icons and the bass's, and
  nineteen more drawn in the same bold, one-ink style (a gamepad for GAME, a crescent for MOON, a robot head for BOT,
  and so on; `icons.labels` in `twirl-lcd.json` names each). A sound changed into NEW, or one of MY 1..8, shows the
  picture of the engine it is made with.
- The words of most toasts, and of one hint (REC PRESS PLAY, when REC is on and nothing plays), are Twirl's, in
  the design's voice.
- **The lessons are Twirl's own** and not in the hand-over: their hints, in the hint line's form; the bar at y 222
  (2 dots tall, a piece a step with 2 dots between, across x 1 to 238: green done, white now, outline to come);
  and the LESSONS screen (the title in the display face, a row a lesson laid out as a lane, but 29 dots tall on a
  pitch of 31 so that six fit: a 6-dot bar, outline or green once done, the name, DONE in green at the right, the
  cursor round the row).
