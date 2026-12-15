#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Dinghy's host tests (no hardware). Run from the repo root after building, the SMK-37 first, the FM-1 last
# (both boards write the same build/ intermediates; the tests expect the FM-1 binaries):
#   BOARD=smk37 sh build.sh; BOARD=smk37 MODEL=elite sh build.sh; BOARD=smk37 MODEL=mke sh build.sh; sh build.sh
#   sh tests/run_tests.sh
# The FM-1 app on the host (tests/run_host.sh), MIDI and the SMK-37 on the host (tests/scripts), the flash map, the
# update path (ota.c, the loader, tools/fm1_install.py; from the fm1-to-smk37 kit's reference layer,
# genkigenki/sloop-fm1 smk37) and the packages.
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"   # (fm1pkg_make.py: the SDK files of a package)
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

[ -f build/twirl.fwsc ] || { echo "run ./build.sh first"; exit 1; }

run "FM-1 app on the host: the default script plays, screens and sound" sh tests/run_host.sh
run "SMK-37 app on the host: the default script" env BOARD=smk37 sh tests/run_host.sh
run "FM-1 MIDI in: USB, the TRS jack, a clock (the notes play the selected track, the clock runs the transport)" sh tests/run_host.sh tests/scripts/midi.txt
run "Twirl: the tracks, the editor, the drums, the song, a copy undone, a recorded kick, the save" sh tests/run_host.sh tests/scripts/twirl.txt
run "Twirl's look, baked: the firmware's tables and the prototype's are what design/twirl-lcd.json gives" python3 tools/design_gen.py --check
run "Twirl's wave pictures: the firmware's and the prototype's are what tools/wave_pics.py gives" python3 tools/wave_pics.py --check
run "Twirl's table waves (MUTE, REED, AAH, CLAV): the firmware's tables and the prototype's overtones are what tools/tab_waves.py gives" python3 tools/tab_waves.py --check
run "Twirl's look, drawn: the screens that stand still (tests/scripts/look.txt)" sh tests/run_host.sh tests/scripts/look.txt
run "Twirl's look, held: those screens against design/screens, dot for dot" python3 tests/look_test.py
for s in lesson beat songl soundl recl mine bassl tunel songs rec new fullbeat chords stay take scale swing siren kit accent sndpics mute songpic grooves along long; do   # the eight lessons gone through, every step done as it asks;
                                                           # the songs; the count-in; back to new
    run "Twirl, tests/scripts/$s.txt: gone through on the host" sh tests/run_host.sh tests/scripts/$s.txt
    run "Twirl, tests/scripts/$s.txt: what it shows on the way against design/screens, dot for dot" python3 tests/look_test.py $s
done
# switched off and on: three runs that share what is saved (the host keeps it in a file between them); MY 1, kept
# in the first, is still there in the second; and the song of the first, kept as a build before waves kept it, reads the same
rm -f "$OUT/store.bin"
run "Twirl kept, 1: a lesson gone through, a sound shaped (tests/scripts/soundl.txt)" env DINGHY_STORE="$OUT/store.bin" sh tests/run_host.sh tests/scripts/soundl.txt
run "Twirl kept, 2: off and on: both still there; a new song made and left open (keep.txt)" env DINGHY_STORE="$OUT/store.bin" sh tests/run_host.sh tests/scripts/keep.txt
run "Twirl kept, 2: its screens against design/screens, dot for dot" python3 tests/look_test.py keep
run "Twirl kept, 3: off and on: that song is open, the first beside it (keep2.txt)" env DINGHY_STORE="$OUT/store.bin" sh tests/run_host.sh tests/scripts/keep2.txt
run "Twirl kept, 3: its screen against design/screens, dot for dot" python3 tests/look_test.py keep2
run "Twirl kept: songs kept by earlier builds (versions 3 and 2) read as they were, screens and sound alike (old_song_test.py)" python3 tests/old_song_test.py "$OUT/store.bin"
rm -f "$OUT/store.bin"
run "Twirl's voice test: FX held while switching on; 24 voices, the drums, another sound (tests/scripts/voicetest.txt)" sh tests/run_host.sh tests/scripts/voicetest.txt
run "Twirl's swing, played: a hat on every step, SWING 2 (tests/scripts/swing.txt)" sh tests/run_host.sh tests/scripts/swing.txt
run "Twirl's swing, timed: the second eighth of each beat late, the sixteenths either side half as late" python3 tests/swing_test.py
run "Twirl's kit, played: the ten drums one after another (tests/scripts/kit.txt)" sh tests/run_host.sh tests/scripts/kit.txt
run "Twirl's kit, heard: each sounds, the toms low to high, the cymbals ring" python3 tests/kit_test.py
run "Twirl's accents, played: a LOUD kick and a plain one (tests/scripts/accent.txt)" sh tests/run_host.sh tests/scripts/accent.txt
run "Twirl's accents, heard: the LOUD kick half as loud again" python3 tests/accent_test.py
run "Twirl's sounds, played: a note at each end of each knob, then every sound (tests/scripts/sound.txt)" sh tests/run_host.sh tests/scripts/sound.txt
run "Twirl's sounds, measured: the knobs do what they are called, every sound sounds, no two are alike" python3 tests/sound_test.py
run "MIDI clock sync: locked to a master for 5 minutes, no drift (kit_clock.h)" python3 tests/clock_sync_test.py
$CC -Ifirmware/hal -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c
run "backup over SysEx: HELLO, READ, ERASE, WRITE, DONE, the region guard (kit_backup.h)" "$OUT/backup_test"
run "the backup page (web/backup.html): back up and put back, against a pretend FM-1 (web_backup_test.mjs)" node tests/web_backup_test.mjs

$CC -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_flash_test" tests/smk_flash_test.c
run "SMK-37 flash map: settings, blobs, owner tag, slots in the store; never the head, BTIF/USRTRIM, USR, key_mac" "$OUT/smk_flash_test"
$CC -o "$OUT/smk_wheel_test" tests/smk_wheel_test.c
run "SMK-37 pitch wheel: the bend is back to 0 at rest, however slowly the wheel was moved" "$OUT/smk_wheel_test"

$CC -o "$OUT/ota_test" tests/ota_test.c
run "M-UPGRADE entry (FM-1)" "$OUT/ota_test" build/twirl.fwsc
head -c 60000 build/twirl.bin > "$OUT/old_app.bin"
python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
$CC -o "$OUT/ldr_screen_test" tests/ldr_screen_test.c
run "update loader's screen (from Skiff): UPDATE MODE, WRITING and its bar, UPDATE FAILED" "$OUT/ldr_screen_test" "$OUT"
$CC -o "$OUT/ldr_test" tests/ldr_test.c
run "update loader (FM-1): other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/twirl.fwsc

# SMK-37: the OTA staging and the loader windows on SMK-layout packages (made here from the FM-1 binaries: only the
# layout and the protocol are under test), then the real SMK packages
python3 tools/fm1pkg_make.py --board smk37 build/twirl.bin build/loader/ota.bin "$OUT/smk_new.fwsc" >/dev/null
python3 tools/fm1pkg_make.py --board smk37 "$OUT/old_app.bin" build/loader/ota.bin "$OUT/smk_old.fwsc" >/dev/null
run "SMK-37 package layout (fm1pkg_make --board smk37): PRCT 0x9D000, stock region table" \
    python3 tests/smk_pkg_test.py "$OUT/smk_new.fwsc" "SMK-37 Pro_900"
$CC -DBOARD_SMK37=1 -o "$OUT/ota_test_smk" tests/ota_test.c
run "M-UPGRADE entry, SMK-37 Pro (staging 0xBB000, parm ota-SMK-37 Pro_016)" "$OUT/ota_test_smk" "$OUT/smk_new.fwsc"
for m in 1 2; do
    $CC -DBOARD_SMK37=1 -DT_MODEL=$m -o "$OUT/ota_test_smk_m$m" tests/ota_test.c
    run "M-UPGRADE entry, SMK-37 model $m (1 Elite, 2 MKE-P37): identity and parm under its name" "$OUT/ota_test_smk_m$m" "$OUT/smk_new.fwsc"
done
$CC -DBOARD_SMK37=1 -o "$OUT/ldr_test_smk" tests/ldr_test.c
run "update loader, SMK-37: app area 0x4000-0x9CFFF, protected ranges untouched" "$OUT/ldr_test_smk" "$OUT/smk_old.fwsc" "$OUT/smk_new.fwsc"
found=0
for m in ":SMK-37 Pro_99" "-elite:SMK-37 Elite_99" "-mke:MKE-P37_99"; do
    for f in build/twirl*-smk37${m%%:*}.fwsc; do
        [ -f "$f" ] || continue
        found=1
        v=$(echo "$f" | sed -n 's/.*twirl-[0-9]\.\([0-9]\).*/\1/p'); v=${v:-0}
        run "SMK-37 package $f: layout, identity ${m#*:}$v, the loader marker" python3 tests/smk_pkg_test.py "$f" "${m#*:}$v"
    done
done
[ "$found" = 1 ] || echo "(no SMK-37 packages in build/: BOARD=smk37 sh build.sh first)"

run "installer (tools/fm1_install.py): FM-1 and SMK-37, install and the update-mode resume check the model" python3 tests/install_test.py

[ "$fail" = 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$fail"
