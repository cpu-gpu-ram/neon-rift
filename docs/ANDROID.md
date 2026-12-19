# Neon Rift on Android

## Goals

1. **Offline first.** No accounts, no ads, no analytics. The only network use is the optional world board (1.5.0, see `docs/ONLINE.md`), which can be switched off.
2. **The same game as desktop.** One C++ codebase, with no Java or Kotlin port that could drift out of sync.
3. **Built for touch.** Twin-stick controls designed for thumbs, not a keyboard overlay.
4. **Runs on old and cheap phones.** Android 7.0+ (API 24), OpenGL ES 2, arm64, armv7 and x86_64.

## How each goal is met

### 1. Offline

- `AndroidManifest.xml` requests one permission, **INTERNET** (since 1.5.0), used only by `MainActivity.httpRequest` for the world board. With ONLINE: OFF the game makes no requests. Up to 1.4.0 the app had no permissions at all.
- There's no Java code at all (`android:hasCode="false"`), so no third-party SDKs can be pulled in.
- Everything the game needs is inside the APK: the code, the font, and sound and music generated at startup. High scores are kept in app-private storage (`internalDataPath`).
- `allowBackup="false"`, so save data never leaves the phone through cloud backup.

You can check it yourself: `aapt dump permissions NeonRift-1.0.0.apk` lists nothing.

### 2. One codebase

`src/platform.cpp` holds every difference between desktop and Android:

| Concern | Desktop | Android |
|---|---|---|
| Save folder | next to the binary | `activity->internalDataPath` |
| Font | `assets/fonts/` | read from inside the APK, through raylib's `fopen` wrapper (needs `-Wl,--wrap=fopen` at link time) |
| Shaders | GLSL 330 | GLSL ES 1.00. Both are generated from one shader body with a small dialect header (`gfx.cpp`) |
| Lifecycle | auto-pause when focus is lost | the same, plus music pauses in the background (chained onto raylib's `onAppCmd`) and the screen stays on while playing |
| Back button | - | pauses; on the pause screen, quits to title; on the title screen, exits |

### 3. Touch controls (`src/touch.cpp`)

- **Floating sticks.** Wherever your left thumb lands on the left 45% of the screen becomes the move stick. The right side works the same way for aiming, and pushing the aim stick past 22% fires. Dragging past the rim pulls the stick's base along, so your thumb never "falls off".
- **Buttons.** DASH and OVER (overdrive) sit above the right thumb. BOMB sits above the left thumb. A pause button sits next to the score. Each button shows its cooldown or charge as a ring.
- **Multi-touch.** Every finger is tracked by its OS pointer id, so moving, aiming and tapping DASH all work at once.
- **Menus.** You tap to start, tap a card to choose an upgrade, and tap to restart. The game-over screen ignores taps for its first second, so a stray touch from the fight can't skip it.

### 4. Performance and compatibility

- The game renders at 1280×720 into an offscreen buffer, then letterboxes to any screen shape. Bloom runs at half resolution with two blur passes.
- There's no MSAA on Android. Requesting it made `eglCreateWindowSurface` fail with `EGL_BAD_CONFIG` on a GPU that lacks multisampling, leaving a black screen. That was found in emulator testing and fixed; see the bug report.
- Libraries are linked with 16 KB page alignment, which Android 15+ devices need.

## Build pipeline (`android/build.sh`)

There's no Gradle. The script:

1. Clones raylib 6.0 into `android/build/raylib` (only the first time).
2. For each ABI, compiles raylib and `android_native_app_glue` with the NDK's clang (API 24, `PLATFORM_ANDROID`, `GRAPHICS_API_OPENGL_ES2`).
3. Compiles `src/*.cpp` with `-Wall -Wextra` and links them into `lib/<abi>/libmain.so`. It fails loudly on any compile error.
4. Packages the manifest, icons and font with `aapt`, then adds the libraries.
5. Runs `zipalign`, then signs with `apksigner` using the key in `~/.config/neon-rift/`. The key is created on first run and is never committed.
6. Verifies the signature and writes a `.sha256` next to the APK.

The launcher icons are rendered by the game itself: `./neon_rift --make-icons DIR`.

## How it was tested

On an Android 15 emulator (x86_64, Pixel 6 profile, 1080×2400, software GPU):

- The app installs and launches with no crash. The log shows the native library loading, the font loading from the APK, and audio starting through AAudio.
- The title screen renders in landscape with bloom.
- Tap to start, then hold the aim stick: the ship fires a continuous stream in the stick's direction.
- The Back key opens the pause screen. Tapping resumes.
- Player death plays its full effect without a crash.

The touch input code was also tested in desktop autotest (`--touch`): a bot played 5 simulated minutes through the touch controls and reached wave 13, with 16,958 frames firing, 16,946 frames moving and 40 dashes.

## Not yet tested

- **A real phone.** The emulator uses a software GPU, so frame rate and how the controls feel on actual hardware are unmeasured. The arm64 and armv7 builds compiled and linked, but only the x86_64 build was run.
- **Multi-touch on hardware.** `adb` can only inject one finger at a time. Two-thumb play was covered by the bot (above), not by real fingers.
- **Notch and cutout phones.** The game is letterboxed to 16:9, so the playfield stays clear of cutouts. The black side bars may sit under the cutout, which is harmless.

## Future ideas

- A setting to swap the sticks for left-handed play, and adjustable button size.
- Haptic feedback on hits. This needs the `VIBRATE` permission, which is a normal permission that doesn't touch the network.
- An Android App Bundle (`.aab`) if this ever goes to the Play Store. Sideloading only needs the APK.
