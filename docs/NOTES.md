# Neon Rift: developer notes

Handoff notes from the laptop sessions, written 2026-12-15 at version 1.4.0. The README covers features and layout,
`docs/ANDROID.md` the Android port, and `docs/BUG_REPORT.md` every bug and test run.

## State

- **Done and released:** 1.0.0 to 1.4.0, each with a GitHub release and an APK in `android/release/`.
- **1.4.0 added:** space ambience (sound and backdrop, off during boss fights), the arcade menu with a Hall of Fame
  attract screen after 20 s idle, and high scores that keep difficulty and ship.
- **Half-done:** nothing. There was no unpushed game code on the laptop when this was written.
- **Known open bugs:** none recorded.

## Plugins (2026-12-17)

The owner wanted players to be able to make plugins, with a guide they can hand to their own AI. `docs/MODDING.md` is that
guide and also covers the loader for developers.

- `src/plugins.cpp`: text files in `plugins/<id>/` add `[ship]` and `[difficulty]` sections. `SHIPS` and `DIFFS` are now
  vectors with the built-in entries first; use `numShips()` and `numDiffs()`. A plugin ship has a `base` (one of the four
  built-in ships); gameplay code uses `shipKind(ship)`, and `newGame` scales it with the ship's multipliers.
- Plugins load before the settings and the profile. Tests, the benchmark and recordings only load folders named with
  `--plugins`. Switched-off plugins are listed in `neon_rift_plugins_off.txt`.
- Hangar: four ships a page with arrows, and a PLUGINS tab that toggles plugins (applies on the next start).
- `--check-plugins` prints the report before any window opens; exit code 1 if any section was skipped.
- `--diff` and `--ship` now accept plugin numbers (tiers 6 and up, ships 4 and up).
- Not checked: the Android build with plugins.

## World board and cloud builds (2026-12-19, 1.5.0)

The owner said "allow internet for neon-rift" and asked for a global leaderboard visible in the game and on the website.

- `src/online.cpp`: submit on run end and fetch the top 10, each on its own thread. Service, table and anti-cheat checks
  are in `docs/ONLINE.md`; the function's source is `server/neon-leaderboard/index.ts`.
- Title screen: WORLD button on the high-score panel opens the world board screen (name, online on/off, refresh).
  Game over shows the world rank.
- Android: `INTERNET` permission, `MainActivity.httpRequest`. Windows: links `-lwinhttp`.
- `.github/workflows/android.yml` builds the APK on GitHub (tag push or by hand). It can't use the laptop's key, so it
  attaches a cloud-signed APK plus an unsigned one; `android/sign-release.sh vX.Y.Z` on the laptop signs the unsigned one
  with the real key and swaps it into the release.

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

**Signing cloud builds with the real key:** run `android/upload-key-to-github.sh` once on the laptop. It stores the key as
encrypted repo secrets; `android.yml` then signs with it and fails if the key doesn't match older releases, so every
cloud release updates installed copies. Until then cloud builds use a throwaway key (see `android/sign-release.sh`).

**The real release key is on the owner's laptop** in `~/.config/neon-rift/` and must never be committed. If the key is
missing, `android/build.sh` silently creates a new one, and an APK signed with that key can't update an installed copy.
Since 1.5.0 a tag push also builds the APK on GitHub (`android.yml`) with a throwaway key, plus an unsigned copy; run
`android/sign-release.sh vX.Y.Z` on the laptop to replace the cloud-signed APK with one signed by the real key.

## Keep these true

- The only Android permission is INTERNET, for the optional world board. With ONLINE: OFF the game makes no requests.
  Everything else must keep working offline.
- Don't request MSAA on Android: it caused a black screen (bug 6).
- The phone version must be truly fullscreen, with crisp text.
- High-score files from before 1.4.0 have two columns and must keep loading.
- The test bot plays differently from a person. Check whether odd behaviour is the bot (bug 9) before changing the game.
- Log new bugs and test runs in `docs/BUG_REPORT.md`.

## Not verified

- How the difficulty tiers feel to a person. The wave 10 Warden may be too hard.
- Sound by ear, especially how loud the 1.4.0 ambience is.
- Frame rate on a real phone, and play with a real gamepad.
