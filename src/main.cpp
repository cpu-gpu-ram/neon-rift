// Neon Rift: entry point and platform loop (desktop Linux and Android).
//
//   ./neon_rift                          play
//   ./neon_rift --touch                  desktop with the phone's on-screen controls (mouse = one finger)
//   ./neon_rift --windowed [--size WxH]  start in a window (the default is fullscreen, see Settings)
//   ./neon_rift --autotest 240 [--god] [--touch] [--wave N] [--shots DIR] [--seed N]
//   ./neon_rift --bench                  run the benchmark once, print the result and exit
//   ./neon_rift --make-icons DIR         render the app icon at every Android size
//
#include <ctime>
#include <functional>

#include "audio.hpp"
#include "bot.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "platform.hpp"
#include "plugins.hpp"
#include "online.hpp"

#if defined(PLATFORM_ANDROID)
static const char *PLATFORM_NAME = "android";
#elif defined(_WIN32)
static const char *PLATFORM_NAME = "windows";
#else
static const char *PLATFORM_NAME = "linux";
#endif
#include "record.hpp"
#include "rlgl.h"
#include "settings.hpp"
#include "touch.hpp"

struct Options {
    float autotest = 0;
    bool god = false, touch = false, bench = false, windowed = false;
    int startWave = 1, width = 1280, height = 720;
    std::string shots, iconDir;
    unsigned seed = 0;
    int diff = -1;  // --diff: overrides the saved difficulty (0-based here)
    int palette = -1;  // --palette 0-2: overrides the saved colour palette
    int flashes = -1;  // --no-flashes sets this to 0
    int ship = -1;  // --ship: fly this ship (0-3), locked or not
    bool daily = false;  // --daily: test runs are Daily Rifts
    std::string record;  // --record OUT.mp4: play and record the trailer
    std::vector<std::string> pluginDirs;  // --plugins DIR (more than once is fine)
    bool checkPlugins = false;            // --check-plugins: print the plugin report and exit
    bool checkOnline = false;             // --check-online: test the score signing code and exit
};

static Options parseArgs(int argc, char **argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        bool more = i + 1 < argc;
        if (a == "--autotest" && more) o.autotest = (float)atof(argv[++i]);
        else if (a == "--god") o.god = true;
        else if (a == "--touch") o.touch = true;
        else if (a == "--bench") o.bench = true;
        else if (a == "--windowed") o.windowed = true;
        else if (a == "--size" && more) {
            if (sscanf(argv[++i], "%dx%d", &o.width, &o.height) != 2) o.width = 1280, o.height = 720;
            o.windowed = true;
        } else if (a == "--wave" && more) o.startWave = std::max(1, atoi(argv[++i]));
        else if (a == "--shots" && more) o.shots = argv[++i];
        else if (a == "--seed" && more) o.seed = (unsigned)atoi(argv[++i]);
        else if (a == "--diff" && more) o.diff = std::max(1, atoi(argv[++i])) - 1;  // checked against the tiers once plugins are in
        else if (a == "--palette" && more) o.palette = std::max(0, std::min(PAL_COUNT - 1, atoi(argv[++i])));
        else if (a == "--no-flashes") o.flashes = 0;
        else if (a == "--make-icons" && more) o.iconDir = argv[++i];
        else if (a == "--ship" && more) o.ship = std::max(0, atoi(argv[++i]));  // checked against the ship list once plugins are in
        else if (a == "--plugins" && more) { std::string d = argv[++i]; if (!d.empty() && d.back() != '/') d += '/'; o.pluginDirs.push_back(d); }
        else if (a == "--check-plugins") o.checkPlugins = true;
        else if (a == "--check-online") o.checkOnline = true;
        else if (a == "--daily") o.daily = true;
        else if (a == "--record" && more) { o.record = argv[++i]; o.windowed = true; o.width = 1920; o.height = 1080; }
        else if (a == "--help" || a == "-h") {
            printf("neon_rift [--touch] [--windowed] [--size WxH] [--autotest SECONDS] [--god] [--wave N] [--shots DIR] [--seed N] [--diff N]\n"
                   "          [--ship N] [--daily] [--bench] [--make-icons DIR] [--record OUT.mp4] [--plugins DIR] [--check-plugins]\n");
            exit(0);
        }
    }
    return o;
}

// The launcher icon: the player's ship on the neon grid, rendered through the same bloom as the game.
static void makeIcons(PostFX &fx, const std::string &dir) {
    Game g;
    g.grid.init();
    for (int i = 0; i < 40; i++) g.grid.update(1 / 60.f);
    fx.beginScene();
    BeginMode2D(fx.camera());
    BeginBlendMode(BLEND_ADDITIVE);
    g.grid.draw(C_GRID);
    EndBlendMode();
    Vector2 c = V(VW / 2.f, VH / 2.f);
    DrawCircleV(c, 300, fadeC(C_BG, 0.7f));
    neonShape(c, HEX, 6, 0, 300, C_PINK, 14);
    neonShape(c + V(0, 44), SHIP, 4, -PI / 2, 11, C_CYAN, 13);  // +44: the ship outline spans -22..14 along its nose axis
    EndMode2D();
    fx.endScene(0.004f, 0);
    Image img = LoadImageFromTexture(fx.out.texture);
    ImageFlipVertical(&img);
    ImageCrop(&img, {(VW / 2.f - VH / 2.f) * fx.rs, 0, VH * fx.rs, VH * fx.rs});
    MakeDirectory(dir.c_str());
    const struct { const char *name; int px; } sizes[] = {{"mdpi", 48}, {"hdpi", 72}, {"xhdpi", 96}, {"xxhdpi", 144}, {"xxxhdpi", 192}, {"512", 512}};
    for (auto &s : sizes) {
        Image copy = ImageCopy(img);
        ImageResize(&copy, s.px, s.px);
        std::string path = dir + "/icon_" + s.name + ".png";
        ExportImage(copy, path.c_str());
        printf("icon: %s\n", path.c_str());
        UnloadImage(copy);
    }
    UnloadImage(img);
}

static RunRecord runRecord(const Game &g, bool quit) {
    RunRecord r;
    r.when = (long long)time(nullptr);
    r.score = g.score;
    r.wave = g.wave;
    r.kills = g.kills;
    r.seconds = (int)g.playTime;
    r.maxMult = g.maxMult;
    r.accuracy = g.shotsFired ? (int)(100.f * std::min(1.f, g.shotsHit / (float)(g.shotsFired * std::max(1, g.pl.wlevel)))) : 0;
    r.bosses = g.bossKills;
    r.quit = quit;
    r.diff = g.diff;
    r.mode = g.daily ? 1 : 0;
    r.ship = g.ship;
    return r;
}

int main(int argc, char **argv) {
    Options opt = parseArgs(argc, argv);
    const bool test = opt.autotest > 0;
    const bool desktop = !isAndroid();
    rng.seed(opt.seed ? opt.seed : (test ? 42u : (unsigned)time(nullptr)));
    if (opt.checkOnline) return online::selfTest() ? 0 : 1;
    if (opt.checkPlugins) {  // no window: check plugin folders and print what loaded and what was skipped
        std::vector<std::string> dirs = opt.pluginDirs;
        if (dirs.empty()) dirs.push_back(std::string(GetApplicationDirectory()) + "plugins/");
        loadPlugins(dirs, "");
        return printPluginReport() > 0 ? 1 : 0;
    }

    // No MSAA on Android: GPUs without a multisampled EGL config fail to create a surface at all (black screen).
    // The bloom pass already softens edges there.
    unsigned flags = 0;
    if (desktop) flags |= FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    const bool recording = !opt.record.empty() && desktop;
    if (!test && !recording) flags |= FLAG_VSYNC_HINT;
    // NR_HIDDEN_WINDOW=1: tests on a machine whose screen is locked. X11 never reports a new window as visible
    // behind a lock screen, and GLFW waits for that forever; a hidden window skips the wait.
    if ((test || recording) && getenv("NR_HIDDEN_WINDOW")) flags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
    if (isAndroid()) InitWindow(0, 0, "Neon Rift");  // 0,0 = the whole screen
    else InitWindow(opt.width, opt.height, "Neon Rift");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    const int baseFps = isAndroid() ? 60 : 144;
    if (!test) SetTargetFPS(baseFps);

    // storage: test and benchmark-from-the-command-line runs never touch the player's own files
    const std::string suffix = (test || opt.bench || recording) ? "_test" : "";
    // Plugins load before the settings and the profile, so a saved plugin ship or tier is still valid.
    // Tests, the benchmark and recordings only see folders named with --plugins, so results stay comparable.
    {
        std::vector<std::string> dirs = opt.pluginDirs;
        bool clean = test || opt.bench || recording;
        if (!clean) {
            if (!isAndroid()) dirs.push_back(std::string(GetApplicationDirectory()) + "plugins/");
            std::string dd = dataDir();
            if (dd != std::string(GetApplicationDirectory())) dirs.push_back(dd + "plugins/");
        }
        loadPlugins(dirs, clean ? "" : dataDir() + "neon_rift_plugins_off.txt");
    }
    Settings set;
    set.path = dataDir() + "neon_rift_settings" + suffix + ".txt";
    set.load();
    if (!test && online::cleanName(set.pilot).empty()) { set.pilot = online::randomPilotName(); set.save(); }
    if (!test && set.online) online::refresh();
    set.difficulty = std::clamp(set.difficulty, 0, numDiffs() - 1);
    if (opt.diff >= 0) set.difficulty = std::min(opt.diff, numDiffs() - 1);
    if (opt.palette >= 0) set.palette = opt.palette;
    if (opt.flashes == 0) set.flashes = false;
    int appliedPalette = -1;
    History hist;
    hist.path = dataDir() + "neon_rift_history" + suffix + ".txt";
    hist.load();
    BenchLog benchLog;
    benchLog.path = dataDir() + "neon_rift_bench" + suffix + ".txt";
    benchLog.load();
    const bool manageFullscreen = desktop && !test && !opt.bench && !opt.windowed && !recording;
    if (manageFullscreen && set.fullscreen) ToggleBorderlessWindowed();

    InitAudioDevice();
    gAudio = IsAudioDeviceReady();
    AudioStream music{};
    if (gAudio) {
        buildSfx();
        buildMusic();
        SetAudioStreamBufferSizeDefault(4096);
        music = LoadAudioStream(SR, 16, 1);
        SetAudioStreamCallback(music, musicCallback);
        PlayAudioStream(music);
        attachLimiter();
    }
    bool muted = false;
    if (test || opt.bench) { gSfxVol = 0; gMusicVol = 0; }
    else set.applyAudio(muted);
    platformInit(gAudio ? &music : nullptr);

    loadFont();
    PostFX fx;
    bool fxReady = false;
    static Game g;
    TouchControls tc;
    // The playfield width follows the screen's shape; the render buffer follows its resolution.
    auto relayout = [&]() {
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        int vw = virtualWidthFor(sw, sh);
        float scale = std::min(sw / (float)vw, sh / (float)VH);
        float rs = clampf(roundf(scale * 8) / 8, 1.f, 1.5f);  // steps of 1/8, so a window drag doesn't rebuild every frame
        if (fxReady && vw == VW && rs == fx.rs) return;
        setVirtualWidth(vw);
        if (fxReady) fx.unload();
        fx.init(rs);
        fxReady = true;
        g.grid.init();
        tc.layout(set.touchScale(), set.leftHanded);
    };
    if (!opt.iconDir.empty()) {
        setVirtualWidth(1280);
        fx.init(1);
        makeIcons(fx, opt.iconDir);
        fx.unload();
        CloseWindow();
        return 0;
    }
    relayout();

    g.god = opt.god;
    g.touchUI = opt.touch || isAndroid();
    if (!g.touchUI) HideCursor();
    g.scorePath = dataDir() + "neon_rift_scores" + suffix + ".txt";
    g.loadScores();
    g.prof.path = dataDir() + "neon_rift_profile" + suffix + ".txt";
    g.prof.load();
    g.forceShip = opt.ship;
    BotFingers fingers;
    Menu menu;
    Bench bench;
    float lastTouchScale = set.touchScale();
    bool lastLefty = set.leftHanded;

    bool quit = false, wasFocused = true;
    float ignoreFocusT = 1.0f;
    // autotest bookkeeping
    float simT = 0, botDash = 0, nextShot = 0, shotEvery = opt.autotest / 6, titleT = 0, pauseT = 0;
    int frames = 0, deaths = 0, games = 1, maxWave = 0, maxEnemies = 0, maxParts = 0, maxEB = 0, menuStep = 0;
    int bossShots[B_COUNT] = {};
    int touchFireFrames = 0, touchMoveFrames = 0, touchDashes = 0, stalls = 0;
    bool upgradeShot = false, overShot = false, nanFail = false, diffFail = false, wasAlive = true, pauseShot = false;
    double frameAccum = 0, prevTime = GetTime();
    if (!opt.shots.empty()) MakeDirectory(opt.shots.c_str());
    if (test)
        printf("autotest: %.0f s simulated, god=%d, touch=%d, start wave %d, difficulty %d %s (lives %d)\n", opt.autotest, opt.god, g.touchUI,
               opt.startWave, set.difficulty + 1, DIFFS[set.difficulty].name, DIFFS[set.difficulty].lives);

    auto shot = [&](const std::string &name) {
        if (opt.shots.empty()) return;
        fx.saveShot(opt.shots + "/" + name);
        printf("  screenshot: %s/%s\n", opt.shots.c_str(), name.c_str());
    };
    auto startBench = [&]() {
        rng.seed(777);  // same fight every time
        g.god = true;
        g.wantDiff = DIFF_DEFAULT;  // benchmarks always use the same fight
        g.newGame(14);
        tc.reset();
        bench.start(GetTime());
        SetTargetFPS(0);
        if (desktop) ClearWindowState(FLAG_VSYNC_HINT);
    };
    auto endBench = [&](bool completed) {
        if (completed) {
            bench.finish(fx.pw, fx.ph, set.bloom, isAndroid());
            if (bench.hasResult) benchLog.add(bench.res);
        } else {
            bench.running = false;
            bench.hasResult = false;
        }
        if (!test && !opt.bench) {
            SetTargetFPS(baseFps);
            if (desktop) SetWindowState(FLAG_VSYNC_HINT);
        }
        g.god = opt.god;
        g.clearWorld();
        g.state = S_TITLE;
        menu.go(SC_BENCH);
        rng.seed((unsigned)time(nullptr));
    };
    if (opt.bench) startBench();


    // ---------------------------------------------------------------- the trailer
    // `neon_rift --record OUT.mp4`: a scripted tour (menus, then the bot playing every ship and boss) in real
    // time, recorded with the game's own sound. Uses the test data files and a showcase profile that is never
    // saved. A thumbnail PNG is written next to the video.
    if (recording) {
        Recorder rec;
        if (!rec.open(opt.record)) { printf("record: could not start ffmpeg\n"); CloseWindow(); return 1; }
        printf("record: %dx%d -> %s\n", rec.w, rec.h, opt.record.c_str());
        SetTargetFPS(60);
        SetMasterVolume(0);  // the tap is before the master volume: silent speakers, full sound in the video
        const float sfxOn = 0.8f;
        gSfxVol = sfxOn;
        gMusicVol = 0.6f * 0.8f;
        g.god = true;
        g.touchUI = false;
        g.prof.path.clear();
        g.prof.medals = (1u << M_FIRST_WAVE) | (1u << M_WAVE5) | (1u << M_WARDEN) | (1u << M_MULT10) | (1u << M_WAVE10) |
                        (1u << M_POWER5) | (1u << M_CLEAN);
        g.prof.ship = SH_VECTOR;
        const std::string thumb = opt.record.substr(0, opt.record.find_last_of('.')) + "-thumbnail.png";
        float dashWait = 0, capT = 0, capDur = 0;
        const char *capTitle = nullptr, *capSub = nullptr;
        bool forceOver = false, card = false, endCard = false, thumbWanted = false;
        float cardT = 0, cardDur = 1;

        auto drawCaption = [&]() {
            if (!capTitle) return;
            float in = clampf(capT / 0.35f, 0, 1), a = std::min(in, clampf((capDur - capT) / 0.35f, 0, 1));
            float tw = MeasureTextEx(gFont, capTitle, 40, 1.6f).x, sw2 = capSub ? MeasureTextEx(gFont, capSub, 21, 0.84f).x : 0;
            float w = std::max(tw, sw2) + 60, h = capSub ? 92 : 62, x = 40 - (1 - in) * 50, y = VH - h - 92;
            DrawRectangleRec({x, y, w, h}, fadeC({8, 6, 20, 255}, 0.84f * a));
            DrawRectangleRec({x, y, 6, h}, fadeC(C_PINK, a));
            text(capTitle, x + 26, y + 8, 40, fadeC(C_YELLOW, a));
            if (capSub) text(capSub, x + 27, y + 58, 21, fadeC(C_WHITE, 0.92f * a));
        };
        auto drawCard = [&]() {
            float a = clampf(cardT / 0.6f, 0, 1) * clampf((cardDur - cardT) / 0.5f, 0, 1);
            DrawRectangle(0, 0, VW, VH, fadeC({6, 4, 16, 255}, 0.45f * a));
            float y = VH * 0.30f;
            text("NEON RIFT", VW / 2.f - 5, y, 150, fadeC(C_PINK, 0.8f * a), 1);
            text("NEON RIFT", VW / 2.f + 5, y, 150, fadeC(C_CYAN, 0.8f * a), 1);
            text("NEON RIFT", VW / 2.f, y, 150, fadeC(C_WHITE, a), 1);
            if (!endCard) text("a twin-stick neon arena shooter", VW / 2.f, y + 172, 32, fadeC(C_CYAN, a), 1);
            else {
                text("FREE  -  LINUX + ANDROID  -  FULLY OFFLINE", VW / 2.f, y + 172, 30, fadeC(C_YELLOW, a), 1);
                text("github.com/cpu-gpu-ram/neon-rift", VW / 2.f, y + 224, 32, fadeC(C_WHITE, a), 1);
            }
        };
        // one frame of the game in real time, drawn the way the main loop draws it
        auto frame = [&](float dt) {
            g.t += dt;
            bool fight = g.state == S_PLAY || g.state == S_UPGRADE;
            gMood = fight && g.boss.active && !g.boss.dying ? g.boss.kind : -1;
            gAm = g.state == S_TITLE ? 1.f : (g.state == S_PLAY ? 0.55f : 0.8f);
            if (g.state == S_TITLE) { gDr = 0; gBa = 0.7f; gAr = 1; }
            else if (g.state == S_PLAY) { gDr = 1; gBa = 1; gAr = g.boss.active ? 1.f : 0.85f; }
            else if (g.state == S_UPGRADE) { gDr = 0.25f; gBa = 0.8f; gAr = 1; }
            else { gDr = 0; gBa = 0.5f; gAr = 0.6f; }
            if (g.state == S_TITLE) {
                g.updateFx(dt);
                g.titleT -= dt;
                if (g.titleT <= 0) {
                    g.titleT = frand(0.4f, 1.0f);
                    Vector2 q = V(frand(100, VW - 100), frand(100, VH - 100));
                    Color c = chance(0.5f) ? C_PINK : (chance(0.5f) ? C_CYAN : C_YELLOW);
                    g.explode(q, c, 50, 350, 1.0f);
                    g.ring(q, 5, 150, 0.6f, c, 3);
                    g.grid.impulse(q, 900, 300);
                }
            } else if (g.state == S_PLAY) {
                Input in = botInput(g, dashWait);
                if (forceOver) { g.over = 1; in.over = true; forceOver = false; }
                g.timeScale += (1 - g.timeScale) * std::min(1.f, dt * 2.2f);
                if (g.freezeT > 0) g.freezeT -= dt;
                else { g.update(dt * g.timeScale, in); g.updateFx(dt * g.timeScale); }
            } else if (g.state == S_UPGRADE) {
                g.updateFx(dt);
                g.upgT += dt;
                if (g.upgT > 1.2f) g.cardSel = 2;  // the selection moves once, then the card is taken
                if (g.upgT > 2.5f) g.applyUpgrade(g.cards[g.cardSel]);
            } else g.updateFx(dt);
            capT += dt;
            cardT += dt;

            Vector2 shakeOffs{0, 0};
            float rot = 0, sh = g.shake * 0.8f;
            if (sh > 0) { shakeOffs = V(frand(-sh, sh), frand(-sh, sh)) * 0.6f; rot = frand(-sh, sh) * 0.02f; }
            fx.beginScene();
            gTextScale = fx.rs;
            BeginMode2D(fx.camera(shakeOffs, rot));
            g.drawWorld();
            EndMode2D();
            BeginMode2D(fx.camera());
            if (g.state == S_PLAY || g.state == S_UPGRADE) g.drawHUD();
            menu.ui.begin(UIInput{}, g.t);
            if (g.state == S_TITLE && !card) menu.title(g, set, hist, benchLog, bench, false, false);
            if (g.state == S_UPGRADE) g.drawUpgrade();
            menu.ui.end();
            if (card) drawCard();
            if (thumbWanted) {
                DrawRectangleGradientV(0, VH / 2, VW, VH / 2, BLANK, fadeC({6, 4, 16, 255}, 0.9f));
                text("NEON RIFT", VW / 2.f - 6, VH * 0.56f, 150, fadeC(C_PINK, 0.85f), 1);
                text("NEON RIFT", VW / 2.f + 6, VH * 0.56f, 150, fadeC(C_CYAN, 0.85f), 1);
                text("NEON RIFT", VW / 2.f, VH * 0.56f, 150, C_WHITE, 1);
                text("4 SHIPS  -  4 BOSSES  -  15 MEDALS  -  DAILY RIFT", VW / 2.f, VH * 0.86f, 34, C_YELLOW, 1);
            } else drawCaption();
            EndMode2D();
            fx.endScene(g.aberr, g.flash, 2);
            BeginDrawing();
            float scale = std::min(GetScreenWidth() / (float)VW, GetScreenHeight() / (float)VH);
            fx.present(scale, V((GetScreenWidth() - VW * scale) / 2, (GetScreenHeight() - VH * scale) / 2));
            if (thumbWanted) {  // the thumbnail: written to a PNG, never part of the video
                rlDrawRenderBatchActive();
                Image im = LoadImageFromScreen();
                ExportImage(im, thumb.c_str());
                UnloadImage(im);
                thumbWanted = false;
            } else rec.tick();
            EndDrawing();
        };
        auto run = [&](float dur, const std::function<void(float)> &each = nullptr) {
            float t = 0;
            rec.resume();
            while (t < dur && !WindowShouldClose()) {
                float dt = std::min(GetFrameTime(), 1 / 20.f);
                t += dt;
                if (each) each(t);
                frame(dt);
            }
            rec.pause();
        };
        auto caption = [&](const char *title, const char *sub, float dur) { capTitle = title; capSub = sub; capT = 0; capDur = dur; };
        auto titleShot = [&](Screen sc, int tab, float dur, const char *title, const char *sub,
                             const std::function<void(float)> &each = nullptr) {
            g.state = S_TITLE;
            g.clearWorld();
            menu.go(sc);
            menu.hangarTab = tab;
            caption(title, sub, dur);
            run(dur, each);
        };
        // start a run, play it silently up to the moment worth filming, then film
        // NR_BROLL=1: clean footage for an edited video: long shots, no captions, no thumbnail, and a
        // "SHOT name seconds" line on stdout where each shot starts
        const bool broll = getenv("NR_BROLL") != nullptr;
        auto mark = [&](const char *name) { printf("SHOT %s %.3f\n", name, rec.seconds()); fflush(stdout); };
        bool dailyShot = false;
        auto playShot = [&](int wave, int ship, float skip, float dur, const char *title, const char *sub,
                            bool untilUpgrade = false, bool overdrive = false, float thumbAt = -1) {
            g.forceShip = ship;
            g.newGame(wave, dailyShot);
            gSfxVol = 0;  // sounds of the skipped part would spill into the shot
            float ff = 0;
            while ((ff < skip || (untilUpgrade && g.state != S_UPGRADE)) && ff < 90) {
                Input in = botInput(g, dashWait);
                if (g.state == S_UPGRADE) break;
                g.update(1 / 60.f, in);
                g.updateFx(1 / 60.f);
                ff += 1 / 60.f;
            }
            gSfxVol = sfxOn;
            forceOver = overdrive;
            caption(title, sub, dur);
            run(dur, [&](float t) { if (thumbAt >= 0 && t >= thumbAt && t - GetFrameTime() < thumbAt) thumbWanted = true; });
        };
        auto cardShot = [&](bool end, float dur) {
            g.state = S_TITLE;
            g.clearWorld();
            card = true; endCard = end; cardT = 0; cardDur = dur;
            capTitle = nullptr;
            run(dur);
            card = false;
        };

        if (broll) {
            mark("title"); cardShot(false, 6.0f);
            mark("menu"); titleShot(SC_MAIN, 0, 5.0f, nullptr, nullptr);
            mark("hangar"); titleShot(SC_HANGAR, 0, 8.0f, nullptr, nullptr, [&](float t) { g.prof.ship = std::min(3, (int)(t / 1.6f)); });
            mark("medals"); titleShot(SC_HANGAR, 1, 6.0f, nullptr, nullptr);
            mark("daily"); titleShot(SC_DAILY, 0, 6.0f, nullptr, nullptr);
            g.prof.ship = SH_VECTOR;
            mark("wave1"); playShot(1, SH_VECTOR, 6, 22, nullptr, nullptr);
            mark("wave3"); playShot(3, SH_VECTOR, 4, 22, nullptr, nullptr);
            mark("upgrade"); playShot(1, SH_VECTOR, 0, 7, nullptr, nullptr, true);
            mark("warden"); playShot(5, SH_VECTOR, 4.5f, 24, nullptr, nullptr);
            mark("lance"); playShot(10, SH_LANCE, 4.5f, 20, nullptr, nullptr);
            mark("nova"); playShot(15, SH_NOVA, 4.5f, 20, nullptr, nullptr);
            mark("wraith"); playShot(20, SH_WRAITH, 4.5f, 20, nullptr, nullptr);
            mark("overdrive"); playShot(4, SH_VECTOR, 6, 14, nullptr, nullptr, false, true);
            dailyShot = true;
            mark("dailyplay"); playShot(1, SH_VECTOR, 8, 16, nullptr, nullptr);
            dailyShot = false;
            mark("chaos"); playShot(12, SH_NOVA, 8, 22, nullptr, nullptr);
            mark("end"); cardShot(true, 7.0f);
            mark("done");
            bool ok = rec.finish();
            fx.unload();
            unloadFont();
            if (gAudio) { detachLimiter(); StopAudioStream(music); UnloadAudioStream(music); unloadMusic(); unloadSfx(); CloseAudioDevice(); }
            CloseWindow();
            return ok ? 0 : 1;
        }
        cardShot(false, 3.8f);
        titleShot(SC_MAIN, 0, 3.2f, nullptr, nullptr);
        titleShot(SC_HANGAR, 0, 5.0f, "4 SHIPS", "each flies and fights its own way",
                  [&](float t) { g.prof.ship = std::min(3, (int)(t / 1.2f)); });
        titleShot(SC_HANGAR, 1, 3.4f, "15 MEDALS", "some of them open new ships");
        titleShot(SC_DAILY, 0, 4.0f, "DAILY RIFT", "two new rules every day, the same for everyone");
        g.prof.ship = SH_VECTOR;
        playShot(1, SH_VECTOR, 9, 8.0f, "SURVIVE THE RIFT", "chain kills to grow the multiplier, up to x20");
        playShot(1, SH_VECTOR, 0, 4.4f, "UPGRADES", "pick one of three after waves 2, 5, 7, 10...", true);
        playShot(5, SH_VECTOR, 4.5f, 8.5f, "4 BOSSES", "the Warden opens once three plates are gone", false, false, 5.0f);
        playShot(10, SH_LANCE, 4.5f, 6.5f, "LANCE", "narrow, piercing shots: the boss killer");
        playShot(15, SH_NOVA, 4.5f, 6.5f, "NOVA", "two extra bullets in a wide fan");
        playShot(20, SH_WRAITH, 4.5f, 6.5f, "WRAITH", "dashes twice as often and cuts through enemies");
        playShot(4, SH_VECTOR, 6, 6.0f, "OVERDRIVE", "golden piercing fire and double points", false, true);
        playShot(12, SH_NOVA, 8, 7.0f, "ENDLESS WAVES", "five difficulty levels, up to one life only");
        cardShot(true, 5.5f);
        bool ok = rec.finish();
        printf("record: thumbnail %s\n", thumb.c_str());
        fx.unload();
        unloadFont();
        if (gAudio) {
            detachLimiter();
            StopAudioStream(music);
            UnloadAudioStream(music);
            unloadMusic();  // joins the music thread
            unloadSfx();
            CloseAudioDevice();
        }
        CloseWindow();
        return ok ? 0 : 1;
    }

    while (!quit && !WindowShouldClose()) {
        relayout();
        g.wantDiff = set.difficulty;  // used by the next newGame()
        float rdt = test ? 1 / 60.f : std::min(GetFrameTime(), 1 / 20.f);
        if (bench.running) rdt = 1 / 60.f;  // fixed work per frame
        g.t += rdt;
        frames++;
        ignoreFocusT -= rdt;

        float scale = std::min(GetScreenWidth() / (float)VW, GetScreenHeight() / (float)VH);
        Vector2 offs = V((GetScreenWidth() - VW * scale) / 2, (GetScreenHeight() - VH * scale) / 2);
        Vector2 m = (GetMousePosition() - offs) * (1 / scale);
        g.mouse = V(clampf(m.x, 0, VW), clampf(m.y, 0, VH));

        // settings that take effect live
        if (desktop && (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER)))) {
            set.fullscreen = !set.fullscreen;
            set.save();
        }
        if (manageFullscreen && set.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
            ToggleBorderlessWindowed();
            ignoreFocusT = 1.0f;
        }
        if (IsKeyPressed(KEY_M)) muted = !muted;
        if (!test && !opt.bench) set.applyAudio(muted);
        if (set.palette != appliedPalette) { applyPalette(set.palette); appliedPalette = set.palette; }
        g_calmFlashes = !set.flashes;
        if (set.touchScale() != lastTouchScale || set.leftHanded != lastLefty) {
            tc.layout(set.touchScale(), set.leftHanded);
            lastTouchScale = set.touchScale();
            lastLefty = set.leftHanded;
        }

        // pause only on the moment focus is lost, so a compositor that misreports focus can't lock the game
        bool focused = IsWindowFocused();
        bool focusLost = wasFocused && !focused && ignoreFocusT <= 0;
        wasFocused = focused;
        bool gp = IsGamepadAvailable(0);
        auto gpPressed = [&](int b) { return gp && IsGamepadButtonPressed(0, b); };
        bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        bool tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);  // a finger tap on Android arrives as a left click
        bool back = IsKeyPressed(KEY_BACK);                  // Android back gesture / button

        UIInput ui;
        ui.pointer = g.mouse;
        ui.moved = len2(GetMouseDelta()) > 0;
        ui.press = tap;
        ui.held = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        ui.release = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        ui.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
        ui.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
        ui.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        ui.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        ui.confirm = confirm;
        ui.back = IsKeyPressed(KEY_ESCAPE) || back || gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        ui.touch = g.touchUI;
        if (test) ui = UIInput{};  // the bot never clicks menus

        // music: layers follow the game state, the track follows the boss
        bool inFight = (g.state == S_PLAY || g.state == S_UPGRADE) && !bench.running;
        gMood = inFight && g.boss.active && !g.boss.dying ? g.boss.kind : -1;
        gAm = g.state == S_TITLE ? 1.f : (g.state == S_PLAY && !g.paused ? 0.55f : 0.8f);
        if (g.state == S_TITLE) { gDr = 0; gBa = 0.7f; gAr = 1; }
        else if (g.state == S_PLAY && !g.paused) { gDr = 1; gBa = 1; gAr = g.boss.active ? 1.f : 0.85f; }
        else if (g.state == S_UPGRADE) { gDr = 0.25f; gBa = 0.8f; gAr = 1; }
        else { gDr = 0; gBa = 0.5f; gAr = 0.6f; }

        const State stateBefore = g.state;
        const bool pausedBefore = g.paused;
        switch (g.state) {
            case S_TITLE: {
                g.updateFx(rdt);
                g.titleT -= rdt;
                if (g.titleT <= 0) {
                    g.titleT = frand(0.5f, 1.3f);
                    Vector2 q = V(frand(100, VW - 100), frand(100, VH - 100));
                    Color c = chance(0.5f) ? C_PINK : (chance(0.5f) ? C_CYAN : C_YELLOW);
                    g.explode(q, c, 50, 350, 1.0f);
                    g.ring(q, 5, 150, 0.6f, c, 3);
                    g.grid.impulse(q, 900, 300);
                }
                if (test) {
                    titleT += rdt;
                    // with --shots, walk through every menu screen for a picture of each, then play
                    if (!opt.shots.empty()) {
                        static const struct { float at; Screen sc; int tab; const char *name; } seq[] = {
                            {0.8f, SC_MAIN, 0, "menu_main.png"},      {1.2f, SC_SETTINGS, 0, "menu_settings.png"},
                            {1.6f, SC_HISTORY, 0, "menu_history.png"}, {2.0f, SC_HELP, 0, "menu_help_controls.png"},
                            {2.4f, SC_HELP, 1, "menu_help_enemies.png"}, {2.8f, SC_HELP, 2, "menu_help_bosses.png"},
                            {3.2f, SC_HELP, 3, "menu_help_scoring.png"}, {3.6f, SC_BENCH, 0, "menu_bench.png"},
                            {4.0f, SC_HANGAR, 0, "menu_hangar_ships.png"}, {4.4f, SC_HANGAR, 1, "menu_hangar_medals.png"},
                            {4.8f, SC_DAILY, 0, "menu_daily.png"}};
                        const int steps = (int)(sizeof seq / sizeof seq[0]);
                        if (menuStep < steps && titleT >= seq[menuStep].at - 0.35f && menu.screen != seq[menuStep].sc) menu.go(seq[menuStep].sc);
                        if (menuStep < steps) menu.helpTab = menu.hangarTab = seq[menuStep].tab;
                        if (titleT > 5.2f) { menu.go(SC_MAIN); g.newGame(opt.startWave, opt.daily); tc.reset(); }
                    } else if (titleT > 1.0f) { g.newGame(opt.startWave, opt.daily); tc.reset(); }
                }
            } break;
            case S_PLAY: {
                if (bench.running) {
                    Input in = botInput(g, botDash);
                    g.update(rdt, in);
                    g.updateFx(rdt);
                    bench.peakEnemies = std::max(bench.peakEnemies, (int)g.enemies.size());
                    bench.peakBullets = std::max(bench.peakBullets, (int)g.ebullets.size());
                    bench.peakParticles = std::max(bench.peakParticles, (int)g.parts.size());
                    if (ui.back) endBench(false);
                    break;
                }
                if (g.paused) {
                    g.updateFx(rdt * 0.2f);
                    if (test) {
                        pauseT += rdt;
                        if (pauseT > 0.4f) g.paused = false;
                    }
                    break;
                }
                Input in;
                if (g.touchUI) {
                    std::vector<TouchPt> pts;
                    if (test) pts = fingers.make(botInput(g, botDash), tc);
                    else pts = readTouches(scale, offs);
                    tc.update(pts);
                    in = tc.input();
                    if (test) {
                        touchFireFrames += in.fire;
                        touchMoveFrames += len2(in.move) > 0.01f;
                        touchDashes += in.dash;
                    }
                } else if (test) in = botInput(g, botDash);
                else {
                    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) in.move.y -= 1;
                    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) in.move.y += 1;
                    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) in.move.x -= 1;
                    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) in.move.x += 1;
                    in.aim = g.mouse - g.pl.p;
                    in.fire = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
                    in.dash = IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
                    in.bomb = IsKeyPressed(KEY_E);
                    in.over = IsKeyPressed(KEY_F) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE);
                    if (gp) {
                        Vector2 ls = V(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X), GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y));
                        Vector2 rs = V(GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X), GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y));
                        if (len(ls) > 0.2f) in.move = ls;
                        if (len(rs) > 0.3f) { in.aim = rs; in.fire = true; g.mouse = g.pl.p + norm(rs) * 120; }
                        if (GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.3f) in.fire = true;
                        in.dash |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || gpPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
                        in.bomb |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
                        in.over |= gpPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
                    }
                }
                bool wantPause = IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || back || gpPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
                                 focusLost || (g.touchUI && tc.pause.pressed);
                if (!test && wantPause) {
                    g.paused = true;
                    menu.pauseSub = SC_NONE;
                    break;
                }
                g.timeScale += (1 - g.timeScale) * std::min(1.f, rdt * 2.2f);
                if (g.freezeT > 0) g.freezeT -= rdt;
                else {
                    float dt = rdt * g.timeScale;
                    g.update(dt, in);
                    g.updateFx(dt);
                }
            } break;
            case S_UPGRADE: {
                g.updateFx(rdt);
                g.upgT += rdt;
                for (int i = 0; i < 3; i++)
                    if (CheckCollisionPointRec(g.mouse, g.cardRect(i)) && len2(GetMouseDelta()) > 0) g.cardSel = i;
                if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)) g.cardSel = (g.cardSel + 2) % 3;
                if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || gpPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) g.cardSel = (g.cardSel + 1) % 3;
                int pick = -1;
                if (g.upgT > 0.6f) {
                    for (int i = 0; i < 3; i++)
                        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) pick = i;
                    if (confirm) pick = g.cardSel;
                    if (tap)
                        for (int i = 0; i < 3; i++) if (CheckCollisionPointRec(g.mouse, g.cardRect(i))) pick = i;
                    if ((test || bench.running) && g.upgT > 1.0f) pick = irand(0, 2);
                }
                if (bench.running) pick = irand(0, 2);
                if (pick >= 0) { g.applyUpgrade(g.cards[pick]); tc.reset(); }
            } break;
            case S_OVER: {
                g.updateFx(rdt);
                g.overScreenT += rdt;
            } break;
        }
        // a run just ended: add it to the history; a Daily Rift also goes on the day's record
        if (stateBefore == S_PLAY && g.state == S_OVER && !bench.running) {
            if (g.daily) {
                g.dailyBest = g.prof.recordDay(g.rules.date, g.score, g.wave);
                g.medal(M_DAILY);
            }
            if (!test) hist.add(runRecord(g, false));
            // the world board: normal runs from wave 1 only (no Daily Rift, no tests, no god mode)
            if (!test && set.online && !g.daily && !g.god && g.startWave0 == 1 && g.score > 0)
                online::submit({set.pilot, g.D().name, SHIPS[g.ship].name, PLATFORM_NAME, VERSION,
                                g.score, g.wave, (int)g.playTime});
        }
        // the key that opened a menu must not also press something on it
        if (g.state != stateBefore || g.paused != pausedBefore) {
            ui = UIInput{};
            ui.pointer = g.mouse;
            menu.ui.reset();
        }

        // ---------------- render
        Vector2 shakeOffs{0, 0};
        float rot = 0;
        float shakeAmt = g.shake * set.shakeMul();
        if (shakeAmt > 0) { shakeOffs = V(frand(-shakeAmt, shakeAmt), frand(-shakeAmt, shakeAmt)) * 0.6f; rot = frand(-shakeAmt, shakeAmt) * 0.02f; }
        fx.beginScene();
        gTextScale = fx.rs;
        BeginMode2D(fx.camera(shakeOffs, rot));
        g.drawWorld();
        EndMode2D();
        BeginMode2D(fx.camera());
        if (g.state == S_PLAY || g.state == S_UPGRADE) g.drawHUD();
        if (g.state == S_PLAY && g.touchUI && !g.paused && !bench.running) tc.draw(g);
        menu.ui.begin(ui, g.t);
        MenuAct act = MA_NONE;
        if (g.state == S_TITLE) act = menu.title(g, set, hist, benchLog, bench, desktop, manageFullscreen);
        if (g.state == S_UPGRADE) g.drawUpgrade();
        if (g.state == S_OVER) act = menu.over(g);
        if (g.state == S_PLAY && g.paused) act = menu.pause(g, set, manageFullscreen);
        if (bench.running) menu.benchOverlay(g, bench);
        menu.ui.end();
        if (set.showFps) text(std::to_string(GetFPS()) + " FPS", VW - 34.f, VH - 52.f, 18, fadeC(C_GREEN, 0.85f), 2);
        if (!g.touchUI && (!test || g.state == S_PLAY) && !bench.running) g.drawCrosshair();
        EndMode2D();
        fx.endScene(set.flashes ? g.aberr : 0, set.flashes ? g.flash : 0, set.bloom);
        BeginDrawing();
        fx.present(scale, offs);
        EndDrawing();

        // ---------------- menu actions
        switch (act) {
            case MA_PLAY: g.newGame(opt.startWave); tc.reset(); break;
            case MA_QUIT: quit = true; break;
            case MA_RESUME: g.paused = false; tc.reset(); break;
            case MA_TO_TITLE:
                if (g.state == S_PLAY && g.score > 0 && !test) hist.add(runRecord(g, true));
                g.paused = false;
                g.state = S_TITLE;
                g.clearWorld();
                menu.go(SC_MAIN);
                break;
            case MA_RETRY: g.newGame(1, g.daily); tc.reset(); break;
            case MA_DAILY: g.newGame(1, true); tc.reset(); break;
            case MA_BENCH_START: startBench(); break;
            case MA_SETTINGS_CLOSED: set.save(); break;
            default: break;
        }

        // ---------------- benchmark timing (real time, after the frame was presented)
        if (bench.running) {
            double now = GetTime();
            if (bench.frame >= Bench::WARMUP) bench.ft.push_back((float)(now - bench.last));
            bench.last = now;
            bench.frame++;
            if (bench.frame >= Bench::FRAMES) {
                endBench(true);
                if (opt.bench) {
                    const BenchRecord &r = bench.res;
                    printf("benchmark: %.1f fps average, %.1f fps 1%% low, %.2f ms average, %.1f ms worst, %dx%d, glow %d\n", r.avgFps,
                           r.lowFps, r.avgMs, r.worstMs, r.width, r.height, r.bloom);
                    printf("  peaks: %d enemies, %d enemy bullets, %d particles\n", bench.peakEnemies, bench.peakBullets, bench.peakParticles);
                    quit = true;
                }
            }
        }

        // ---------------- autotest bookkeeping
        if (test) {
            double now = GetTime();
            if (frames > 5) frameAccum += now - prevTime;
            prevTime = now;
            if (!finite2(g.pl.p)) nanFail = true;
            if (g.state == S_PLAY && (g.diff != set.difficulty || (!g.D().extraLives && g.pl.lives > g.D().lives) || g.pl.lives > 6)) {
                if (!diffFail) printf("  DIFFICULTY FAIL: tier %d, lives %d\n", g.diff + 1, g.pl.lives);
                diffFail = true;
            }
            for (auto &e : g.enemies) if (!finite2(e.p)) nanFail = true;
            for (auto &b : g.ebullets) if (!finite2(b.p)) nanFail = true;
            if (g.boss.active) {
                if (!finite2(g.boss.p)) nanFail = true;
                for (auto &d : g.boss.drones) if (!finite2(d.p)) nanFail = true;
                for (auto &q : g.boss.body) if (!finite2(q)) nanFail = true;
            }
            maxEnemies = std::max(maxEnemies, (int)g.enemies.size());
            maxParts = std::max(maxParts, (int)g.parts.size());
            maxEB = std::max(maxEB, (int)g.ebullets.size());
            maxWave = std::max(maxWave, g.wave);
            if (g.state == S_PLAY && wasAlive && !g.pl.alive) {
                deaths++;
                if (g.boss.active) printf("  event %.0fs: died fighting %s (boss health %.0f%%)\n", simT, BOSSES[g.boss.kind].name, g.boss.health() * 100);
            }
            static int lastBossKills = 0, bossStartWave = 0;
            static float bossStartT = 0;
            if (g.boss.active && g.boss.enter > 0 && bossStartWave != g.wave) { bossStartWave = g.wave; bossStartT = simT; }
            if (g.bossKills > lastBossKills)
                printf("  event %.0fs: beat %s (wave %d) in %.0f s\n", simT, BOSSES[(g.wave / 5 - 1) % B_COUNT].name, g.wave, simT - bossStartT);
            lastBossKills = g.bossKills;
            // a wave that lasts too long is a bug (an enemy nobody can finish): say exactly what is left
            static int stallWave = -1;
            static float waveSince = 0;
            static int stallReported = 0;
            if (g.wave != stallWave) {
                if (stallWave > 0 && g.wave > stallWave) printf("  wave %d took %.1f s\n", stallWave, simT - waveSince);
                stallWave = g.wave; waveSince = simT; stallReported = 0;
            }
            if (stallReported < 2 && g.state == S_PLAY && !g.boss.active && simT - waveSince > 90 + stallReported * 0.5f) {
                if (stallReported++ == 0) stalls++;
                printf("    freezeT %.3f timeScale %.3f paused %d waveActive %d betweenT %.2f bossPending %.2f gameOverT %.2f\n", g.freezeT,
                       g.timeScale, g.paused, g.waveActive, g.betweenT, g.bossPending, g.gameOverT);
                printf("  STALL: wave %d running %.0f s, budget %d, active %d\n", g.wave, simT - waveSince, g.budget, g.activeEnemies());
                printf("    player at (%.0f,%.0f) v=(%.0f,%.0f) alive %d invuln %.2f, %d player bullets in flight\n", g.pl.p.x, g.pl.p.y, g.pl.v.x,
                       g.pl.v.y, g.pl.alive, g.pl.invuln, (int)g.bullets.size());
                for (auto &b : g.bullets) { printf("    bullet at (%.0f,%.0f) v=(%.0f,%.0f)\n", b.p.x, b.p.y, b.v.x, b.v.y); break; }
                for (auto &e : g.enemies)
                    printf("    enemy type %d at (%.0f,%.0f) v=(%.0f,%.0f) hp %.1f/%.1f spawn %.2f dead %d\n", e.type, e.p.x, e.p.y, e.v.x, e.v.y,
                           e.hp, e.maxhp, e.spawn, e.dead);
                shot("stall_wave" + std::to_string(g.wave) + ".png");
            }
            wasAlive = g.pl.alive || g.state != S_PLAY;
            if (!opt.shots.empty()) {
                if (g.state == S_TITLE && menuStep < 11) {
                    static const float at[11] = {0.8f, 1.2f, 1.6f, 2.0f, 2.4f, 2.8f, 3.2f, 3.6f, 4.0f, 4.4f, 4.8f};
                    static const char *names[11] = {"menu_main.png", "menu_settings.png", "menu_history.png", "menu_help_controls.png",
                                                    "menu_help_enemies.png", "menu_help_bosses.png", "menu_help_scoring.png", "menu_bench.png",
                                                    "menu_hangar_ships.png", "menu_hangar_medals.png", "menu_daily.png"};
                    if (titleT >= at[menuStep]) { shot(names[menuStep]); menuStep++; }
                }
                static bool medalShot = false;
                if (g.state == S_PLAY && !medalShot && !g.medalQ.empty() && g.medalT > 1.0f) { shot("medal_toast.png"); medalShot = true; }
                if (g.state == S_PLAY && !g.paused && simT >= nextShot && simT > 3) {
                    shot("play_" + std::to_string((int)simT) + "s_wave" + std::to_string(g.wave) + ".png");
                    nextShot = simT + shotEvery;
                }
                if (!pauseShot && g.state == S_PLAY && simT > 8 && !g.paused && g.pl.alive) { g.paused = true; pauseT = 0; }
                if (!pauseShot && g.paused && pauseT > 0.3f) { shot("pause.png"); pauseShot = true; }
                const Boss &b = g.boss;
                if (b.active && b.enter <= 0 && !b.dying && bossShots[b.kind] < 2 && fmodf(b.t, 4.f) < rdt && b.t > 3) {
                    shot("boss_" + std::to_string(b.kind) + "_" + std::to_string(bossShots[b.kind]) + ".png");
                    bossShots[b.kind]++;
                }
                if (g.state == S_UPGRADE && !upgradeShot && g.upgT > 0.8f) { shot("upgrade.png"); upgradeShot = true; }
                if (g.state == S_OVER && !overShot && g.overScreenT > 1.2f) { shot("gameover.png"); overShot = true; }
            }
            if (g.state == S_OVER && (opt.shots.empty() || overShot || g.overScreenT > 1.5f)) { games++; g.newGame(1, opt.daily); tc.reset(); }
            if (g.state != S_TITLE) simT += rdt;
            if (simT >= opt.autotest || nanFail) quit = true;
        }
    }

    if (test) {
        double avg = frameAccum / std::max(1, frames - 5);
        bool touchFail = g.touchUI && (touchFireFrames == 0 || touchMoveFrames == 0);
        bool stallFail = stalls > 0;
        printf("autotest result: %s\n", nanFail ? "FAIL (non-finite position)" : diffFail ? "FAIL (difficulty rules broken)" : touchFail ? "FAIL (touch controls produced no input)"
                                       : stallFail ? "FAIL (a wave stalled)" : "PASS");
        printf("  simulated %.0f s over %d frames, avg frame %.2f ms (%.0f fps uncapped), render %dx%d\n", simT, frames, avg * 1000,
               avg > 0 ? 1 / avg : 0, fx.pw, fx.ph);
        printf("  furthest wave %d, current score %lld, kills %d, deaths %d, runs %d, bosses beaten this run %d\n", maxWave, g.score, g.kills,
               deaths, games, g.bossKills);
        if (g.god) printf("  hits absorbed by god mode: %d\n", g.godHits);
        printf("  peaks: enemies %d, enemy bullets %d, particles %d\n", maxEnemies, maxEB, maxParts);
        if (g.touchUI) printf("  touch input: %d frames firing, %d frames moving, %d dashes\n", touchFireFrames, touchMoveFrames, touchDashes);
        printf("  upgrades taken:");
        for (int i = 0; i < U_COUNT; i++) if (g.upgLv[i]) printf(" %s x%d,", UPG[i].name, g.upgLv[i]);
        printf("\n  audio device: %s\n", gAudio ? "ok" : "none");
        nanFail |= touchFail || stallFail;
    }

    fx.unload();
    unloadFont();
    if (gAudio) {
        detachLimiter();
        StopAudioStream(music);
        UnloadAudioStream(music);
        unloadMusic();
        unloadSfx();
        CloseAudioDevice();
    }
    CloseWindow();
    return nanFail ? 2 : 0;
}
