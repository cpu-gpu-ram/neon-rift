# Neon Rift: bug report

Last updated 2026-12-13, version 1.1.0. The code is about 4,550 lines across 20 files in `src/`.

1.1.0 adds the menu system (settings, history, how to play, benchmark), separate boss code, an Android fullscreen activity with no black bars or nav bar, and a test-bot fix.

## Summary

| | |
|---|---|
| Compiler warnings (g++ `-Wall -Wextra`, NDK clang for 3 Android ABIs) | 0 |
| Sanitizer errors (clang ASan + UBSan, 10 simulated minutes) | 0 |
| Bugs found in testing | 9 |
| Bugs fixed | 9 |
| Known open bugs | 0 |
| Not testable here | 5 (listed below) |

## Test runs

| Run | Build | Mode | Result |
|---|---|---|---|
| 1 | desktop, first version | bot, god mode, 7 min | **FAIL.** Stuck on wave 2 (bug 1) |
| 2 | desktop | bot, god mode, 12 min | PASS. Wave 27, 5 bosses killed, 1,624 kills, 10 upgrades, about 540 fps uncapped |
| 3 | desktop + ASan/UBSan | bot can die, 10 min | PASS. 11 deaths, 2 game overs, 3 runs, high scores saved. No memory or undefined-behaviour errors |
| 4 | desktop | normal launch, real window | PASS |
| 5 | desktop, after splitting into modules | bot, god mode, 10 min, seed 42 | PASS. **Same score (872,610) and wave (23) as before the split**, so the refactor didn't change behaviour |
| 6 | desktop, `--touch` | bot plays through the touch controls, 5 min | PASS. Wave 13, 1 death; 16,958 frames firing, 16,946 moving, 40 dashes |
| 7 | Android APK on an Android 15 emulator | launch | **FAIL.** Black screen (bug 6) |
| 8 | Android APK, after fix | launch, tap, aim stick, Back, resume | PASS. Renders, fires, pauses, resumes, no crash |
| 9 | 1.1.0 desktop, old test bot | bot, from wave 1, 2 min, seeds 1-6 | **FAIL.** Seed 3 stalled with one Seeker left for 90+ s; seed 2 never reached wave 3 (bug 9) |
| 10 | 1.1.0 desktop, fixed bot | same seeds | PASS. Wave 3 cleared in 10-18 s on every seed, no stalls |
| 11 | 1.1.0 desktop, `make test` | bot 4 min + touch bot 2 min | PASS. Touch run reached wave 7 and beat the Warden |
| 12 | 1.1.0 APK on an Android 15 emulator | install, launch, menu, play, move stick | PASS. True fullscreen, crisp text, stick moves the ship, no crash |

I checked the screenshots from every run by eye.

## Bugs found and fixed

### 1. Weaver enemies could not be killed (high, blocked progress)
- **Symptom:** a wave never ended. One Weaver survived more than 5 minutes of fire.
- **Cause:** its bullet dodge had no cooldown, so it sidestepped every shot in a single stream.
- **Fix:** the dodge is now one sidestep impulse followed by a 1.3 s recovery.

### 2. Player ship drawn on the title screen (low, visual)
- **Cause:** the player was drawn whenever `alive` was true, and the default player is alive.
- **Fix:** the player isn't drawn in the title state.

### 3. Auto-pause could lock the game under Wayland (medium, risk)
- **Cause:** the game paused on every frame without focus, and some compositors misreport focus.
- **Fix:** it pauses only on the frame focus is *lost*.

### 4. Android build script ignored compile errors (medium, tooling)
- **Symptom:** a failed compile carried on to the link step, burying the real error.
- **Cause:** the files compile in parallel, and a bare `wait` doesn't report failed jobs.
- **Fix:** the script waits on each job's PID and stops at the first failure.

### 5. Missing Android header (build error)
- **Cause:** `AWINDOW_FLAG_*` lives in `<android/window.h>`.
- **Fix:** the include was added.

### 6. Black screen on Android (critical)
- **Symptom:** the app ran and audio started, but nothing was drawn.
- **Cause:** I requested 4× MSAA. The device had no multisampled EGL config, so `eglCreateWindowSurface` failed with `EGL_BAD_CONFIG`. Some real phones would hit the same failure.
- **Fix:** MSAA is no longer requested on Android. The bloom pass already smooths edges.
- **Found by:** running the APK on an emulator before release.

### 7. Touch hint label overlapped the HUD (low, visual)
- **Symptom:** the idle "MOVE" label sat on top of the POWER pips.
- **Fix:** stick labels are drawn above the sticks.

### 8. Wrong font licence file (legal)
- **Cause:** I first copied Arch's package licence file, which is Apache 2.0. The font file itself declares the SIL Open Font License 1.1.
- **Fix:** `assets/fonts/OFL.txt` is now the Noto project's own OFL text.

### 9. Test bot stuck chasing a Seeker (medium, test only)
- **Symptom:** in the autotest, around waves 2-3, the bot and the last Seeker chased each other in circles until the wave stalled.
- **Cause:** the bot aimed at where the Seeker *was*. The Seeker is fast and always moving, so every bullet missed.
- **Fix:** the bot now leads its shots (it aims where the enemy will be when the bullet arrives) and moves in closer when only one or two enemies are left. The autotest now also prints how long each wave took, so slow waves show up before they become stalls.
- **Note:** this was only in the test bot. Players were never affected.

## Not verified (needs a human or hardware)

1. **Feel and difficulty.** The second Warden (wave 10) killed the bot 11 times and may be too hard. The tuning is in `startBoss` and `updateBoss`.
2. **Audio by ear.** All the sound starts correctly on desktop and Android, but I can't listen to it.
3. **A real Android phone.** I tested on an emulator with a software GPU, so real frame rate and the feel of the touch controls are unmeasured. Only the x86_64 build was run. The arm64 and armv7 builds compiled and linked cleanly.
4. **Gamepad.** No controller was available.
5. **Fullscreen (F11)** on the KDE Wayland session.

## Notes

- Leak detection was turned off for the sanitizer run, because GPU drivers report their own allocations.
- Test runs save scores to `neon_rift_scores_test.txt`, so real high scores are never touched.
