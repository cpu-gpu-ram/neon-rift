# Making plugins for Neon Rift

This guide explains how to add your own **ships and difficulty tiers** to Neon Rift. You don't need to know how to code.
A plugin is a folder of plain text files, and the game reads it when it starts.

The guide is written so a person can follow it, and also so you can give the whole file to an AI assistant (ChatGPT,
Claude, Gemini, or any other) and say "make me a plugin for this game". See [Asking an AI to make a plugin](#asking-an-ai-to-make-a-plugin).

Contents:

1. [Quick start](#quick-start)
2. [Where plugins go](#where-plugins-go)
3. [How a plugin folder looks](#how-a-plugin-folder-looks)
4. [The file format](#the-file-format)
5. [plugin.txt: about your plugin](#plugintxt-about-your-plugin)
6. [[ship]: a new ship](#ship-a-new-ship)
7. [Drawing a ship's shape](#drawing-a-ships-shape)
8. [[difficulty]: a new difficulty tier](#difficulty-a-new-difficulty-tier)
9. [Testing your plugin](#testing-your-plugin)
10. [Turning plugins on and off in the game](#turning-plugins-on-and-off-in-the-game)
11. [Rules](#rules)
12. [Asking an AI to make a plugin](#asking-an-ai-to-make-a-plugin)
13. [Reference tables](#reference-tables)
14. [What plugins can't do yet](#what-plugins-cant-do-yet)
15. [For developers: how the loader works](#for-developers-how-the-loader-works)

---

## Quick start

1. Find the `plugins` folder next to the game (see [Where plugins go](#where-plugins-go)). Make it if it isn't there.
2. Copy the example plugin `plugins/example-prism-pack` and rename the copy, for example to `my-first-pack`.
3. Open `my-first-pack/plugin.txt` in any text editor (Notepad, TextEdit, VS Code). Change the ship names: every ship
   and tier needs a name that isn't already in the game.
4. Start the game. Your ships are in the **Hangar** (use the arrows to page through the ships). Your difficulty tiers
   are at the end of the **Level** slider in **Settings**.
5. If something doesn't show up, open **Hangar → Plugins**. It says what was skipped and why.

---

## Where plugins go

The game looks in these folders when it starts, and loads every plugin folder inside them:

| Where | Folder |
|---|---|
| Linux and Windows | `plugins/` next to the game's program file |
| Android | the app's data folder, in `plugins/` (you need a file manager that can reach app data, or a PC with `adb`) |
| Any computer, for testing | any folder you name with `--plugins FOLDER` |

**Hangar → Plugins** lists the folders the game looked in on your device when no plugin is installed.

If two folders hold a plugin with the same folder name, only the first one is loaded.

---

## How a plugin folder looks

```
plugins/
  my-first-pack/          <- one folder per plugin. The folder name is the plugin's id.
    plugin.txt            <- required: who made it, plus any [ship] or [difficulty] sections
    ships.txt             <- optional: more sections (any name ending in .txt)
    readme.txt            <- optional: notes for people. The game never reads readme.txt.
```

- `plugin.txt` must exist, or the folder is skipped.
- Every other `.txt` file in the folder is read too, in alphabetical order, except `readme.txt`. You can put everything
  in `plugin.txt`, or split it into files. Both work the same.
- Use lowercase letters, digits and `-` for the folder name, like `glass-ships-2`.

---

## The file format

The files are plain text. Each line is one of these:

```
# A line starting with # is a comment. The game ignores it.

[ship]                 <- a section: everything below it, up to the next [section], describes one ship
name = PRISM           <- a setting: key = value
damage = 1.4           # comments can also go at the end of a line
```

Details:

- Spaces around `=` don't matter. Keys are not case sensitive. Names are turned into CAPITALS.
- Each `[ship]` or `[difficulty]` section makes **one** thing. Repeat the section to make more.
- Any setting you leave out keeps a sensible default (for ships, the behaviour of the `base` ship).
- Numbers outside the allowed range are clamped to the nearest allowed value, and a warning is shown.
- Unknown keys are ignored, with a warning. Unknown sections are skipped, with an error.
- A section with a real problem (no name, a name already used, a broken shape) is skipped completely. The rest of the
  plugin still loads, and **the game never crashes because of a plugin**.
- Use plain text (UTF-8). Stick to English letters, digits and simple punctuation in names; the game's font may not have
  other characters.

---

## plugin.txt: about your plugin

Start `plugin.txt` with a `[plugin]` section:

```
[plugin]
name = Prism Pack
author = Your Name
version = 1.0
description = Two ships and one difficulty tier.
game_version = 1.4
```

| Key | What it is | Limit |
|---|---|---|
| `name` | What the Plugins tab shows. Defaults to the folder name. | 32 characters |
| `author` | Who made it. | 32 characters |
| `version` | Your plugin's version, any text like `1.0` or `2.1b`. | 12 characters |
| `description` | One or two sentences. | 200 characters |
| `game_version` | The Neon Rift version you made it for. For people only; the game doesn't check it yet. | |

---

## [ship]: a new ship

A plugin ship **flies like one of the four built-in ships** (its `base`), then scales that: harder hits, faster
flying, a quicker dash, more or fewer lives. You also give it its own name, colour and outline.

The base decides the guns and the special move:

| Base | Guns | Special |
|---|---|---|
| `VECTOR` | A fan that widens with weapon power | none: the all-rounder |
| `LANCE` | Narrow, fast, heavy shots | every shot pierces one enemy |
| `NOVA` | Two extra bullets at every power level, in a wide fan | each bullet hits softer |
| `WRAITH` | Like VECTOR | dashes twice as often and cuts through what it dashes into; one life fewer |

```
[ship]
name = PRISM
role = Glass cannon
description = Flies like VECTOR but hits much harder. Fragile: one life fewer.
base = VECTOR
color_r = 255
color_g = 140
color_b = 230
shape = 24,0; -10,-16; -4,0; -10,16
damage = 1.4
fire_delay = 1.1
lives = -1
```

| Key | What it does | Allowed | Notes |
|---|---|---|---|
| `name` | The ship's name | 1 to 12 characters | **Required.** Must not match a ship already in the game. |
| `role` | The short line under the name in the hangar | up to 18 characters | |
| `description` | The sentence on the hangar card | up to 110 characters | |
| `base` | The built-in ship whose guns and special it uses | `VECTOR`, `LANCE`, `NOVA`, `WRAITH` | Defaults to VECTOR. |
| `color_r`, `color_g`, `color_b` | The ship's neon colour (red, green, blue) | 0 to 255 each | Defaults to the base ship's colour. Bright colours glow best. |
| `shape` | The outline, 3 to 6 points | see [Drawing a ship's shape](#drawing-a-ships-shape) | Defaults to the base ship's outline. |
| `damage` | Bullet damage, times the base ship's | 0.5 to 2 | 1.4 = 40% harder hits. |
| `fire_delay` | Time between shots, times the base ship's. **Higher fires slower.** | 0.5 to 2 | 0.8 = 25% more shots per second. |
| `speed` | Flying speed, times the base ship's | 0.8 to 1.25 | |
| `dash_cooldown` | Time between dashes, times the base ship's. **Higher dashes less often.** | 0.4 to 2 | |
| `lives` | Lives added to (or taken from) the difficulty tier's lives | -2 to 2 | A run always starts with at least 1 life. |
| `bar_power`, `bar_spread`, `bar_speed`, `bar_dash` | The four bars on the hangar card | 1 to 5 | Display only. Set them to match your stats honestly. |
| `unlock` | A medal the player must earn to fly it, or `none` | a medal name, see [Medals](#medals) | Defaults to open from the start. |

**Balancing tips:**

- Every strength should cost something. PRISM hits 40% harder, so it fires a bit slower and has one life fewer.
- `damage` and `fire_delay` multiply together. `damage = 1.5` with `fire_delay = 0.7` is more than twice the damage per
  second of the base ship, which breaks the game.
- High scores remember the ship, so a ship that's far stronger than the built-in ones makes the board meaningless.

---

## Drawing a ship's shape

The shape is 3 to 6 corner points, joined in order and back to the first, drawn as a glowing outline.

- Write each point as `x,y`, and separate points with `;`, like `24,0; -10,-16; -4,0; -10,16`.
- **The ship points along +x** (to the right). The point with the biggest x is the nose.
- Keep every number between -32 and 32. The built-in ships are about 40 units long and 30 wide.
- The nose must reach at least x = 10.
- Go round the outline in one direction, without the lines crossing.

The built-in shapes, to start from:

| Ship | Shape |
|---|---|
| VECTOR | `22,0; -14,-13; -7,0; -14,13` |
| LANCE | `28,0; -4,-6; -14,-12; -8,0; -14,12; -4,6` |
| NOVA | `18,0; -2,-17; -14,-15; -8,0; -14,15; -2,17` |
| WRAITH | `24,0; 2,-6; -16,-15; -6,0; -16,15; 2,6` |

Sketch it on squared paper first: put the nose on the right, the tail on the left, and read the corners off.

---

## [difficulty]: a new difficulty tier

A difficulty tier sets lives, enemy speed and numbers, and the score multiplier. Plugin tiers come after the five
built-in ones on the **Level** slider in Settings. Any key you leave out keeps the value of BURN ME BRIGHT, the normal
tier.

```
[difficulty]
name = SLOW BURN
description = Fewer, slower enemies and 4 lives. A gentle warm-up. Score x0.75
color_r = 120
color_g = 200
color_b = 255
lives = 4
respawn_shield = 3
enemy_speed = 0.9
enemy_bullet_speed = 0.9
enemy_count = 0.9
score = 0.75
extra_lives = 1
```

| Key | What it does | Allowed | Built-in tiers, easiest to hardest |
|---|---|---|---|
| `name` | The tier's name | 1 to 22 characters | **Required.** |
| `description` | The line under the slider | up to 80 characters | Say the score multiplier, like the built-in tiers do. |
| `color_r`, `color_g`, `color_b` | The tier's colour | 0 to 255 each | |
| `lives` | Lives at the start of a run | 1 to 9 | 5, 3, 3, 2, 1 |
| `respawn_shield` | Seconds of invulnerability after losing a life | 0.5 to 6 | 3.5, 2.5, 2, 1.6, 1.6 |
| `enemy_speed` | Enemy movement, turning and fire rate | 0.5 to 1.6 | 0.8, 1, 1.12, 1.25, 1.25 |
| `enemy_bullet_speed` | Enemy bullet speed | 0.5 to 1.6 | 0.8, 1, 1.12, 1.25, 1.25 |
| `enemy_count` | Enemies per wave | 0.4 to 2.5 | 0.8, 1, 1.15, 1.3, 1.3 |
| `score` | Every point is multiplied by this | 0.1 to 5 | 0.5, 1, 1.5, 2, 3 |
| `extra_lives` | 1: +1 life pickups and the Spare hull upgrade exist. 0: they don't. | 0 or 1 | 1, 1, 1, 1, 0 |

A game can have up to 16 tiers. The Daily Rift always uses the normal tier, whatever plugins add.

**Fairness:** high scores show the tier they were set on, so keep `score` honest. A tier that's easier than normal
should score less than x1.

---

## Testing your plugin

### In the game

Open **Hangar → Plugins**. Each plugin shows ON, OFF or BROKEN in pink when part of it was skipped. Select one to see
what it added and the first problem found.

### From a terminal (Linux, or Windows with the command prompt)

Check a plugin without opening the game window:

```
./neon_rift --check-plugins --plugins plugins
```

It prints every plugin with what it added, then every `ERROR` (a section that was skipped) and `warning` (a value that
was clamped or a key that was ignored). The exit code is 0 when there are no errors and 1 when there are, so a script
or an AI can tell whether the plugin is clean.

Example output:

```
plugin folders: plugins/
[on]  Prism Pack (example-prism-pack) v1.0 by Neon Rift: 2 ships, 1 difficulty tiers
totals: 6 ships, 6 difficulty tiers
```

Then let the test bot fly your ship. Ships are numbered from 0: the built-in ships are 0 to 3, so the first plugin ship
is 4. Tiers are numbered from 1 here: the built-in tiers are 1 to 5, so the first plugin tier is 6.

```
./neon_rift --autotest 90 --plugins plugins --ship 4 --diff 6
```

`autotest result: PASS` means the bot played without anything breaking. It doesn't mean the ship is balanced. For that,
compare the score and wave it reaches against the built-in ships with the same `--seed`.

---

## Turning plugins on and off in the game

In **Hangar → Plugins**, press the ON/OFF button next to a plugin. **The change takes effect the next time you start the
game.** The game remembers which plugins are off in `neon_rift_plugins_off.txt`, next to your settings.

If you remove a plugin whose ship you were flying, the game puts you back in VECTOR.

---

## Rules

- **Names must be original.** Don't use names of ships, characters or weapons from films, TV, books or other games,
  or brand names. Neon Rift's own ships all have made-up names, and plugins should too.
- Plugins are text only. They can't run code, so they can't harm anyone's computer. Even so, only install plugins from
  people you trust.
- If you share a plugin, include a `readme.txt` saying what it adds and who made it.

---

## Asking an AI to make a plugin

Give the AI **this whole file** (attach it or paste it in), then copy and change this prompt:

> You are making a plugin for the game Neon Rift. The attached MODDING.md is the complete guide to the plugin format.
> Follow it exactly: use only the sections and keys it lists, keep every number inside the allowed ranges, and give
> every ship and tier an original name that isn't from another game, a film or a brand.
>
> I want: **[describe what you want, for example "a heavy slow ship that fires like LANCE but harder, and a tier that
> is like the normal one but with twice as many enemies and a bigger score"]**.
>
> Give me the full contents of plugin.txt (and any other .txt files) as plain text that I can copy into a folder called
> **[folder-name]** inside the game's plugins folder. For each ship, check the shape before you answer: 3 to 6
> points, every number between -32 and 32, the nose (biggest x) at least 10, and the outline going round in one
> direction. Keep it balanced: every strength should come with a weakness.

After the AI answers:

1. Make the folder, save the files, and start the game (or run `--check-plugins`).
2. If something was skipped, copy the error line back to the AI and ask it to fix that part.

---

## Reference tables

### Medals

For a ship's `unlock` key. Use the name exactly as written here, or `none`.

| Medal | How to earn it |
|---|---|
| FIRST CONTACT | Clear wave 1. |
| WARMED UP | Reach wave 5. |
| WARDEN DOWN | Defeat the Warden. |
| CHAIN REACTION | Reach a x10 multiplier. |
| DEEP RIFT | Reach wave 10. |
| FULL POWER | Reach weapon power 5. |
| OVERCHARGED | Use overdrive 3 times in one run. |
| BOMB SQUAD | Wipe out 30 enemy bullets with one bomb. |
| UNTOUCHABLE | Clear wave 3 or later without a hit. |
| EXTERMINATOR | Destroy 300 enemies in one run. |
| HIGH ROLLER | Score 100,000 in one run. |
| NO MERCY | Defeat a boss on ULTRA-NEON or harder. |
| DAILY DRIVER | Play a Daily Rift to the end. |
| RIFT WALKER | Reach wave 20. |
| BOSS RUSH | Defeat all four bosses, over any runs. |

The game's own medal names are the source of truth: if one doesn't match, `--check-plugins` warns you and the ship is
left open from the start.

---

## What plugins can't do yet

- New guns, bullets, specials, enemies, bosses, sounds, music or arena art.
- New Daily Rift rules or medals.
- The test bot, the benchmark and trailer recordings don't load your normal plugin folders; name them with `--plugins`
  so test results stay comparable.

These may come later. Ideas are welcome.

---

## For developers: how the loader works

- `src/plugins.cpp` reads the folders at start-up, before the settings and the profile are loaded, so a saved plugin
  ship or tier stays valid. It appends to `SHIPS` (`meta.cpp`) and `DIFFS` (`game.cpp`). Both are vectors with the
  built-in entries first (`SH_COUNT` ships, `BUILTIN_DIFFS` tiers); use `numShips()` and `numDiffs()`.
- A plugin ship sets `ShipInfo::base`. Gameplay code asks `shipKind(ship)`, which is the base for plugin ships and the
  ship itself for the built-in ones, then `newGame` scales the result with `fireMul`, `dmgMul`, `speedMul`, `dashMul`
  and `lifeAdd`.
- Text from plugins lives in a `std::deque<std::string>`, because the tables hold `const char *`.
- Each section goes through a small `Reader` that clamps numbers, checks words against lists, and records unused keys.
  A failed section is never half added.
- The hangar shows four ships a page; plugin ships add pages. The Plugins tab is `Menu::pluginsTab`.
- `--check-plugins` prints the report and exits before the window opens; `--plugins DIR` adds a folder (and is the only
  source in tests, the benchmark and recordings).
- High scores keep the ship and tier by number, so removing a plugin can change what an old score shows.
