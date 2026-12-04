# Twirl for MustacheOS

The FM-1's songs on the MustacheOS player (the HiFi Walker G7 running the MustacheOS kiosk, or any Android 9+
device). Package `com.uskali.twirl`.

- **Plug the FM-1 in** (USB-C to USB-C): the app opens, backs up all eight songs over USB MIDI and shows them. It
  uses the backup that is already in the firmware (`firmware/src/kit_backup.h`, Twirl's letters `TW`), so nothing on
  the FM-1 changes and the FM-1 keeps playing as ever.
- **Tap a song to hear it.** The sound is made by the Twirl firmware itself: `firmware/src/twirl.c` with the
  computer harness of the tests (`tests/host.c`), built by the NDK for the player and run with the backup as its
  storage and a script that opens the song and presses PLAY. What comes out is what the FM-1 sends over USB, so it
  sounds as on the FM-1 and follows every change to the sounds with no second copy to keep in step.
- **Save to Spotify** writes the song as `Music/Twirl/Twirl song N.m4a` (AAC). A song shorter than half a minute
  goes round until it is (Spotify lists local files over 20 s). In Spotify: Settings > Local Files > *Show audio
  files from this device*, then Your Library > Local Files.
- **Grown-ups:** long-press the status line at the bottom: the backups (the last 30 that differ) and *Put these songs
  back on the FM-1*, which first backs up what is on it now.

Songs without the FM-1: the last backup stays on the player, so the songs can be heard and saved any time.

## Inside MustacheOS

MustacheOS locks the player to Spotify. For Twirl to run, MustacheOS (SpotKiosk) needs these changes, made on
2026-12-03 in its project folder, with the files as they were and the whole change as a patch in
`_before-twirl/`:

- `Kiosk.TWIRL` (`com.uskali.twirl`) on the lock-task list beside Spotify, never hidden, allowed to write
  Music/Twirl; Spotify allowed to read it (Local Files).
- The home screen: a *My songs* tile under the Spotify tile when Twirl is installed, and *twirl ok* on the status
  line.
- An FM-1 (any USB MIDI instrument) plugged in opens Twirl, whatever is on the screen.

Without them the kiosk hides the app and it cannot start. Build and install MustacheOS as ever
(`.\tools\update.ps1`); the policy is applied again because the version changes.

## Build and install

GitHub builds it on every push (`.github/workflows/android.yml`): the artifact `twirl-mustache` has the signed APK
and `demo-song-as-played.wav`, the first-day demo song as the app plays it.

On a computer: Android Studio's JDK 21, the SDK with the NDK `29.0.14206865` (SDK Manager > SDK Tools > NDK, side by
side; the build compiles the firmware with it), then in `android/`: `gradlew assembleRelease`. Install over USB with
MustacheOS's USB debugging allowed (Maintenance):

    adb install -r twirl-mustache-NNNN.apk

The APK is signed with `keystore/twirl.jks` (in the repo while it is private; move it to a secret before it is
public). Every update must be signed with the same key.

## Not known yet

Whether the G7's USB-C port can be the host for the FM-1 (USB OTG), and whether it has Android's MIDI service
(`android.software.midi`): the status line says *no midi on this player* when it does not. Without either, the app
cannot reach the FM-1 (bringing a backup file over another way is not built yet). Whether MustacheOS's lock lets the
"open Twirl for this USB device?" question through is not known either; if it does not, the *My songs* tile opens
the app and it finds the FM-1 by itself.
