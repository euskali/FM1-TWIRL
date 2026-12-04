# Licensing

Twirl is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

Twirl is built on [Dinghy](https://github.com/zvenson/dinghy) by zvenson (0.6.1), which is under the same licence;
everything below the first row of the table is Dinghy's own account of who made what, kept as it was.

## Who made what

| | |
| --- | --- |
| Twirl: the app `firmware/src/twirl.c` (in place of Dinghy's `dinghy.c`; its `sine()`, pitch table, text helpers and the shape of its main loop are Dinghy's), the Twirl settings in `tools/build.py`, `tests/scripts/twirl.txt`, the changes to the tests and the workflow, `README.md`, `CHANGELOG.md`, `ROADMAP.md`, `fmhub.json`, `docs/TWIRL-DESIGN.md`, `docs/twirl-*.png`, `docs/card.png`, `prototype/`; the look: `design/` (but for `design/licenses/`), `firmware/src/twirl_art.h`, `tools/design_gen.py`, `tools/proto_shots.py`, `tests/look_test.py`, `tests/scripts/look.txt`, `lesson.txt`, `beat.txt`, `songl.txt`, `soundl.txt`, `recl.txt`, `songs.txt`, `rec.txt`, `keep.txt`, `keep2.txt`, `new.txt`, and in `tests/host.c` the storage kept between runs (`DINGHY_STORE`); Twirl for MustacheOS: `android/` (but for the fonts in `android/app/src/main/res/font/` and the Gradle wrapper), `.github/workflows/android.yml`; the sounds' tests: `tests/sound_test.py`, `tests/perf_count.py`, `tests/scripts/sound.txt`, `sounds.txt`, `perf-pipes.txt`, `perf-bees.txt` | Copyright (C) 2026 euskali |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The SMK-37 board layer: `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `firmware/src/smk_wheel.h`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_wheel_test.c`, `smk_pkg_test.py` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37` (the reference port of the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit) |
| The TRS MIDI IN `firmware/src/midi_uart.c` | Felucca's, as sloopDX carries it, with the ring read by content from Felucca [Salt] 0.9-salt14 by ChanceTheMaker (found by keremimo) |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson (from OberVave, the Firmware Hub's look); the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| From OberVave: the storage (blobs, slots), `LCD_IDLE`, the SMK-37 wiring of `platform.c`, `store.h`, the pad event queue in `smk_input.h`, `tests/smk_flash_test.c`, `tests/run_tests.sh`, the CI workflow | Copyright (C) 2026 zvenson |
| From OberVave (0.6): `firmware/src/kit_clock.h` (the MIDI clock lock), `kit_midi.h`, `kit_backup.h`, `kit_link.h`, `kit_mirror.h` and the mirror hooks in `lcd.c`, `MIDI_RT_HOOK` in `usb.c` and `midi_uart.c`; `tests/clock_sync_test.py`, `tests/backup_test.c` | Copyright (C) 2026 zvenson; the backup asked for by dmochen (zvenson/obervave#15) |
| The app `firmware/src/dinghy.c` (not in this repository: `twirl.c` took its place and keeps the parts named above), the wiring `platform.c`, the host mode `tests/`, the docs | zvenson |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| The screen mirror: `firmware/src/screen_mirror/` (`screen_mirror.c`, `.h`), Copyright (c) 2026 Patrick F. Kellogg, for his [FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) app | MIT | `firmware/src/screen_mirror/LICENSE` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| Unbounded 700 (Copyright 2022 The Unbounded Project Authors), baked at 32 px into Twirl's `display` face: the glyph tables in `design/twirl-lcd.json`, `firmware/src/twirl_art.h` and `prototype/index.html` | SIL OFL 1.1 | `design/licenses/OFL-Unbounded.txt` |
| Atkinson Hyperlegible 700 (Copyright 2020 Braille Institute of America, Inc.), baked at 18 px into Twirl's `small` face, in the same three files | SIL OFL 1.1 | `design/licenses/OFL-AtkinsonHyperlegible.txt` |
| Martian Mono (Copyright 2020 The Martian Mono Project Authors): Twirl's `tiny` face is hand-set after it, and the prototype's page loads it, Unbounded and Atkinson Hyperlegible from Google Fonts | SIL OFL 1.1 | `design/licenses/OFL-MartianMono.txt` |
| The fonts of Twirl for MustacheOS, as MustacheOS bundles them: `android/app/src/main/res/font/` (Unbounded, Atkinson Hyperlegible, Martian Mono, whole) | SIL OFL 1.1 | `design/licenses/` (the three files above) |
| The Gradle wrapper: `android/gradlew`, `gradlew.bat`, `gradle/wrapper/gradle-wrapper.jar` (Gradle Inc.) | Apache-2.0 | <https://github.com/gradle/gradle> |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## The name and the mark

Dinghy's logo (the designburg signet, all rights reserved, not under the GPL) marks Dinghy itself and is not in this
repository.

Twirl's mark (headphones over a face with a twirled mustache, of the MustacheOS family) is by euskali. The firmware
draws it, so its dots are in the source (`design/twirl-lcd.json`, `firmware/src/twirl_art.h`, the prototype) and
come under the GPL with the rest: an unchanged Twirl may be passed on as it is, name and mark included.

The name and the mark stand for this project. For what euskali added (the first row of the table above), these
terms apply on top of the GPL, as its section 7 allows:

- **A changed version is marked as different** (section 7c): give it another name than Twirl and another mark than
  Twirl's, and say that it is based on Twirl.
- **No trademark rights** (section 7e): nothing here grants a right under trademark law to the names "Twirl" and
  "MustacheOS" or to the Twirl mark.

Twirl is free and is meant to stay free. The GPL lets anyone pass it on, also for money, but only with its source
and under this same licence, so nobody can make it theirs alone.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37" and "MKE-P37"
belong to their owners. Neither Dinghy nor Twirl is made or endorsed by them.
