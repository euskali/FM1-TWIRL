# Firmware handoff

Everything the FM-1 firmware needs to draw TWIRL, as numbers. All coordinates are LCD pixels with the origin at the top left; a rectangle is x, y, width, height.

## Where things are

- Design system: https://claude.ai/artifact/HgibdN3WHNX1MKEN3q4GV3 (artifact slug `871ddc54-5750-4b2c-8ae0-aece92f77dee`).
- Artboards are the cards under Components: `TracksScreen`, `NotesPitchedScreen`, `NotesDrumScreen`, `SongScreen`, `StatesScreen`, `StyleSheet`, `Mark`, `Icon`, `DrumIcon`, `QuickReferenceCard`, and the parts `Lane`, `NoteBlock`, `Cursor`, `Playhead`, `PatternBlock`, `Toast`. The page has one link; cards are found by name.
- `project/firmware/twirl-lcd.json`: palette, layout numbers, the three bitmap faces glyph by glyph, all icons and both marks, as rows of `#` and `.`.
- `project/components/bundle.js`: the reference renderer (`window.Twirl`). Each screen is a list of rectangle, line, pixel and bitmap calls that ports one for one. `project/renderer.md` lists the calls.
- Assets › Screens: every state as a 240 × 240 PNG (and 960 × 960) to diff against the framebuffer: `tracks`, `notes-pitched`, `notes-drum`, `song`, `state-recording`, `state-toast`, `state-empty`, `state-boot`.
- Assets › Icons: `twirl-icons-24.png`, `twirl-drum-icons-11.png`, `twirl-drum-icons-22.png`. Assets › Marks: `twirl-mark-32`, `twirl-mark-64`. Assets › Print: `twirl-quick-card.pdf`.

## Hard rules

- 240 × 240, RGB565, no touch. Draw only filled rectangles, 1 px lines, single pixels and 1-bit bitmaps.
- No gradients, shadows, transparency, blur or anti-aliasing. Corners are square or stepped 1 or 2 px.
- Stepped rectangle, 1 px: rect(x+1, y, w−2, h) and rect(x, y+1, w, h−2). 2 px: rect(x+2, y, w−4, h), rect(x+1, y+1, w−2, h−2), rect(x, y+2, w, h−4).
- No on-screen buttons. One cursor, one hint line.

## Palette: 16 colours

| Index | Token | Hex | RGB565 | Role |
| --- | --- | --- | --- | --- |
| 0 | `ground` | #000000 | 0x0000 | screen ground |
| 1 | `surface` | #141414 | 0x10A2 | lanes, white-key rows |
| 2 | `outline` | #2A2A2A | 0x2945 | beat lines, empty slots |
| 3 | `text-2` | #9A9A9A | 0x9CD3 | hint, labels, stop |
| 4 | `text` | #F2F2F2 | 0xF79E | text, cursor |
| 5 | `play` | #3BD36E | 0x3E8D | play, playhead, OK |
| 6 | `warn` | #F5B335 | 0xF586 | warning toasts |
| 7 | `record` | #FF5C5C | 0xFAEB | record, erase |
| 8 | `lilac` | #D6BAFF | 0xD5DF | Drum track · pattern E |
| 9 | `sky` | #4A9EFF | 0x4CFF | Bass track · pattern G |
| 10 | `pink` | #FF59C6 | 0xFAD8 | Lead track · pattern A |
| 11 | `aqua` | #29E7F7 | 0x2F3E | Keys track · pattern C |
| 12 | `cobalt` | #1059C6 | 0x12D8 | pattern B |
| 13 | `berry` | #BD1C6B | 0xB8ED | pattern D |
| 14 | `teal` | #00716B | 0x038D | pattern F |
| 15 | `grape` | #9418E7 | 0x90DC | pattern H |

- Tracks: Drum `lilac`, Bass `sky`, Lead `pink`, Keys `aqua`. A track is a bar, notes and a name.
- Patterns: A `pink`, B `cobalt`, C `aqua`, D `berry`, E `lilac`, F `teal`, G `sky`, H `grape`. A pattern is a solid tile with its letter.
- Text on `play`, `warn`, `record` and the bright four is `ground`. Text on `cobalt`, `berry`, `teal`, `grape` is `text`.
- White (`text`) is the cursor. Green (`play`) is the playhead and the bar playing. Red (`record`) is recording.

## Fonts: three 1-bit faces, capitals and digits only

| Face | Baked from | Line | Cap height | Baseline row | After each glyph | Space | Characters |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `display` | Unbounded 700 at 32 px | 32 | 24 | 28 | 3 px | 10 px | A–Z 0–9 # + - . : ! ? |
| `small` | Atkinson Hyperlegible 700 at 18 px | 16 | 12 | 14 | 2 px | 6 px | A–Z 0–9 # + - . : ! ? / , ' & ( ) |
| `tiny` | hand-set 5 × 7, after Martian Mono | 8 | 7 | 7 | 1 px | 6 px | A–Z 0–9 # + - : . / ! ? |

- `display` and `small` are proportional: advance = glyph width + the gap. `tiny` is fixed at 6 px.
- Text position is the top left of the line box. Glyph tables are in `twirl-lcd.json` under `faces`.
- Widths to plan with, in `display`: pattern letters A–H are 22 to 30 px, digits 23 to 27 (1 is 14), W the widest letter at 43. In `small`: SNARE is 61, DRUM 51.

## Layout grid

- Header band y 0–31. Body from y 36. Hint line y 224–239, text from x 4.
- Gutter x 0–62. Grid lines at x = 63 + 11 × step; beat lines at x 63, 107, 151, 195, 239. A block starts at x = 64 + 11 × step and is 11 × length − 1 wide.
- Lanes: 240 × 38 at y 36, 76, 116, 156.
- Note grid: y 36–202. Pitched: 12 rows of 14 (block 13 tall). Drum: 6 rows of 28.

## Parts

- **Pattern tile.** Stepped rectangle in the pattern colour, letter centred: x + (w − letter width) / 2, y + (h − line) / 2, rounded down. 40 × 32 and 56 × 40 use `display` and 2 px corners; 14 × 20 uses `small` and 1 px corners.
- **Cursor.** 2 px `text` frame; the four outer corner pixels are `ground`.
- **Step cursor**, column c: fill rect(64 + 11c, 36, 10, 167) `outline` under the notes; then a 1 px `text` frame x 63 + 11c to 74 + 11c, y 35 to 203; then a foot rect(64 + 11c, 205, 11n − 1, 3) where n is the note length, clipped at step 16.
- **Playhead**, step s, x = 63 + 11s: cap rect(x − 2, 32, 6, 3), line rect(x, 35, 2, h). `play`, or `record` while recording.
- **Transport.** Play: 20 columns from x 214, column i is 24 − 2 × floor(i × 12 / 20) tall, centred on y 4–27, `play`. Stop: 2 px stepped rect(214, 6, 20, 20) `text-2`. Record armed: 16 px disc at 184, 8 (113, 8 on Notes, none on Song), each row centred, row widths 6 10 12 14 14 16 16 16 16 16 16 14 14 12 10 6, `record`.
- **Toast.** Tile w = text width + 24, centred on the screen (x and y rounded down). A word up to 204 px wide is `display` on a tile 48 tall; longer text is `small` on 32. First a 2 px stepped `ground` rectangle 2 px larger all round, then the 2 px stepped tile, then the text in `ground` at x + 12. Tile colour: `play` done, `text` a value, `warn` a warning, `record` erased.
- **Hint.** `small` at 4, 224: the control's name in `text`, the rest in `text-2`.
- **Recording border.** While playing with REC on: 2 px `record` frame round the whole screen, drawn after everything but the toast.

## Screens

**Tracks** (HOME)
- Pattern tile at 0, 0, 40 × 32. Tempo in `display` at 48, 0, `text`; BPM in `tiny` at the pen position, y 21, `text-2`. Transport at the right.
- Each lane at y: rect(0, y, 240, 38) `surface`; rect(0, y, 6, 38) track colour; name in `small` at 10, y + 11 (`text-2`, or `text` when selected); beat lines 38 tall in `outline`.
- Drum hit: rect(64 + 11s, y + 1 + (5 − drum) × 6, 10, 5). Drums 0–5 are kick, tom, snare, clap, hat, open; kick is the bottom row.
- Pitched note: 4 tall, top edge at round(y + 31 − (pitch − base) / span × 28), where span = max(7, highest − lowest) and base = (lowest + highest) / 2 − span / 2 over the notes in that lane. A track at level 0 draws its notes in `text-2`.
- Selected lane: cursor frame at 0, y, 240 × 38. Playhead through all lanes, line height 160.
- Song strip: tile i at 15i, 198, 14 × 20. Under the bar playing: rect(15i + 1, 220, 12, 2) `play`.
- Hint: EDIT OPENS <TRACK>.

**Notes, pitched** (EDIT on Bass, Lead, Keys)
- rect(0, 0, 6, 32) track colour; track name in `small` at 10, 0 `text`; sound name at 10, 16 `text-2`. Pattern tile at 67, 0. Note name in `display`, right edge at x 238: `text` for the note under the cursor, else the last key in `text-2`.
- Rows from y 36, top row is the highest pitch. White-key rows: rect(64, y, 175, 13) `surface`. Black-key rows stay `ground`.
- Mini keyboard: rect(0, 36, 60, 167) `text-2`. Each black-key row: rect(0, y, 36, 13) `ground` and a line at y + 6 from x 36 to 59. Where two white-key rows meet (E–F, B–C): a `ground` line across x 0–59 in the gap between them. The readout note's key fills with the track colour. Each C has its name in `tiny` at 46, y + 3 in `ground`.
- Note: 1 px stepped block at 64 + 11s, 36 + (top − pitch) × 14, 13 tall. A note above the window: rect(x, 36, 10, 2); below: rect(x, 201, 10, 2).
- Window top = highest note + floor((11 − range) / 2) when the pattern's range fits 12 rows, else the highest note.
- Beat numbers 1–4 in `tiny` at 66 + 44b, 211 `text-2`. Step number, two digits, `small`, right edge at 58, y 206. Playhead line height 169.
- Hint: KEYS ADD NOTES.

**Notes, drum** (EDIT on Drum)
- Same header, with KIT as the second line. Readout: drum name in `small`, right edge 238, y 8, with its 24 px icon ending 4 px left of the name, at y 4, in `lilac`.
- Rows from the top: open, hat, clap, snare, tom, kick. Rows 0, 2, 4: rect(64, y, 175, 27) `surface`.
- Row head: 24 px icon at 2, y + 1; name in `tiny` at 30, y + 10; both `text-2`, or `text` for the drum under the cursor.
- Hit: 1 px stepped block at 64 + 11s, y + 4, 10 × 19. Hint: KEYS ADD HITS.

**Song** (SEQ)
- SONG in `display` at 0, 0. Tempo and "BPM" in `small`, right edge 202, y 0. Below it at y 16: playing, the bar as 6/12 in `text` with BAR in `tiny` ending 3 px left of it at y 23; stopped, "12 BARS" in `text-2`. Transport at the right.
- Slot i: x = 2 + 60 × (i mod 4), y = 36 + 46 × floor(i / 4), 56 × 40. Filled: pattern tile with the slot number in `tiny` at x + 3, y + 3. First free slot: 1 px `text-2` frame with stepped corners and + in `display` centred. Later slots: 1 px `outline` frame.
- Cursor: frame at x − 2, y − 2, 60 × 44. Bar playing: rect(x + 8, y + 42, 40, 3) `play`.
- Hint: PRESETS CHANGES IT, or PRESETS ADDS A BAR on the free slot.

**States**
- Recording: the border, the red disc, a `record` playhead, hint REC PLAY THE KEYS with REC in `record`.
- Toast: SAVED on `play`, over any screen.
- Empty pattern: lanes with no notes; hint EDIT TO ADD NOTES.
- Boot: 64 px mark at 88, 44; TWIRL in `display` centred on x 120 at y 122; the four track icons (24 px) at 54 + 36i, 168 in their track colours; MUSTACHEOS in `tiny` centred at y 224 in `text-2`.

## Icons

- 24 × 24, one ink, 18 of them: `drum` `bass` `lead` `keys` (tracks), `beep` `flute` `buzz` `bell` (sounds), `kick` `snare` `clap` `tom-high` `tom-mid` `tom-low` `hat` `hat-open` `crash` `ride` (kit). Rows are in `twirl-lcd.json` under `icons`.
- The six drums also come at 11 × 11 and 22 × 22, below. Stacked three high in a 38 px lane: 11 px icons at y + 1, y + 13, y + 25. Each 12 px band covers two hit rows, so the left icon is the lower row and the right icon the upper: kick and tom at the bottom, snare and clap, hat and open at the top.

11 × 11:

```
kick         tom          snare        clap         hat          hat-open   
...#####...  ...........  ...........  ....#.....#  .....#.....  .....#.....
..#######..  ..#######..  ..#######..  ..#.#.#..#.  .....#.....  ..#######..
.###...###.  .#########.  .#########.  ..#.#.#....  ..#######..  ###########
.##.###.##.  .#.......#.  .#.......#.  ..#.#.#....  ###########  .....#.....
.##.###.##.  .#########.  .#########.  ..#####..##  ###########  .....#.....
.##.###.##.  .#########.  .#########.  #.#####....  ..#######..  ###########
.###...###.  .#########.  ..#######..  ##.####....  .....#.....  ..#######..
..#######..  .#########.  ...#...#...  .######..#.  .....#.....  .....#.....
...#####...  .#########.  ..#.....#..  ..#####...#  .....#.....  .....#.....
..#.....#..  ..#######..  .#.......#.  ...###.....  .....#.##..  .....#.##..
.#.......#.  ...........  #.........#  ...###.....  ..#######..  ..#######..
```

22 × 22:

```
kick                    tom                     snare                 
.......########.......  ......................  ......................
.....############.....  ......................  ......................
.....############.....  .....############.....  .....############.....
...################...  ...################...  ...################...
...#####......#####...  ...################...  ...################...
..#####........#####..  ..##################..  ..##################..
..####...####...####..  ..##..............##..  ..##..............##..
..####..######..####..  ..##..............##..  ..##..............##..
..####..######..####..  ..##################..  ..##################..
..####..######..####..  ..##################..  ..##################..
..####..######..####..  ..##################..  ..##################..
..####...####...####..  ..##################..  ...################...
..#####........#####..  ..##################..  ...################...
...#####......#####...  ..##################..  .....############.....
...################...  ..##################..  ......###....###......
.....############.....  ..##################..  ......##......##......
......##########......  ..##################..  ....###........###....
.......########.......  ...################...  ...###..........###...
....###........###....  ...################...  ..###............###..
...###..........###...  .....############.....  .###..............###.
..###............###..  ......................  ###................###
..##..............##..  ......................  ##..................##

clap                    hat                     hat-open              
........##..........##  ..........##..........  ..........##..........
........##.........###  ..........##..........  .........####.........
....##..##..##....###.  ..........##..........  .....############.....
....##..##..##....##..  .........####.........  ...################...
....##..##..##........  .....############.....  ######################
....##..##..##........  ...################...  ######################
....##..##..##........  .####################.  .........####.........
....##..##..##........  ######################  ..........##..........
....##########....####  ######################  ..........##..........
....##########....####  .####################.  .........####.........
##..##########........  ...################...  ######################
##...#########........  .....############.....  ######################
###...########........  .........####.........  ...################...
.###..########........  ..........##..........  .....############.....
.#############....##..  ..........##..........  .........####.........
...###########....###.  ..........##..........  ..........##..........
...###########.....###  ..........##..........  ..........##..........
.....########.......##  ..........##..........  ..........##..........
.....########.........  ..........##...##.....  ..........##...##.....
......######..........  .........###..####....  .........###..####....
......######..........  ....##############....  ....##############....
.......####...........  ....#############.....  ....#############.....
```
