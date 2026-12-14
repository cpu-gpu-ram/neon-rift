<p align="center"><img src="docs/images/icon.png" width="128" alt="Neon Rift icon"></p>

# Neon Rift

A twin-stick neon arena shooter, written in C++17 with [raylib](https://www.raylib.com). It runs natively on Linux and Android. All the art, sound effects and music are generated in code: the repo has no image or audio assets, only a font.

![Fighting the Warden](docs/images/desktop-boss.png)

## Download

**Android:** [`android/release/NeonRift-1.2.0.apk`](android/release/NeonRift-1.2.0.apk), also attached to the [latest release](../../releases/latest).

- Android 7.0 or newer, on arm64, armv7 or x86_64.
- Fully offline: the app requests **no permissions**, so it can't use the network.
- To install, send the APK to your phone (with LocalSend, for example), open it, and allow "install unknown apps" when asked.

**Linux:** build from source (below).

## Features

- **Five difficulty levels** (Settings, modelled on DOOM Eternal's): JUST HERE FOR THE GLOW, BURN ME BRIGHT (normal), ULTRA-NEON, OVERLOAD, and ULTRA-OVERLOAD, which gives you one life and no extra lives, so one death ends the run. Harder levels mean faster, more aggressive enemies, more of them, fewer lives and a bigger score multiplier (x0.5 up to x3).
- **Seven enemy types.** Splitting rocks, homing seekers, weavers that dodge your shots, gunners that charge and fire bursts, splitters that burst into minis, and gravity wells that bend you, your bullets and the background grid.
- **The Warden.** A boss every 5 waves. It has six armour plates and a shielded core that opens once three plates are destroyed. It cycles through four attack patterns (spiral, rings, aimed volleys, summons), enrages below 40% health, and returns tougher each time.
- **Twelve upgrades.** You choose one of three cards after waves 2, 5, 7, 10 and so on.
- **Scoring.** A combo multiplier goes up to x20. Collectable shards fill the overdrive meter. Pickups give weapon levels 1 to 5, shields, bombs and extra lives.
- **Effects.** Bloom, chromatic aberration on big hits, a spring-mass grid that ripples, screen shake, hit-stop and slow motion.
- **Sound.** Synthesised sound effects, plus a looping synth track whose layers mix in by game state.
- **High scores.** The top 5 are saved on the device.

| Desktop | Android |
|---|---|
| ![Title](docs/images/desktop-title.png) | ![Android title](docs/images/android-title.png) |
| ![Upgrade cards](docs/images/desktop-upgrade.png) | ![Android gameplay](docs/images/android-play.png) |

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

A bot plays the real game at a fixed 60 Hz timestep, once with keyboard input and once through the touch controls. It checks every entity for invalid positions, saves screenshots and prints a report. The exit code is 0 on pass and 2 on fail. Options: `--autotest SECONDS [--god] [--touch] [--wave N] [--shots DIR] [--seed N] [--diff 1-5]`.

Test results and every bug found so far are in [docs/BUG_REPORT.md](docs/BUG_REPORT.md).

## Layout

```
src/
  main.cpp        entry point, platform loop, input, autotest harness, icon renderer
  game.hpp/.cpp   game state, enemies, boss, upgrades, rules, world + HUD drawing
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
