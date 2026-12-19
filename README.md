<p align="center"><img src="docs/images/icon.png" width="128" alt="Neon Rift icon"></p>

# Neon Rift

A twin-stick neon arena shooter, written in C++17 with [raylib](https://www.raylib.com). It runs natively on Linux and Android. All the art, sound effects and music are generated in code: the repo has no image or audio assets, only a font.

![Fighting the Warden](docs/images/desktop-boss.png)

## Download

**Android:** the APK is attached to the [latest release](../../releases/latest). (1.4.0 and older are also in [`android/release/`](android/release/).)

- Android 7.0 or newer, on arm64, armv7 or x86_64.
- Works offline. Since 1.5.0 the app's only permission is **internet**, used for the optional world board (below); switch it off on the world board screen and the game never touches the network.
- To install, send the APK to your phone (with LocalSend, for example), open it, and allow "install unknown apps" when asked.

**Windows:** a zip with `neon_rift.exe` is built by the "Windows build" GitHub Action (Actions tab > Windows build > Run workflow), and is attached to each new release. Unzip it and run `neon_rift.exe`; keep the `assets` folder next to it.

**Linux:** build from source (below).

## World board

The best runs from every player, live. The same board is in the game (title screen → **WORLD**) and on the website.

![Neon Rift world board](https://jqserahvqwrqwwrhyllv.supabase.co/functions/v1/neon-leaderboard?format=svg)

Normal runs from wave 1 are sent when they end (not the Daily Rift, tests or god mode). Your pilot name is picked at random the first time; change it on the world board screen. How the board works and the checks it makes against fake scores: [docs/ONLINE.md](docs/ONLINE.md).

## Features

- **Four ships** in the hangar. VECTOR is the all-rounder. LANCE fires narrow, piercing, heavy shots and tears bosses apart. NOVA fans out two extra bullets at every power level. WRAITH dashes twice as often and cuts through what it dashes into, but has one life fewer. Each new ship is unlocked by a medal.
- **Fifteen medals** to chase: reach wave 20, hold a x10 multiplier, clear a wave without a hit, wipe 30 bullets with one bomb, beat all four bosses, and more. A card pops up when you earn one.
- **The Daily Rift.** A run with two rules that change every day and are the same for everyone, such as GLASS CANNON, SWARM, RICOCHET or LAST LIFE. It keeps today's best, your recent days and how many days in a row you've played.
- **Five difficulty levels** (Settings, modelled on DOOM Eternal's): JUST HERE FOR THE GLOW, BURN ME BRIGHT (normal), ULTRA-NEON, OVERLOAD, and ULTRA-OVERLOAD, which gives you one life and no extra lives, so one death ends the run. Harder levels mean faster, more aggressive enemies, more of them, fewer lives and a bigger score multiplier (x0.5 up to x3).
- **Plugins.** Drop a folder of plain text files into `plugins/` to add your own ships and difficulty tiers, no coding needed. **Hangar → Plugins** switches them on and off and shows anything that was skipped. The full guide, written so you can hand it to your own AI and say "make me a plugin", is [docs/MODDING.md](docs/MODDING.md). An example is in `plugins/example-prism-pack`.
- **Seven enemy types.** Splitting rocks, homing seekers, weavers that dodge your shots, gunners that charge and fire bursts, splitters that burst into minis, and gravity wells that bend you, your bullets and the background grid.
- **Four bosses**, one every 5 waves in turn, each returning tougher (MK 2, MK 3...) after all four have been beaten:
  - **The Warden** has six armour plates and a shielded core that opens once three plates are destroyed. It cycles through spirals, rings, aimed volleys and summons, and enrages below 40% health.
  - **The Coil** lunges and constricts. Break its glowing body nodes, then hit the head.
  - **The Prism** sweeps lasers and laser grids, and takes full damage only while it vents.
  - **The Hive** is shielded by drones that dive at you, and fires mortars that burst into rings.
- **Twelve upgrades.** You choose one of three cards after waves 2, 5, 7, 10 and so on.
- **Scoring.** A combo multiplier goes up to x20. Collectable shards fill the overdrive meter. Pickups give weapon levels 1 to 5, shields, bombs and extra lives.
- **Effects.** Bloom, chromatic aberration on big hits, a spring-mass grid that ripples, screen shake, hit-stop and slow motion.
- **Comfort and accessibility** (Settings). Screen shake from 0 to 100%. "Flashes on big hits" off removes the white flashes, the colour split and the strobing of a dying boss. **Colours** has two colour-blind palettes, red-green and blue-yellow; each was chosen by simulating that kind of colour blindness and pushing apart the colours that were hardest to tell apart.
- **Sound.** Synthesised sound effects, plus a looping synth track whose layers mix in by game state. A space ambience (drone, drifting pad, solar wind, distant twinkles) plays on the menus and between boss fights.
- **Space backdrop.** Drifting stars in three layers, slow nebula clouds and the odd shooting star behind the grid. It fades out while a boss is on screen.
- **Arcade cabinet menu.** 1UP and HI-SCORE header, FREE PLAY, CRT scanlines, and a Hall of Fame attract screen when the menu is left alone.
- **High scores.** The top 5 are saved on the device, each with the difficulty and ship it was set on, plus your Daily Rift results and medals. The history list shows every run's difficulty too.

| Desktop | Android |
|---|---|
| ![Title](docs/images/desktop-title.png) | ![Android title](docs/images/android-title.png) |
| ![Upgrade cards](docs/images/desktop-upgrade.png) | ![Android gameplay](docs/images/android-play.png) |
| ![Hangar](docs/images/desktop-hangar.png) | ![Daily Rift](docs/images/desktop-daily.png) |

## Controls

| Action | Keyboard / mouse | Gamepad | Touch |
|---|---|---|---|
| Move | WASD or arrows | Left stick | Left thumb, anywhere on the left |
| Aim + fire | Mouse + left click or Space | Right stick | Right thumb, fires while pushed |
| Dash (brief invulnerability) | Shift or right click | A or LB | DASH |
| Bomb (clears all bullets) | E | B | BOMB |
| Overdrive (meter full) | F or middle click | Y | OVER |
| Pause | P or Esc | Start | Pause button or Back |
| Fullscreen / mute | F11 / M | | |

## Building

### Linux

```
sudo pacman -S raylib        # tested with raylib 6.0
make
./neon_rift                  # add --touch to try the phone controls with the mouse
```

### Android

```
./android/build.sh           # → android/release/NeonRift-<version>.apk
```

You need the Android SDK (`platforms;android-35`, build-tools) and NDK under `~/Android/Sdk`, plus a JDK. There's no Gradle: the script compiles raylib and the game into one native library inside a `NativeActivity`. On first run it creates a signing key in `~/.config/neon-rift/`. Back that key up, because updates must be signed with the same one. See [docs/ANDROID.md](docs/ANDROID.md).

## Testing

```
make test
```

A bot plays the real game at a fixed 60 Hz timestep, once with keyboard input and once through the touch controls. It checks every entity for invalid positions, saves screenshots and prints a report. The exit code is 0 on pass and 2 on fail. Options: `--autotest SECONDS [--god] [--touch] [--wave N] [--shots DIR] [--seed N] [--diff N] [--ship N] [--daily] [--plugins DIR]`. Plugin tiers follow the five built-in ones (6 and up) and plugin ships follow the four built-in ones (4 and up). `./neon_rift --check-plugins --plugins DIR` checks plugins without opening a window (exit code 1 if anything was skipped).
`--ship` flies a ship even if it is still locked, and `--daily` makes the bot's runs Daily Rifts. On a machine whose screen is
locked, set `NR_HIDDEN_WINDOW=1`: X11 never shows a new window behind a lock screen, and the test would wait for it.

Test results and every bug found so far are in [docs/BUG_REPORT.md](docs/BUG_REPORT.md).

## Layout

```
src/
  main.cpp        entry point, platform loop, input, autotest harness, icon renderer
  menu.hpp/.cpp   every menu screen: title, hangar, daily rift, settings, history, help, benchmark
  game.hpp/.cpp   game state, enemies, boss, upgrades, rules, world + HUD drawing
  meta.hpp/.cpp   ships, medals, Daily Rift rules, and the saved profile
  gfx.hpp/.cpp    text, neon drawing, ripple grid, bloom post-processing (GLSL 330 / GLSL ES 100)
  audio.hpp/.cpp  synthesised sound effects and the layered music loop
  touch.hpp/.cpp  on-screen twin-stick controls
  bot.hpp/.cpp    the test bot
  platform.*      the few desktop/Android differences (storage, assets, app lifecycle)
  common.*        math, colours, random numbers
assets/fonts/     Noto Sans Bold (SIL OFL 1.1)
android/          manifest, launcher icons, build script, release APK
docs/             Android notes, bug report, screenshots
```

## Licence

The code is MIT licensed (see [LICENSE](LICENSE)). The bundled Noto Sans font is under the SIL Open Font License 1.1.
