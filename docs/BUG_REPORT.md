# Neon Rift: bug report

Last updated 2026-12-14, version 1.3.0. The code is about 5,100 lines across 22 files in `src/`.

1.3.0 adds the hangar (four ships: VECTOR, LANCE, NOVA, WRAITH), fifteen medals that unlock the new ships, and the Daily Rift (two rules a day, the same for everyone, with today's best and a streak). The goal is reasons to come back: something to unlock, something new every day.

1.2.0 adds a difficulty slider in Settings with five tiers modelled on DOOM Eternal's, from JUST HERE FOR THE GLOW up to ULTRA-OVERLOAD (one life, no extra lives, permadeath). The names are original. The structure and the one-life top tier follow DOOM Eternal.

1.1.0 adds the menu system (settings, history, how to play, benchmark), separate boss code, an Android fullscreen activity with no black bars or nav bar, and a test-bot fix.

## Summary

| | |
|---|---|
| Compiler warnings (g++ `-Wall -Wextra`, NDK clang for 3 Android ABIs) | 0 |
| Sanitizer errors (clang ASan + UBSan, 10 simulated minutes) | 0 |
| Bugs found in testing | 17 |
| Bugs fixed | 17 |
| Known open bugs | 0 |
| Not testable here | 5 (listed below) |

## Version 1.4.0

New: space ambience (audio layer + backdrop, both off during boss fights), arcade menu (header, attract Hall of Fame,
CRT overlay, credit blip), high scores keep difficulty and ship, history rows name the difficulty.

- 90 s autotest: PASS (wave 5, Warden reached, 0 deaths). Menu, history and boss screenshots checked by eye.
- Old two-column score files load and show as the default difficulty (tested with a hand-made file).
- APK 1.4.0 built (0 warnings in game code) and run on the emulator: menu, a run and game over, no crash.
- Bug 18 (fixed): on the history screen the colour legend was drawn on top of the RECENT RUNS heading.
- Needs a human: how loud the ambience feels on real speakers and phone speakers (it is mixed at 0.42 of the music level; not checked by ear).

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
| 13 | 1.2.0 desktop, each difficulty tier | bot, 150 s, seed 4, tiers 1-5 | PASS. Each tier starts with the right lives. On tier 5 the first death ends the run |
| 14 | 1.2.0 desktop, tiers 1 and 5 | bot, 150 s, seeds 1-3, new rule check (right tier, never more lives than allowed) | PASS, 6 of 6 |
| 15 | 1.2.0 desktop, god mode | kills in 100 s, seed 1 | Tier 1: 79, tier 2: 109, tier 5: 203. Harder tiers send more enemies, faster |
| 16 | 1.2.0 desktop, `make test` (default tier) | bot 4 min + touch bot 2 min | PASS. **Same scores as 1.1.0** (26,365 and 62,060), so the default tier is the unchanged game |
| 17 | 1.2.0 + clang ASan/UBSan | tiers 1 and 5, 2 min each | PASS. No memory or undefined-behaviour errors |
| 18 | 1.2.0 history and settings files | old 1.1.0 history lines, then new ones | PASS. Old lines load as normal difficulty; new lines save the tier; the difficulty setting saves and loads |
| 19 | 1.2.0 APK on an Android 15 emulator | install over 1.1.0, settings, drag slider to 5/5, play, force-stop, relaunch | PASS. Upgrades in place (same signing key), one life on tier 5, setting kept after restart, no crash |
| 20 | 1.3.0 desktop, every ship | bot, 150 s, seed 42 | PASS. **LANCE far ahead** (wave 10, Warden in 14 s, against VECTOR's wave 8 and 31 s), NOVA behind (bug 13) |
| 21 | 1.3.0, after tuning | bot, 150 s, seeds 7 and 99, every ship | PASS. Waves 6-10 for all four; LANCE still kills bosses fastest (18-25 s), which is its role |
| 22 | 1.3.0 Daily Rift | bot, from wave 15 until game over | PASS. Day record saved, DAILY DRIVER medal, game-over screen shows the daily line. **A 0-point run was announced as "new best today"** (bug 15) |
| 23 | 1.3.0 screenshots | menu walk with hangar, medals and daily screens | **Medal text overlapped a stat bar** on locked ship cards (bug 14); **the medal card covered the boss WARNING banner** (bug 16) |
| 24 | 1.3.0 `make test` | bot 4 min + touch bot 2 min | PASS |
| 25 | 1.3.0 + g++ ASan/UBSan | WRAITH on ULTRA-OVERLOAD; NOVA daily from wave 8; LANCE touch from wave 14 | PASS. No memory or undefined-behaviour errors |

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

### 10. Default slider label repeated its heading (low, visual)
- **Symptom:** the settings screen showed the heading DIFFICULTY directly above a row labelled "Difficulty".
- **Fix:** the row is now labelled "Level".

### 11. Difficulty name on the HUD was hard to read (low, visual)
- **Symptom:** in screenshots the tier name under the bombs was small and faint.
- **Fix:** it is now slightly larger and brighter.

### 12. README linked the old 1.0.0 APK (low, docs)
- **Fix:** the README now links 1.2.0 and describes the difficulty levels and the `--diff` test option.

### 13. LANCE was far stronger than the other ships (medium, balance)
- **Symptom:** in bot runs LANCE reached wave 10 and beat the Warden in 14 s. VECTOR reached wave 8 in 31 s.
- **Cause:** double damage on narrow shots: every bullet lands on one target, so it focuses one armour plate at a time.
- **Fix:** damage x1.3 (was x2), bullet speed 1150 (was 1250). NOVA got x0.85 damage (was x0.72). WRAITH's dash cut does 5x damage. Over two more seeds all four ships land in the same band.

### 14. Medal text overlapped a stat bar on locked ship cards (low, visual)
- **Fix:** taller cards, with room between the bars, the medal line and the button.

### 15. A 0-point Daily Rift was announced as "new best today" (low)
- **Cause:** the first run of a day is its best by definition, even at zero.
- **Fix:** it is still recorded, but only a score above zero is announced.

### 16. The medal card covered the boss WARNING banner (low, visual)
- **Fix:** the card now sits at the top left, under the score. The banners keep the centre.

### 17. Tests hung on a locked screen (test only)
- **Symptom:** `make test` hung before the first frame while the desktop session was locked.
- **Cause:** behind a lock screen X11 never reports a new window as visible, and GLFW waits for that in a loop.
- **Fix:** `NR_HIDDEN_WINDOW=1` creates the test window hidden. Rendering and screenshots still work.

### 18. Windows build failed: `localtime_r` doesn't exist there (medium, portability)

`meta.cpp` (Daily Rift date) and `settings.cpp` (history dates) called `localtime_r`, which MinGW doesn't have.
Fixed with `localTimeOf()` in `common.hpp`, which uses `localtime_s` on Windows. Found by cross-compiling.

### 19. Dying bosses strobed even with flashes turned off (medium, accessibility)

The boss death animation flickered between its colour and white about 8 times a second, and the
"Flashes on big hits" setting didn't cover it. Strobing in that range is what photosensitive players need gone.
With flashes off it now holds a steady blend (`strobe()` in `common.hpp`).

### Test tooling changes (not player-facing)
- `--diff 1-5` picks the difficulty for a test run. The autotest prints the tier and fails if a run has the wrong tier or more lives than the tier allows.
- God mode now counts the hits it absorbs and gives the same short grace period a respawn would. This stops one collision being counted many times.
- **Measurement note:** comparing deaths between tiers was misleading. On easy, the bot's 5 lives carry it into harder late waves, so it died more there than on normal. Hits absorbed in god mode were also too few to compare, because the bot dodges almost perfectly. Kills per minute was the measure that clearly showed the difference.

- `--palette 0-2` and `--no-flashes` set those options for a test run without touching the saved settings.

## Not verified (needs a human or hardware)

- The Windows .exe was cross-compiled and links, but hasn't been run on a real Windows PC yet.
- The colour-blind palettes are checked by simulation, not yet by colour-blind players.

1. **How each tier feels to a human.** The bot reacts instantly, so it can't judge whether ULTRA-NEON or OVERLOAD feel fair. The numbers are in the `DIFFS` table at the top of `src/game.cpp`.
1. **Feel and difficulty.** The second Warden (wave 10) killed the bot 11 times and may be too hard. The tuning is in `startBoss` and `updateBoss`.
2. **Audio by ear.** All the sound starts correctly on desktop and Android, but I can't listen to it.
3. **A real Android phone.** I tested on an emulator with a software GPU, so real frame rate and the feel of the touch controls are unmeasured. Only the x86_64 build was run. The arm64 and armv7 builds compiled and linked cleanly.
4. **Gamepad.** No controller was available.
5. **Fullscreen (F11)** on the KDE Wayland session.

## Notes

- Leak detection was turned off for the sanitizer run, because GPU drivers report their own allocations.
- Test runs save scores to `neon_rift_scores_test.txt`, so real high scores are never touched.
