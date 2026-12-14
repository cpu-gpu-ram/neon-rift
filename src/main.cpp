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

#include "audio.hpp"
#include "bot.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "platform.hpp"
#include "settings.hpp"
#include "touch.hpp"

struct Options {
    float autotest = 0;
    bool god = false, touch = false, bench = false, windowed = false;
    int startWave = 1, width = 1280, height = 720;
    std::string shots, iconDir;
    unsigned seed = 0;
    int diff = -1;  // --diff: overrides the saved difficulty (0-based here)
    int ship = -1;  // --ship: fly this ship (0-3), locked or not
    bool daily = false;  // --daily: test runs are Daily Rifts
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
        else if (a == "--diff" && more) o.diff = std::max(1, std::min(5, atoi(argv[++i]))) - 1;
        else if (a == "--make-icons" && more) o.iconDir = argv[++i];
        else if (a == "--ship" && more) o.ship = std::max(0, std::min(3, atoi(argv[++i])));
        else if (a == "--daily") o.daily = true;
        else if (a == "--help" || a == "-h") {
            printf("neon_rift [--touch] [--windowed] [--size WxH] [--autotest SECONDS] [--god] [--wave N] [--shots DIR] [--seed N] [--diff 1-5]\n"
                   "          [--ship 0-3] [--daily] [--bench] [--make-icons DIR]\n");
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

    // No MSAA on Android: GPUs without a multisampled EGL config fail to create a surface at all (black screen).
    // The bloom pass already softens edges there.
    unsigned flags = 0;
    if (desktop) flags |= FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (!test) flags |= FLAG_VSYNC_HINT;
    // NR_HIDDEN_WINDOW=1: tests on a machine whose screen is locked. X11 never reports a new window as visible
    // behind a lock screen, and GLFW waits for that forever; a hidden window skips the wait.
    if (test && getenv("NR_HIDDEN_WINDOW")) flags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    SetTraceLogLevel(LOG_WARNING);
    if (isAndroid()) InitWindow(0, 0, "Neon Rift");  // 0,0 = the whole screen
    else InitWindow(opt.width, opt.height, "Neon Rift");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    const int baseFps = isAndroid() ? 60 : 144;
    if (!test) SetTargetFPS(baseFps);

    // storage: test and benchmark-from-the-command-line runs never touch the player's own files
    const std::string suffix = (test || opt.bench) ? "_test" : "";
    Settings set;
    set.path = dataDir() + "neon_rift_settings" + suffix + ".txt";
    set.load();
    if (opt.diff >= 0) set.difficulty = opt.diff;
    History hist;
    hist.path = dataDir() + "neon_rift_history" + suffix + ".txt";
    hist.load();
    BenchLog benchLog;
    benchLog.path = dataDir() + "neon_rift_bench" + suffix + ".txt";
    benchLog.load();
    const bool manageFullscreen = desktop && !test && !opt.bench && !opt.windowed;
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
