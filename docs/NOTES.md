# Neon Rift: developer notes

Handoff notes from the laptop sessions, written 2026-12-15 at version 1.4.0. The README covers features and layout,
`docs/ANDROID.md` the Android port, and `docs/BUG_REPORT.md` every bug and test run.

## State

- **Done and released:** 1.0.0 to 1.4.0, each with a GitHub release and an APK in `android/release/`.
- **1.4.0 added:** space ambience (sound and backdrop, off during boss fights), the arcade menu with a Hall of Fame
  attract screen after 20 s idle, and high scores that keep difficulty and ship.
- **Half-done:** nothing. There was no unpushed game code on the laptop when this was written.
- **Known open bugs:** none recorded.

## Build and test

- C++17 and raylib. The laptop uses Arch's raylib 6.x. The Android script clones raylib 6.0 itself.
- `make`, then `make test`. After a system raylib upgrade run `make clean && make`, or the old binary fails to load.
- Quick run: `NR_HIDDEN_WINDOW=1 ./neon_rift --autotest 90 --shots shots`. Exit code 0 is a pass, 2 is a fail.
- `NR_HIDDEN_WINDOW=1` stops tests hanging behind a locked screen. It still needs a display server, so a headless
  machine needs something like Xvfb plus software OpenGL (not tried yet).
- `./neon_rift --record OUT.mp4` records the trailer (needs ffmpeg). Add `NR_BROLL=1` for longer devlog footage.

## Where to tune things

- Difficulty tiers: the `DIFFS` table in `src/game.cpp`.
- Bosses: `startBoss` and `updateBoss`.
- Ships, medals and Daily Rift rules: `src/meta.cpp`.

## Releasing

1. Change the version in `src/menu.cpp` (`VERSION`) and in `android/AndroidManifest.xml` (`versionCode` and `versionName`),
   and the APK link in the README.
2. Run `android/build.sh`, then make a GitHub release with the APK attached.

**The release must be signed on the owner's laptop.** The signing key is outside the repo in `~/.config/neon-rift/` and must
never be committed. If the key is missing, `android/build.sh` silently creates a new one. An APK signed with that key
can't update an installed copy, so never publish an APK built on another machine.

## Keep these true

- The app asks for no Android permissions, so it stays offline.
- Don't request MSAA on Android: it caused a black screen (bug 6).
- The phone version must be truly fullscreen, with crisp text.
- High-score files from before 1.4.0 have two columns and must keep loading.
- The test bot plays differently from a person. Check whether odd behaviour is the bot (bug 9) before changing the game.
- Log new bugs and test runs in `docs/BUG_REPORT.md`.

## Not verified

- How the difficulty tiers feel to a person. The wave 10 Warden may be too hard.
- Sound by ear, especially how loud the 1.4.0 ambience is.
- Frame rate on a real phone, and play with a real gamepad.
